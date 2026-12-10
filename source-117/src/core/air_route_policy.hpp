#pragma once
namespace catarina::air_route {
enum class Selection { Keep, Block, Apply, Unavailable };
constexpr Selection select(bool busy,bool same,bool available,bool needsConfirmation) {
    if(!available) return Selection::Unavailable;
    if(same && !needsConfirmation) return Selection::Keep;
    if(busy) return Selection::Block;
    return Selection::Apply;
}
enum class Refresh { Initial, Keep, Missing, AwaitConfirmation };
constexpr Refresh refresh(bool hasSelection,bool available,bool needsConfirmation) {
    if(needsConfirmation) return Refresh::AwaitConfirmation;
    if(!hasSelection) return Refresh::Initial;
    return available ? Refresh::Keep : Refresh::Missing;
}
}
