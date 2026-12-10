#pragma once
#include "timeline.hpp"
#include "playlist_forecast.hpp"
#include <algorithm>
#include <cstdint>
namespace catarina {
struct BlockDuration {std::int64_t seconds=0; bool partial=false;};
// Soma nominal dos itens; sobreposicoes nao descontadas. Pausa/loop/leitura
// sem duracao determinada tornam o total parcial, nunca zero ficticio.
template<class Duration> BlockDuration blockDuration(const Block& b,Duration duration){
    BlockDuration result;
    for(const auto& i:b.items){
        if(forecast::isPendingItem(i))continue; // ausencia = zero conhecido
        if(i.type==ItemType::Pause||i.type==ItemType::Track||i.type==ItemType::Txt){result.partial=true;continue;}
        const auto seconds=duration(i);
        if(seconds<=0){result.partial=true;continue;}
        result.seconds+=seconds;
    }
    return result;
}
}
