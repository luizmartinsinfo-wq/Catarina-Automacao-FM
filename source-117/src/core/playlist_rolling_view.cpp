#include "playlist_rolling_view.hpp"
#include "playlist_forecast.hpp"
#include <algorithm>
#include <optional>

namespace catarina {
namespace {
bool atOrAfter(const Block& b,const std::string& date,int minute){
    return b.date>date || (b.date==date && b.minuteOfDay>=minute);
}
bool after(const Block& b,const std::string& date,int minute){
    return b.date>date || (b.date==date && b.minuteOfDay>minute);
}
int fallbackDuration(const Item& item){
    if(item.durationSeconds>0) return item.durationSeconds;
    switch(item.type){
        case ItemType::Music: return 210;
        case ItemType::Vinheta: return 20;
        case ItemType::Commercial: return 30;
        case ItemType::Pause: return 1;
        case ItemType::Tts: return 90;
        case ItemType::Txt: return 120;
        default: return 60;
    }
}
}
RollingPlaylistView rollingPlaylistView(const std::vector<Block>& blocks,
    const std::string& nowDate,int nowMinute,
    const std::string& endDate,int endMinute,
    const std::string& onAirId,const std::string& focusBlockId,
    const std::string& manualDate,int manualMinute,
    std::size_t historyItems,int aheadHours,
    const std::unordered_map<std::string,int>& usefulDurations){
    RollingPlaylistView result;
    // Work with block offsets, not a temporary entry per item. Only search
    // individual IDs when the live anchor is actually relevant.
    std::optional<std::size_t> focusByOnAir, focusByBlock, focusAtOrAfter, lastBefore, todayNext, todayLast;
    std::optional<int> todayLastMinute;
    const bool manual=!manualDate.empty();
    const auto& date=manual?manualDate:nowDate;
    const int minute=manual?manualMinute:nowMinute;
    const bool seekLive=!manual&&!onAirId.empty();
    for(const auto& b:blocks){
        const auto begin=result.total;
        result.total+=b.items.size();
        if(b.items.empty())continue;
        if(!focusBlockId.empty()&&b.id==focusBlockId&&!focusByBlock)focusByBlock=begin;
        if(seekLive&&!focusByBlock){
            // Last match, consistent with the old implementation even if a
            // caller supplies invalid duplicate occurrence IDs.
            for(std::size_t i=0;i<b.items.size();++i)
                if(b.items[i].id==onAirId)focusByOnAir=begin+i;
        }
        if(b.date==nowDate){
            if(b.minuteOfDay>=nowMinute&&!todayNext)todayNext=begin;
            if(b.minuteOfDay<nowMinute&&(!todayLastMinute||*todayLastMinute!=b.minuteOfDay)){
                todayLast=begin;todayLastMinute=b.minuteOfDay;
            }
        }
        if(atOrAfter(b,date,minute)){if(!focusAtOrAfter)focusAtOrAfter=begin;}
        else lastBefore=result.total-1;
    }
    if(result.total==0)return result;
    if(focusByBlock)result.focus=*focusByBlock;
    else if(manual)result.focus=focusAtOrAfter.value_or(lastBefore.value_or(0));
    else if(focusByOnAir)result.focus=*focusByOnAir;
    else result.focus=todayNext.value_or(todayLast.value_or(focusAtOrAfter.value_or(lastBefore.value_or(0))));

    result.first=result.focus>historyItems?result.focus-historyItems:0;
    const int budget=std::clamp(aheadHours,1,24)*3600;
    int estimated=0;
    result.last=result.focus;
    std::size_t begin=0;
    for(const auto& b:blocks){
        const auto end=begin+b.items.size();
        if(end<=result.focus||b.items.empty()){begin=end;continue;}
        if(after(b,endDate,endMinute))break;
        for(auto i=std::max(begin,result.focus);i<end;++i){
            if(i>result.focus&&estimated>=budget)break;
            const auto& item=b.items[i-begin];
            const auto util=usefulDurations.find(item.id);
            const int duration=forecast::isPendingItem(item)?0:
                (util!=usefulDurations.end()&&util->second>0?util->second:fallbackDuration(item));
            estimated+=duration;
            result.last=i+1;
        }
        if(estimated>=budget)break;
        begin=end;
    }
    result.estimatedAheadSeconds=estimated;
    return result;
}
}
