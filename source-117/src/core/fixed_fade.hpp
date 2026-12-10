#pragma once
#include <algorithm>
#include <cstdint>
#include <optional>
namespace catarina::fixedfade {
inline constexpr int durationMs=1800;
// Fade termina no horario limite, nao acrescenta atraso ao disparo.
// Nenhum fade para flexivel sem limite: a fala/musica termina naturalmente.
constexpr std::optional<std::int64_t> flexibleDeadline(std::int64_t untilSlot,int waitSeconds) noexcept {
    if(waitSeconds<=0) return {};
    return untilSlot+static_cast<std::int64_t>(waitSeconds)*1000;
}
constexpr std::optional<std::int64_t> earliest(std::optional<std::int64_t> a,std::optional<std::int64_t> b) noexcept {
    if(!a)return b;
    if(!b)return a;
    return std::min(*a,*b);
}
constexpr double gain(std::optional<std::int64_t> untilDeadline,bool audible=true) noexcept {
    if(!audible || !untilDeadline)return 1.0;
    return std::clamp(static_cast<double>(*untilDeadline)/durationMs,0.0,1.0);
}
}
