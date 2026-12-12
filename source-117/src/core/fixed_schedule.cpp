#include "fixed_schedule.hpp"
#include <chrono>
#include <cctype>
namespace catarina {
namespace {
std::optional<std::chrono::sys_days> day(const std::string& text) {
    if(text.size()!=10 || text[4]!='-' || text[7]!='-') return {};
    for(std::size_t i=0;i<text.size();++i)
        if(i!=4 && i!=7 && !std::isdigit(static_cast<unsigned char>(text[i]))) return {};
    const auto y=std::chrono::year(std::stoi(text.substr(0,4)));
    const auto m=std::chrono::month(static_cast<unsigned>(std::stoi(text.substr(5,2))));
    const auto d=std::chrono::day(static_cast<unsigned>(std::stoi(text.substr(8,2))));
    const std::chrono::year_month_day date{y,m,d};
    if(!date.ok())return {};
    return std::chrono::sys_days{date};
}
}
std::optional<std::int64_t> millisecondsUntilBlock(const Block& block,
    const std::string& localDate, std::int64_t millisOfDay) {
    if(millisOfDay<0 || millisOfDay>=86400000LL ||
       block.minuteOfDay<0 || block.minuteOfDay>=1440)return {};
    const auto now=day(localDate);const auto target=day(block.date);
    if(!now || !target)return {};
    return std::chrono::duration_cast<std::chrono::milliseconds>(*target-*now).count()+
           static_cast<std::int64_t>(block.minuteOfDay)*60000LL - millisOfDay;
}
std::optional<FixedTarget> nextFixedTarget(const Timeline& timeline,
    const std::string& localDate, std::int64_t millisOfDay,
    const std::string& alreadyTriggeredSlot,
    const std::set<std::string>& recordedSlots, bool rigidOnly) {
    if(!timeline.hasStarted())return {};
    const auto active=timeline.currentBlockId();
    if(!active)return {};
    bool pastCurrent=false;
    std::optional<FixedTarget> best;
    for(const auto& block:timeline.blocks()) {
        if(!pastCurrent) {
            if(block.id==*active)pastCurrent=true;
            continue;
        }
        if(!block.hardStart || block.items.empty() || block.date<localDate || (rigidOnly && block.flexibleStart))continue;
        const std::string slot=block.date+"|"+std::to_string(block.minuteOfDay);
        if(slot==alreadyTriggeredSlot || recordedSlots.contains(slot))continue;
        auto until=millisecondsUntilBlock(block,localDate,millisOfDay);
        // Nao disparar um FIXO antigo depois de suspensao do Windows,
        // pausa prolongada ou ajuste manual do relogio. Tolerancia de 5s.
        if(!until || *until< -5000)continue;
        if(!best)best=FixedTarget{block.id,slot,*until,block.flexibleStart};
        else if(best->slotKey==slot && best->flexible && !block.flexibleStart)best=FixedTarget{block.id,slot,*until,false};
        else if(best->slotKey!=slot)break;
    }
    return best;
}
bool nextCivilDay(const std::string& sessionDate,const std::string& localDate){
    const auto from=day(sessionDate),to=day(localDate);
    return from&&to&&*to-*from==std::chrono::days{1};
}
bool flexibleMustFire(std::int64_t elapsedMs,int waitSeconds,bool audioFinished){
    return audioFinished || (waitSeconds>0 && elapsedMs>=static_cast<std::int64_t>(waitSeconds)*1000);
}
}
