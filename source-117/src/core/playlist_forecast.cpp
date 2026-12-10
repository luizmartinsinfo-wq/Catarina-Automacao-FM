#include "playlist_forecast.hpp"
#include "streaming_item.hpp"
#include <algorithm>
#include <limits>

namespace catarina::forecast {
bool isPendingItem(const Item& item){
    return isMissingAudioPlaceholder(item) ||
           item.title=="ITEM PENDENTE - NAO EXECUTAR" ||
           item.title=="ITEM PENDENTE - NÃO EXECUTAR" ||
           (item.path.empty() && (item.title=="ITEM NAO ENCONTRADO" ||
                                  item.title=="ITEM NÃO ENCONTRADO"));
}
bool isHoraCertaCommand(const Item& item){
    if(isPendingItem(item)||item.type!=ItemType::Other)return false;
    return item.title=="HORA CERTA (SORTEIO DE VOZ)" ||
           item.title.rfind("HORA CERTA - ",0)==0 ||
           item.title=="HORA CERTA" || item.code=="HORA_CERTA";
}
namespace {
std::int64_t duration(const Item& item,
        const std::unordered_map<std::string,std::int64_t>& effective) {
    if(isPendingItem(item))return 0; // Pendente NAO toca e NAO consome tempo.
    const auto found=effective.find(item.id);
    const auto measured=found!=effective.end()?found->second:
        std::int64_t(item.durationSeconds)*1000;
    // Nao travar toda a programacao porque a voz sorteada so sera
    // conhecida quando a Hora Certa efetivamente entrar no ar.
    if(measured<=0 && isHoraCertaCommand(item))return kHoraCertaFallbackMs;
    return measured;
}
// TRILHA aguardando comando, PAUSA e mini-LEITURA nunca sao tratadas como
// audio comum com duracao fixa, independentemente do numero cadastrado.
const char* barrier(const Item& item) {
    if(isPendingItem(item))return nullptr;
    if(item.type==ItemType::Pause)return "APOS PAUSA MANUAL";
    if(item.type==ItemType::Track)return "TRILHA EM LOOP";
    if(item.type==ItemType::Txt)return "DURACAO DA LEITURA INDETERMINADA";
    return nullptr;
}
std::int64_t lead(const Item& from,const Item& to,std::int64_t fromMs,
        std::int64_t toMs,
        const std::unordered_map<std::string,std::int64_t>& leadMs) {
    if(barrier(to) || barrier(from) || streaming::isItem(to)||streaming::isItem(from))return 0;
    if(fromMs<=0||toMs<=0)return 0;
    const auto found=leadMs.find(from.id);
    if(found==leadMs.end())return 0;
    return std::min({std::max<std::int64_t>(0,found->second),fromMs-1,toMs-1});
}
}

std::optional<OperatorStop> nextOperatorStop(const Timeline& timeline,
    const std::vector<Entry>& forecast){
    // As entradas de forecast ja estao ordenadas a partir do item em execucao.
    // O item atual nunca entra aqui: quando a TRILHA ja esta no ar, a GUI
    // apresenta EM LOOP e nao inventa uma hora para a proxima PAUSA.
    std::unordered_map<std::string,ItemType> barriers;
    for(const auto& block:timeline.blocks())for(const auto& item:block.items)
        if(!isPendingItem(item) && (item.type==ItemType::Pause || item.type==ItemType::Track))
            barriers.emplace(item.id,item.type);
    for(const auto& entry:forecast){
        const auto found=barriers.find(entry.itemId);
        if(found!=barriers.end())
            return OperatorStop{entry.itemId,found->second,entry.millisecondsFromNow,
                                entry.unavailableReason};
    }
    return std::nullopt;
}

std::vector<Entry> project(const Timeline& timeline,
    std::optional<std::int64_t> remainingCurrentMs,
    const std::unordered_map<std::string,std::int64_t>& effectiveDurationsMs,
    const std::unordered_map<std::string,std::int64_t>& outgoingMixLeadMs,
    std::optional<std::int64_t> firstNextCueMs,
    bool suspended) {
    std::vector<Entry> result;
    const auto current=timeline.current();
    if(!current)return result;
    const auto& blocks=timeline.blocks();
    std::size_t currentBlock=blocks.size(),currentIndex=0;
    for(std::size_t b=0;b<blocks.size();++b){
        for(std::size_t i=0;i<blocks[b].items.size();++i){
            if(blocks[b].items[i].id==current->id){currentBlock=b;currentIndex=i;break;}
        }
        if(currentBlock!=blocks.size())break;
    }
    if(currentBlock==blocks.size())return result;
    std::optional<std::int64_t> offset;
    std::string reason;
    if(suspended){reason="REPRODUCAO PAUSADA";}
    else if(barrier(*current))reason=barrier(*current);
    else if(!remainingCurrentMs || *remainingCurrentMs<0){reason="DURACAO ATUAL DESCONHECIDA";}
    else offset=*remainingCurrentMs;
    bool approximate=isHoraCertaCommand(*current);
    Item previous=*current;
    std::int64_t previousDuration=duration(previous,effectiveDurationsMs);
    bool first=true;
    for(std::size_t b=currentBlock;b<blocks.size();++b){
        const auto begin=b==currentBlock?currentIndex+1:0;
        for(std::size_t i=begin;i<blocks[b].items.size();++i){
            const auto& item=blocks[b].items[i];
            const auto thisDuration=duration(item,effectiveDurationsMs);
            if(first){
                if(offset){
                    if(firstNextCueMs && *firstNextCueMs>=0)
                        offset=*firstNextCueMs;
                    else offset=std::max<std::int64_t>(0,*offset-lead(previous,item,
                                                              previousDuration,thisDuration,outgoingMixLeadMs));
                }
                first=false;
            }
            result.push_back({item.id,offset,offset?std::string{}:reason,approximate});
            // A previsao futura de Hora Certa sempre e aproximada:
            // mesmo com clips aferidos, a voz/FR ainda pode variar.
            if(isHoraCertaCommand(item))approximate=true;
            if(!offset){previous=item;previousDuration=thisDuration;continue;}
            if(const auto* blockReason=barrier(item)){
                offset.reset();reason=blockReason;
            }else if(isPendingItem(item)){
                // R21Z13: nao tocar nem interromper a previsao; manter
                // o mesmo instante para o proximo audio real.
            }else if(thisDuration<=0){
                offset.reset();reason="DURACAO DO AUDIO DESCONHECIDA";
            }else if(*offset > std::numeric_limits<std::int64_t>::max()-thisDuration){
                offset.reset();reason="HORIZONTE DE HORARIO EXCEDIDO";
            }else{
                // O próximo item precisa ser examinado antes de deduzir o MIX
                // do arquivo atual: o marcador pertence à faixa que sai.
                const Item* next=nullptr;
                if(i+1<blocks[b].items.size())next=&blocks[b].items[i+1];
                else for(std::size_t nb=b+1;nb<blocks.size();++nb)
                    if(!blocks[nb].items.empty()){next=&blocks[nb].items.front();break;}
                offset=*offset+thisDuration-(next?lead(item,*next,thisDuration,
                    duration(*next,effectiveDurationsMs),outgoingMixLeadMs):0);
            }
            previous=item;
            previousDuration=thisDuration;
        }
    }
    return result;
}
} // namespace catarina::forecast
