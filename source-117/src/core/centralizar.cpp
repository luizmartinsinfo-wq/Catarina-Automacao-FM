#include "centralizar.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>

namespace catarina {

int centralizarScrollTop(const std::vector<CentralizarRow>& rows,
                         const int onAirRow, const int viewportHeightPx,
                         const int maxHistoryItems) {
    if (onAirRow < 0 || static_cast<std::size_t>(onAirRow) >= rows.size() ||
        viewportHeightPx <= 0 || !rows[static_cast<std::size_t>(onAirRow)].isItem)
        return -1;

    std::int64_t onAirTop = 0;
    for (int r = 0; r < onAirRow; ++r)
        onAirTop += std::max(0, rows[static_cast<std::size_t>(r)].heightPx);

    const int historyLimit = std::max(0, maxHistoryItems);
    int history = 0;
    int firstRow = onAirRow;
    for (int r = onAirRow - 1; r >= 0; --r) {
        if (rows[static_cast<std::size_t>(r)].isItem && history >= historyLimit)
            break;
        firstRow = r; // Cabecalhos entre itens historicos tambem ficam visiveis.
        if (rows[static_cast<std::size_t>(r)].isItem) ++history;
    }
    std::int64_t proposedTop = 0;
    for (int r = 0; r < firstRow; ++r)
        proposedTop += std::max(0, rows[static_cast<std::size_t>(r)].heightPx);

    // Reserva pelo menos ~60% da tela para o NO AR e o futuro,
    // mesmo que os itens anteriores nao caibam na janela atual.
    const int allowedHistoryPx = std::max(0, viewportHeightPx * 40 / 100);
    proposedTop = std::max(proposedTop, onAirTop - allowedHistoryPx);
    const auto safe = std::clamp<std::int64_t>(proposedTop, 0, std::numeric_limits<int>::max());
    return static_cast<int>(safe);
}

} // namespace catarina
