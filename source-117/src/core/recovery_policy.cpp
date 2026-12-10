#include "recovery_policy.hpp"
#include <algorithm>
namespace catarina::recovery {
std::vector<std::int64_t> recentRestarts(const std::vector<std::int64_t>& history,
                                         std::int64_t nowMs,std::int64_t windowMs){
    std::vector<std::int64_t> kept;
    if(windowMs<=0)return kept;
    for(const auto timestamp:history){
        if(timestamp<=nowMs && timestamp>nowMs-windowMs)
            kept.push_back(timestamp);
    }
    std::sort(kept.begin(),kept.end());
    kept.erase(std::unique(kept.begin(),kept.end()),kept.end());
    return kept;
}
bool mayRestart(const std::vector<std::int64_t>& history,std::int64_t nowMs,int maximum){
    return maximum>0 && static_cast<int>(recentRestarts(history,nowMs).size())<maximum;
}
bool verifiedFollowingItem(const Timeline& timeline,const std::string& previousId,
                           const std::string& nextId){
    if(previousId.empty() || nextId.empty() || previousId==nextId)return false;
    bool foundPrevious=false;
    for(const auto& block:timeline.blocks()){
        for(const auto& item:block.items){
            if(foundPrevious)return item.id==nextId;
            if(item.id==previousId)foundPrevious=true;
        }
    }
    return false;
}
}
