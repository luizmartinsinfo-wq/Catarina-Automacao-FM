#include "forecast_timeline_adapter.hpp"
#include "playlist_forecast.hpp"
#include "fixed_schedule.hpp"
#include <algorithm>

namespace catarina::long_forecast {
Kind translateItem(const catarina::Item& i){
    if(catarina::forecast::isPendingItem(i))
        return Kind::Pending;
    if(catarina::forecast::isHoraCertaCommand(i))return Kind::HoraCerta;
    switch(i.type){
      case ItemType::Music:return Kind::Music;
      case ItemType::Vinheta:return Kind::Vinheta;
      case ItemType::Commercial:return Kind::Commercial;
      case ItemType::Tts:return Kind::Tts;
      case ItemType::Txt:return Kind::Txt;
      case ItemType::Pause:return Kind::Pause;
      case ItemType::Track:return Kind::TrackLoop;
      default:return Kind::Other;
    }
}
Input fromTimeline(const catarina::Timeline& timeline,std::int64_t nowUnixMs,
       std::optional<std::int64_t> remainingCurrentMs,
       const std::unordered_map<std::string,std::int64_t>& usefulDurationsMs,
       const std::unordered_map<std::string,std::int64_t>& outgoingMixLeadMs,
       const std::vector<ProgramTarget>& watchedPrograms,
       std::optional<std::int64_t> firstCueInMs,bool suspended,const FixedClock& fixed){
    Input in;
    in.nowUnixMs=nowUnixMs;in.remainingCurrentMs=remainingCurrentMs;
    in.firstCueInMs=firstCueInMs;in.arSuspended=suspended;in.targets=watchedPrograms;
    const auto playing=timeline.current();
    if(!playing)return in;
    in.fixedOverridesStops=fixed.overridesStops;
    bool started=false;
    // Escolher o primeiro bloco disparavel do minuto; rigido prevalece sobre flexivel.
    std::unordered_map<std::string,const Block*> targets;
    const auto active=timeline.currentBlockId();
    bool future=false;
    for(const auto& b:timeline.blocks()){
        if(!future){if(active&&b.id==*active)future=true;continue;}
        if(!b.hardStart||b.items.empty())continue;
        const auto slot=b.date+"|"+std::to_string(b.minuteOfDay);
        if(fixed.recordedSlots.contains(slot))continue;
        const auto until=millisecondsUntilBlock(b,fixed.localDate,fixed.millisOfDay);
        if(!until||(*until< -5000&&b.id!=fixed.pendingFlexibleBlock))continue;
        auto it=targets.find(slot);
        if(it==targets.end()||(it->second->flexibleStart&&!b.flexibleStart))targets[slot]=&b;
    }
    for(const auto& b:timeline.blocks()){
        for(std::size_t index=0;index<b.items.size();++index){
            const auto& i=b.items[index];
            if(i.id==playing->id)started=true;
            if(!started)continue;
            const auto d=usefulDurationsMs.find(i.id);
            const auto lead=outgoingMixLeadMs.find(i.id);
            Event e;
            e.itemId=i.id;e.blockId=b.id;e.blockDate=b.date;e.kind=translateItem(i);
            e.knownDurationMs=d!=usefulDurationsMs.end()?d->second:
                std::int64_t(i.durationSeconds)*1000;
            e.outgoingLeadMs=lead!=outgoingMixLeadMs.end()?lead->second:0;
            e.hardStart=b.hardStart&&index==0;
            if(e.hardStart&&!fixed.localDate.empty()){
                const auto slot=b.date+"|"+std::to_string(b.minuteOfDay);
                const auto target=targets.find(slot);
                const auto until=millisecondsUntilBlock(b,fixed.localDate,fixed.millisOfDay);
                e.hardStart=target!=targets.end()&&target->second==&b;
                if(e.hardStart&&until){
                    e.fixedOffsetMs=*until;
                    e.flexibleStart=b.flexibleStart;
                    e.fixedWaitSeconds=std::clamp(b.fixedWaitSeconds<0?fixed.defaultWaitSeconds:b.fixedWaitSeconds,0,3600);
                }
                if(in.ordered.empty()&&fixed.waitingCurrent&&until){
                    in.currentStartDelayMs=std::max<std::int64_t>(0,*until);
                    in.remainingCurrentMs=e.knownDurationMs>0?std::optional<std::int64_t>(e.knownDurationMs):std::nullopt;
                }
            }
            in.ordered.push_back(std::move(e));
        }
    }
    return in;
}
}
