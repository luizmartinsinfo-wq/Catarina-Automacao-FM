#pragma once
#include <algorithm>
#include <cstdint>
#include <optional>
namespace catarina {
struct RefrainRange { std::int64_t startMs, endMs; };
inline std::optional<RefrainRange> resolveRefrainRange(std::int64_t start, std::int64_t end, std::int64_t duration, int defaultSeconds=15) {
    if (duration<=0 || start<0 || start>=duration || (end>=0 && end<=start)) return std::nullopt;
    const auto limit=std::int64_t(std::clamp(defaultSeconds, 5, 60))*1000;
    const auto resolved=end>=0?std::min(end,duration):start+std::min(limit,duration-start);
    if(resolved<=start)return std::nullopt;
    return RefrainRange{start,resolved};
}
// Editing the start beyond the previous end creates a new default interval.
// Editing the end never crosses the current start.
inline RefrainRange editRefrainRange(std::int64_t start,std::int64_t end,std::int64_t duration,bool editingStart,int defaultSeconds=15,std::int64_t previousEnd=-1){
    duration=std::max<std::int64_t>(1,duration);
    start=std::clamp<std::int64_t>(start,0,duration-1);
    if(end<=start){
        if(!editingStart&&previousEnd>start)end=previousEnd;
        else end=start+std::int64_t(std::clamp(defaultSeconds,5,60))*1000;
    }
    end=std::clamp<std::int64_t>(end,start+1,duration);
    return {start,end};
}
}
