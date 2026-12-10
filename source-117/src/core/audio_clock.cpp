#include "audio_clock.hpp"
#include <algorithm>
namespace catarina::mix {
std::int64_t audibleTimelineTime(std::int64_t lastMs,
    std::int64_t wallElapsedMs,bool hasStarted,
    const std::vector<AudioClockSample>& samples){
    if(!hasStarted) return std::max(lastMs,std::max<std::int64_t>(0,wallElapsedMs));
    std::int64_t result=lastMs;
    for(const auto& s:samples){
        if(s.usefulDurationMs<=0 || (!s.playing && !s.ended))continue;
        const auto elapsed=s.ended?s.usefulDurationMs:
            std::clamp(s.usefulPositionMs,std::int64_t(0),s.usefulDurationMs);
        result=std::max(result,s.cueStartMs+elapsed);
    }
    return result;
}
}
