#include "forecast_long_horizon.hpp"
#include <algorithm>
#include <limits>
#include <unordered_map>
#include <utility>

namespace catarina::long_forecast {
namespace {
constexpr std::int64_t kHourMs=3600000;
int validatedHours(int h){
    return h==12||h==24||h==48||h==72?h:24;
}
std::int64_t safeLead(const Event& from,const Event& to,std::int64_t fromMs,
                      std::int64_t toMs){
    if(fromMs<=0||toMs<=0||isStop(from.kind)||isStop(to.kind)||
       from.kind==Kind::Pending||to.kind==Kind::Pending||
       from.kind==Kind::FixedBoundary||to.kind==Kind::FixedBoundary)return 0;
    return std::min({std::max<std::int64_t>(0,from.outgoingLeadMs),fromMs-1,toMs-1});
}
std::string kindWarning(Kind type){
    if(type==Kind::Pause)return "PAUSA: a continuacao depende do operador";
    if(type==Kind::TrackLoop)return "TRILHA em loop: depende de PROXIMO";
    if(type==Kind::Txt)return "Leitura ao vivo/TXT: tempo depende da locucao";
    if(type==Kind::FixedBoundary)return "FIXO: conferir o horario real de disparo";
    return {};
}
}
bool isStop(Kind k){return k==Kind::Pause||k==Kind::TrackLoop||k==Kind::Txt||k==Kind::FixedBoundary;}
std::int64_t estimateDuration(const Event& item,const Config& c,bool& guessed){
    guessed=false;
    if(item.kind==Kind::Pending||isStop(item.kind))return 0;
    if(item.knownDurationMs>0)return item.knownDurationMs;
    guessed=true;
    const auto fallback=[&](std::int64_t value){return std::clamp<std::int64_t>(value,1000,3600000);};
    switch(item.kind){
    case Kind::Music:return fallback(c.musicFallbackMs);
    case Kind::Vinheta:return fallback(c.vinhetaFallbackMs);
    case Kind::Commercial:return fallback(c.commercialFallbackMs);
    case Kind::Tts:return fallback(c.ttsFallbackMs);
    case Kind::HoraCerta:return fallback(c.horaCertaFallbackMs);
    default:return fallback(c.otherFallbackMs);
    }
}
Result calculate(const Input& in,const Config& cfg){
    Result r;r.effectiveHorizonHours=validatedHours(cfg.horizonHours);
    const auto horizon=std::int64_t(r.effectiveHorizonHours)*kHourMs;
    if(in.ordered.empty()){
        r.warning="PLAYLIST vazia: a data seguinte precisa estar carregada";
    }
    if(in.ordered.empty()||in.ordered.front().itemId.empty()){
        for(const auto& t:in.targets){
            r.alignments.push_back({t.name,t.firstItemId,t.scheduledUnixMs,std::nullopt,
                std::nullopt,Confidence::Unknown,"Marcador nao localizado na Playlist"});
        }
        return r;
    }
    const Event& current=in.ordered.front();
    bool currentGuess=false;
    const std::int64_t currentFallback=estimateDuration(current,cfg,currentGuess);
    std::int64_t currentRemaining=0;
    bool approx=false,conditional=false;
    std::string warning;
    if(in.arSuspended){
        conditional=true;warning="AR suspenso: horario somente se a reproducao continuar agora";
    }
    if(isStop(current.kind)){
        conditional=true;warning=kindWarning(current.kind);
    }
    if(in.remainingCurrentMs&&*in.remainingCurrentMs>=0){
        currentRemaining=*in.remainingCurrentMs;
    }else{
        currentRemaining=currentFallback;
        approx=true;
        if(warning.empty())warning="Duracao restante do item NO AR estimada";
    }
    if(current.kind==Kind::Pending)currentRemaining=0;
    std::int64_t offset=currentRemaining+in.currentStartDelayMs;
    std::int64_t previousDuration=currentRemaining;
    const Event* previous=&current;
    const auto count=in.ordered.size();
    std::vector<std::size_t> nextFixed(count+1,count),nextRigid(count+1,count);
    for(std::size_t j=count;j-->1;){
        nextFixed[j]=in.ordered[j].fixedOffsetMs?j:nextFixed[j+1];
        nextRigid[j]=in.ordered[j].fixedOffsetMs&&!in.ordered[j].flexibleStart?j:nextRigid[j+1];
    }
    bool truncated=false;
    for(std::size_t i=1;i<in.ordered.size();++i){
        const Event& e=in.ordered[i];
        bool guessed=false;
        const auto duration=estimateDuration(e,cfg,guessed);
        // offset representa o fim do ultimo audio que efetivamente entrou.
        // Uma entrada descartada nao modifica offset, lead ou confianca.
        auto cue=(previous==&current&&in.firstCueInMs&&*in.firstCueInMs>=0)
            ?*in.firstCueInMs:std::max<std::int64_t>(0,offset-safeLead(*previous,e,previousDuration,duration));
        const auto upcoming=nextFixed[i];
        if(!e.fixedOffsetMs&&upcoming<count&&cue>=*in.ordered[upcoming].fixedOffsetMs){
            r.skippedByFixed.push_back(e.itemId);continue;
        }
        if(e.fixedOffsetMs){
            const auto slot=std::max<std::int64_t>(0,*e.fixedOffsetMs);
            const bool waits=e.flexibleStart&&offset>slot&& !isStop(previous->kind);
            cue=waits?offset:slot;
            if(waits&&e.fixedWaitSeconds>0)
                cue=std::min(cue,std::max(slot,*e.fixedOffsetMs+std::int64_t(e.fixedWaitSeconds)*1000));
            const auto rigid=nextRigid[i+1];
            if(e.flexibleStart&&rigid<count&&cue>=*in.ordered[rigid].fixedOffsetMs){
                // O rigido pode interromper a espera de um flexivel anterior.
                for(;i<rigid;++i)r.skippedByFixed.push_back(in.ordered[i].itemId);
                i=rigid-1;continue;
            }
            approx=waits&&(approx||conditional);
            conditional=in.arSuspended||(!in.fixedOverridesStops&&conditional);
            warning=conditional?"FIXO condicionado a liberacao do AR":
                waits?"FIXO flexivel: aguarda o audio em execucao ou limite de espera":"Horario FIXO: fila anterior excedente desconsiderada";
        }else if(e.hardStart){
            conditional=true;warning="Bloco FIXO sem horario civil informado";
        }
        if(cue>horizon){
            // Uma fila longa nao esconde uma barreira que ainda esta dentro do horizonte.
            truncated=true;
            if(upcoming<count&&*in.ordered[upcoming].fixedOffsetMs<=horizon&&upcoming>i){
                for(;i<upcoming;++i)r.skippedByFixed.push_back(in.ordered[i].itemId);
                i=upcoming-1;continue;
            }
            break;
        }
        offset=cue;
        if(in.nowUnixMs>std::numeric_limits<std::int64_t>::max()-offset){
            r.warning="Overflow na data projetada";break;
        }
        Confidence conf=conditional?Confidence::OperatorDependent:
            approx?Confidence::Approximate:Confidence::Exact;
        Entry entry{e.itemId,e.blockId,offset,in.nowUnixMs+offset,e.kind,conf,warning};
        r.entries.push_back(entry);
        if(isStop(e.kind) && !r.nextStop)r.nextStop=entry;
        if(isStop(e.kind)){
            conditional=true;
            warning=kindWarning(e.kind);
        }
        if(guessed){
            approx=true;
            if(!conditional)warning="Ha audios com duracao provisoria";
        }
        // Pausa, trilha em loop e FIXO nao consomem um tempo inventado.
        // Tudo depois passa a ser uma HIPOTESE de retomada imediata.
        if(duration>std::numeric_limits<std::int64_t>::max()-offset){
            r.warning="Soma excedeu limite inteiro";break;
        }
        offset+=duration;
        previous=&e;previousDuration=duration;
    }
    r.loadedToHorizon=truncated || offset>=horizon;
    if(!truncated&&r.warning.empty())r.warning="Previsao termina com a ultima data carregada na Playlist";
    std::unordered_map<std::string,Entry> byId;
    for(const auto& e:r.entries)byId.emplace(e.itemId,e);
    for(const auto& t:in.targets){
        Alignment a;a.program=t.name;a.itemId=t.firstItemId;a.targetUnixMs=t.scheduledUnixMs;
        const auto it=byId.find(t.firstItemId);
        if(it==byId.end()){
            a.warning=std::find(r.skippedByFixed.begin(),r.skippedByFixed.end(),t.firstItemId)!=r.skippedByFixed.end()?
                "Marco previsto para descarte pelo horario FIXO":"Programa nao encontrado na janela carregada ou alem do horizonte";
        }else{
            a.predictedUnixMs=it->second.predictedUnixMs;
            a.deviationMs=it->second.predictedUnixMs-t.scheduledUnixMs;
            a.confidence=it->second.confidence;
            a.warning=it->second.warning;
            if(a.confidence==Confidence::OperatorDependent)
                a.warning+="; nao garante inicio sem a liberacao do operador";
        }
        r.alignments.push_back(std::move(a));
    }
    return r;
}
} // namespace catarina::long_forecast
