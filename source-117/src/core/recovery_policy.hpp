#pragma once
#include "timeline.hpp"
#include <cstdint>
#include <string>
#include <vector>
#include <optional>

namespace catarina::recovery {
// A stalled UI is not evidence of a stalled worker. Start measuring only
// when a status probe actually fails, and require repeated failed probes.
struct WorkerHealth {
    static constexpr std::int64_t minimumFailureMs=8000;
    static constexpr int minimumFailedProbes=3;
    std::optional<std::int64_t> firstFailure;
    int failedProbes=0;
    void healthy(){firstFailure.reset();failedProbes=0;}
    bool failed(std::int64_t nowMs){
        if(!firstFailure||nowMs<*firstFailure){firstFailure=nowMs;failedProbes=0;}
        if(failedProbes<minimumFailedProbes)++failedProbes;
        return failedProbes>=minimumFailedProbes&&nowMs-*firstFailure>=minimumFailureMs;
    }
};
// A read-only attach probe can be repeated; never repeat a PLAY or STOP.
inline bool mayRetryAttach(int attempt){return attempt>=0&&attempt<2;}
// Restart admission uses live worker evidence, not the age of cached UI polling.
inline bool interfaceRestartWindow(bool audible,std::int64_t position,std::int64_t duration,
                                   std::optional<std::int64_t> nextCueMs){
    constexpr std::int64_t margin=45000;
    return audible&&position>=0&&duration>position&&duration-position>=margin&&
           (!nextCueMs||*nextCueMs>=margin);
}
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
