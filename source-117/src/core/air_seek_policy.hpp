#pragma once
#include <algorithm>
#include <cstdint>
#include <optional>
namespace catarina::mix {
// Relative to the current useful window. No seeking across a transition.
inline std::optional<std::int64_t> safeAirSeek(std::int64_t position,
    std::int64_t duration,std::int64_t beforeNext,int permille,bool soleDeck,bool special){
    constexpr std::int64_t guard=1000;
    if(!soleDeck||special||duration<=2*guard||beforeNext<=guard||position<0||
        position>=std::min(duration,beforeNext)-guard||permille<0||permille>1000)return std::nullopt;
    const auto limit=std::min(duration,beforeNext)-guard;
    return std::clamp<std::int64_t>(duration*permille/1000,0,limit);
}
}
