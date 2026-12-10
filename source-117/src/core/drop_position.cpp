#include "drop_position.hpp"
namespace catarina {
std::optional<DropPosition> resolveDropPosition(const std::vector<DropRow>& rows,
                                                std::size_t row,
                                                bool lowerHalf) {
    if(row>=rows.size() || rows[row].blockId.empty())return std::nullopt;
    const auto& target=rows[row];
    if(target.kind==DropRowKind::Item) {
        if(target.itemId.empty())return std::nullopt;
        return DropPosition{target.blockId,target.itemId,
                            lowerHalf?InsertSide::After:InsertSide::Before};
    }
    if(target.kind==DropRowKind::EmptyBlock)return DropPosition{target.blockId,{}};
    // Cabeçalho: inserir no inicio do bloco. Preserva o proprio cabeçalho e seu ID.
    for(std::size_t i=row+1;i<rows.size() && rows[i].blockId==target.blockId;++i)
        if(rows[i].kind==DropRowKind::Item && !rows[i].itemId.empty())
            return DropPosition{target.blockId,rows[i].itemId,InsertSide::Before};
    return DropPosition{target.blockId,{}};
}
}
