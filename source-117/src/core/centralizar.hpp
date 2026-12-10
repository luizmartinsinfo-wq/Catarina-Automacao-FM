#pragma once

#include <vector>

namespace catarina {

inline constexpr int kDefaultPlaylistHistoryItems = 3;

// Planejamento apenas visual do scroll; nao depende do motor de audio nem altera a fila.
// isItem=true para linha de item (inclui PAUSA), false para cabecalhos/avisos.
struct CentralizarRow {
    bool isItem = false;
    int heightPx = 0;
};

// Posicao vertical em pixels para exibir historico curto e priorizar a proxima fila.
// Se o item atual nao existir, retorna -1. O chamador limita ao scrollbar real.
int centralizarScrollTop(const std::vector<CentralizarRow>& rows,
                         int onAirRow, int viewportHeightPx,
                         int maxHistoryItems = kDefaultPlaylistHistoryItems);

} // namespace catarina
