#include "fixed_indicator.hpp"
#include "fixed_schedule.hpp"

namespace catarina {
namespace {
std::optional<FixedIndicatorTarget> findIndicator(
    const Timeline& timeline, const std::string& localDate,
    std::int64_t millisOfDay, const std::string& alreadyTriggeredSlot,
    bool waitingForCurrentFixed,
    const std::set<std::string>& recordedSlots,
    std::optional<int> warningMinutes, const std::string& pendingFlexibleBlock) {
    // Um relogio invalido jamais gera uma indicacao enganosa.
    if(millisOfDay < 0 || millisOfDay >= 86400000LL) return {};

    const auto active = timeline.currentBlockId();
    if(timeline.hasStarted() && !active) return {};
    bool reachedActive = !timeline.hasStarted();
    std::optional<FixedIndicatorTarget> best;
    for(const auto& block : timeline.blocks()) {
        bool current = false;
        if(!reachedActive) {
            if(block.id != *active) continue;
            reachedActive = true;
            current = true;
            if(!waitingForCurrentFixed) continue;
        }
        if(!block.hardStart || block.items.empty()) continue;
        const std::string slot = block.date + "|" + std::to_string(block.minuteOfDay);
        if((slot == alreadyTriggeredSlot || recordedSlots.contains(slot))
           && !(current && waitingForCurrentFixed)) continue;
        const auto delay = millisecondsUntilBlock(block,localDate,millisOfDay);
        if(!delay) continue;
        // Sem AR, so anuncia eventos de hoje em diante. Com AR, apresenta
        // tambem horario vencido que ainda ocupa a fila, como AVISO, sem disparo.
        if(!timeline.hasStarted() && *delay < 0) continue;
        if(warningMinutes) {
            const bool waiting = timeline.hasStarted() && block.flexibleStart &&
                block.id == pendingFlexibleBlock && *delay <= 0;
            if(!waiting && (*delay < -5000 ||
                *delay > static_cast<std::int64_t>(*warningMinutes)*60000LL))continue;
        }
        FixedIndicatorTarget target{block.id,block.date,block.minuteOfDay,block.type,*delay,current,block.flexibleStart};
        if(!best)best=target;
        else if(best->date==target.date && best->minuteOfDay==target.minuteOfDay && best->flexible && !target.flexible)best=target;
        else if(best->date!=target.date || best->minuteOfDay!=target.minuteOfDay)break;
    }
    return best;
}
} // namespace
std::optional<FixedIndicatorTarget> nextFixedForIndicator(
    const Timeline& timeline, const std::string& localDate,
    std::int64_t millisOfDay, const std::string& alreadyTriggeredSlot,
    bool waitingForCurrentFixed, const std::set<std::string>& recordedSlots) {
    return findIndicator(timeline,localDate,millisOfDay,alreadyTriggeredSlot,
        waitingForCurrentFixed,recordedSlots,std::nullopt,{});
}
std::optional<FixedIndicatorTarget> nextFixedForWarning(
    const Timeline& timeline, const std::string& localDate,
    std::int64_t millisOfDay, const std::string& alreadyTriggeredSlot,
    bool waitingForCurrentFixed, const std::set<std::string>& recordedSlots,
    int warningMinutes, const std::string& pendingFlexibleBlock) {
    if(warningMinutes<=0)return {};
    return findIndicator(timeline,localDate,millisOfDay,alreadyTriggeredSlot,
        waitingForCurrentFixed,recordedSlots,warningMinutes,pendingFlexibleBlock);
}
} // namespace catarina
