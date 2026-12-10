#pragma once
#include "timeline.hpp"
#include <cstddef>
#include <string>
#include <unordered_map>
#include <vector>

namespace catarina {
struct RollingPlaylistView {
    std::size_t first = 0;     // primeiros itens anteriores para consulta
    std::size_t last = 0;      // exclusivo, inclui futuros estimados em horas
    std::size_t focus = 0;     // primeiro item do recorte: NO AR ou hora consultada
    std::size_t total = 0;     // todos os itens mantidos na timeline
    int estimatedAheadSeconds = 0;
};

// Exibe uma janela LEVE da playlist operacional sem mutar nada da timeline.
// Os blocos podem atravessar a meia-noite; o horizonte absoluto e agora + 24h.
// Se onAirId estiver vazio, escolhe o primeiro bloco no horario atual ou posterior.
// manualDate/manualMinute so valem quando manualDate nao esta vazia.
// Duracoes desconhecidas usam estimativas conservadoras e nunca impedem a consulta.
RollingPlaylistView rollingPlaylistView(const std::vector<Block>& blocks,
    const std::string& nowDate, int nowMinute,
    const std::string& endDate, int endMinute,
    const std::string& onAirId, const std::string& focusBlockId,
    const std::string& manualDate, int manualMinute,
    std::size_t historyItems, int aheadHours,
    const std::unordered_map<std::string,int>& usefulDurations={});
}
