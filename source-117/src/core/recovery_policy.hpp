#pragma once
#include "timeline.hpp"
#include <cstdint>
#include <string>
#include <vector>
#include <optional>

namespace catarina::recovery {
// Circuit breaker: no maximo duas tentativas em dez minutos.
std::vector<std::int64_t> recentRestarts(const std::vector<std::int64_t>& history,
                                         std::int64_t nowMs,
                                         std::int64_t windowMs=600000);
bool mayRestart(const std::vector<std::int64_t>& history,std::int64_t nowMs,
                int maximum=2);
// Nao aceitar proximo ID arbitrario ou legado apos mudanca da GRADE.
// O candidato deve vir IMEDIATAMENTE apos o ultimo ID registrado no diario.
// Resume only a confirmed musical cue away from a transition. Rewind a
// small margin because decoder telemetry is sampled, not a sample clock.
inline std::optional<std::int64_t> musicalResumeOffset(
    ItemType type,std::int64_t position,std::int64_t duration,
    std::optional<std::int64_t> nextCueMs,bool alreadyRetried){
    if(type!=ItemType::Music||alreadyRetried||position<5000||
       duration<=0||position>=duration||duration-position<15000||
       (nextCueMs&&*nextCueMs<10000))return std::nullopt;
    return position-1000;
}
bool verifiedFollowingItem(const Timeline& timeline,const std::string& previousId,
                           const std::string& nextId);
}
