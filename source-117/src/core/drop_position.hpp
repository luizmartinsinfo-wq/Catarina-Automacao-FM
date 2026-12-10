#pragma once

#include "timeline.hpp"
#include <optional>
#include <string>
#include <vector>

namespace catarina {

enum class DropRowKind { BlockHeader, Item, EmptyBlock };
struct DropRow {
    DropRowKind kind;
    std::string blockId;
    std::string itemId;
};
struct DropPosition {
    std::string blockId;
    std::string anchorId; // vazio significa fim do bloco
    InsertSide side = InsertSide::Before;
};

// Resolucao baseada em IDs: indices da tabela sao apenas alvos visuais;
// nunca sao passados ao motor ou ao registro persistido.
std::optional<DropPosition> resolveDropPosition(const std::vector<DropRow>& rows,
                                                std::size_t destinationRow,
                                                bool lowerHalf);
} // namespace catarina
