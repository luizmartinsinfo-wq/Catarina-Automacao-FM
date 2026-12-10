#include "playlist_mix_lab.hpp"
#include <algorithm>
#include <limits>
#include <utility>

namespace catarina::mix {
namespace {
bool supported(ItemType t) {
    return t==ItemType::Music || t==ItemType::Vinheta || t==ItemType::Commercial ||
           t==ItemType::Other || t==ItemType::Tts || t==ItemType::Track;
}
std::int64_t overlap(std::int64_t first, std::int64_t second, const Profile& next) {
    if(next.style!=Style::Crossfade && next.style!=Style::DryOverlap)return 0;
    if(next.style==Style::DryOverlap){
        // Encaixe musical pedido pelo operador: 5 s antes da MUSICA acabar
        // nao vira 4 s apenas porque a VINHETA seguinte tem 8 s.
        // Nunca iniciar um novo audio ANTES do cue anterior iniciar.
        return std::min({next.overlapMs,first-1,second-1});
    }
    return std::min({next.overlapMs,first/2,second/2});
}
}
std::vector<Item> labItemsFromSelected(const Timeline& timeline,
    const std::string& selectedItemId,std::size_t maximum,std::string& error) {
    error.clear();
    if(maximum<2 || maximum>32){error="Limite de ensaio invalido.";return {};}
    for(const auto& block:timeline.blocks()) {
        for(std::size_t i=0;i<block.items.size();++i){
            if(block.items[i].id!=selectedItemId)continue;
            if(!supported(block.items[i].type) || block.items[i].path.empty()){
                error="Selecione musica, vinheta ou comercial valido.";return {};
            }
            std::vector<Item> found;
            for(std::size_t j=i;j<block.items.size() && found.size()<maximum;++j){
                if(!supported(block.items[j].type) || block.items[j].path.empty())break;
                found.push_back(block.items[j]);
            }
            if(found.size()<2){error="Para mixagem automatica selecione um trecho com pelo menos dois audios consecutivos no mesmo bloco.";return {};}
            return found;
        }
    }
    error="Item nao encontrado na playlist operacional.";return {};
}
std::optional<LabPlan> planPlaylistMix(const std::vector<LabItem>& items,
                                      bool bridgePreview,std::string& error) {
    error.clear();
    // R21C: motor operacional tambem deve respeitar marcas de UM unico
    // audio antes de PAUSA/TXT/FIXO. LAB continua exigindo ao menos 2.
    if(items.empty() || items.size()>32){error="O plano exige de 1 a 32 audios.";return std::nullopt;}
    LabPlan plan;
    plan.cues.reserve(items.size());
    for(const auto& x:items){
        std::string why;
        if(x.itemId.empty() || !supported(x.type) || x.durationMs<=0 ||
           x.durationMs>24LL*3600*1000 || !validProfile(x.profile,why)){
            error="Audio ou perfil invalido: "+x.itemId;return std::nullopt;
        }
        if(x.type==ItemType::Track && &x!=&items.back()){
            error="TRILHA em loop deve encerrar a janela de pre-carga";return std::nullopt;
        }
        if(std::any_of(plan.cues.begin(),plan.cues.end(),[&](const LabCue& c){return c.itemId==x.itemId;})){
            error="ID de ocorrencia repetido na sequencia.";return std::nullopt;
        }
        plan.cues.push_back(LabCue{x.itemId,0,x.durationMs,0,0,false});
    }
    auto& cues=plan.cues;
    std::size_t i=0;
    while(i+1<items.size()){
        // A ponte se sobrepoe as duas musicas, sem encurtar a vinheta.
        if(i+2<items.size() &&
           (bridgePreview || items[i+1].profile.style==Style::Bridge) &&
           items[i].type==ItemType::Music && items[i+1].type==ItemType::Vinheta &&
           items[i+2].type==ItemType::Music){
            auto rule=items[i+1].profile;
            if(rule.style!=Style::Bridge){
                rule.style=Style::Bridge;
                if(rule.overlapMs<=0)rule.overlapMs=4000; // temporario, nao grava no perfil
            }
            const auto b=previewBridge(items[i].durationMs,items[i+1].durationMs,
                                       items[i+2].durationMs,rule,items[i+2].profile);
            if(!b){error="Ponte invalida para os tres audios.";return std::nullopt;}
            cues[i+1].startMs=cues[i].startMs+b->vinhetaStartMs;
            cues[i+2].startMs=cues[i].startMs+b->musicBStartMs;
            cues[i].fadeOutMs=0;
            cues[i+1].fadeInMs=0;cues[i+1].fadeOutMs=0;
            cues[i+2].fadeInMs=0;
            cues[i].bridgeFullVolume=true;
            cues[i+1].bridgeFullVolume=true;
            cues[i+2].bridgeFullVolume=true;
            i+=2;
        }else{
            const auto over=overlap(items[i].durationMs,items[i+1].durationMs,items[i+1].profile);
            cues[i+1].startMs=cues[i].startMs+items[i].durationMs-over;
            if(items[i+1].profile.protectSpeech)for(std::size_t j=0;j<=i;++j)
                cues[i+1].startMs=std::max(cues[i+1].startMs,cues[j].startMs+cues[j].durationMs);
            // Encaixe seco: os audios se sobrepoem, mas nenhum fade e gerado.
            const bool fading=items[i+1].profile.style==Style::Crossfade;
            cues[i].fadeOutMs=fading && over>0 ? std::min(over,items[i].profile.fadeOutMs):0;
            cues[i+1].fadeInMs=fading && over>0 ? std::min(over,items[i+1].profile.fadeInMs):0;
            ++i;
        }
    }
    std::vector<std::pair<std::int64_t,int>> events;
    for(const auto& c:cues) {
        if(c.startMs<0 || c.startMs>std::numeric_limits<std::int64_t>::max()-c.durationMs){
            error="Tempo da playlist excedeu o limite.";return std::nullopt;
        }
        plan.endMs=std::max(plan.endMs,c.startMs+c.durationMs);
        events.emplace_back(c.startMs,1);
        events.emplace_back(c.startMs+c.durationMs,-1);
    }
    // Os finais no mesmo instante liberam o deck antes dos proximos inicios.
    std::sort(events.begin(),events.end());
    int active=0;
    for(const auto& [t,delta]:events){
        (void)t;
        active+=delta;
        plan.peakActive=std::max(plan.peakActive,active);
        if(active>3){error="Mais de 3 audios simultaneos: ajuste os tempos antes de testar.";return std::nullopt;}
    }
    return plan;
}
} // namespace catarina::mix
