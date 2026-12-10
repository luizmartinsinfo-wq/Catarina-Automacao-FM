#include "playlist_slice.hpp"
#include <algorithm>
#include <optional>

namespace catarina {
PlaylistSlice visiblePlaylistSlice(const std::vector<Block>& blocks,
    const std::string& date, const std::string& onAirId,
    const std::string& blockFocus, int manualMinute,
    std::size_t history, std::size_t ahead) {
    PlaylistSlice slice;
    std::optional<std::size_t> onAir, byBlock, byHour, lastAtOrBeforeHour;
    for (const auto& block:blocks) {
        if (block.date != date) continue;
        const auto blockFirst = slice.total;
        if (!block.items.empty()) {
            if (!blockFocus.empty() && block.id == blockFocus) byBlock = blockFirst;
            if (manualMinute >= 0) {
                if (block.minuteOfDay >= manualMinute && !byHour) byHour=blockFirst;
                if (block.minuteOfDay <= manualMinute) lastAtOrBeforeHour=blockFirst;
            }
        }
        for(const auto& item:block.items) {
            if (item.id == onAirId && !onAirId.empty()) onAir=slice.total;
            ++slice.total;
        }
    }
    // Nenhum item carregado no dia: a tabela pode mostrar blocos vazios.
    if(slice.total==0) return slice;
    if (byBlock) slice.focus=*byBlock;
    else if (manualMinute>=0) slice.focus=byHour.value_or(lastAtOrBeforeHour.value_or(0));
    else if (onAir) slice.focus=*onAir;
    // Sem AR e sem busca manual: a interface inicia pelo primeiro item do dia.
    slice.first=slice.focus>history?slice.focus-history:0;
    slice.last=std::min(slice.total,slice.focus+std::max(std::size_t(1),ahead));
    if(slice.last<=slice.first)slice.last=slice.first+1;
    return slice;
}
}
