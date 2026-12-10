#pragma once
// Converte a Timeline operacional em entrada SOMENTE-LEITURA do calculo.
// Este adapter usa o contrato publico timeline.hpp do Catarina Qt.
#include "forecast_long_horizon.hpp"
#include "timeline.hpp"
#include <unordered_map>
#include <set>

namespace catarina::long_forecast {
struct FixedClock {
    std::string localDate;
    std::int64_t millisOfDay = 0;
    int defaultWaitSeconds = 120;
    std::set<std::string> recordedSlots;
    std::string pendingFlexibleBlock;
    bool waitingCurrent = false;
    bool overridesStops = true;
};
Kind translateItem(const catarina::Item& item);
Input fromTimeline(const catarina::Timeline& timeline,std::int64_t nowUnixMs,
       std::optional<std::int64_t> remainingCurrentMs,
       const std::unordered_map<std::string,std::int64_t>& usefulDurationsMs,
       const std::unordered_map<std::string,std::int64_t>& outgoingMixLeadMs,
       const std::vector<ProgramTarget>& watchedPrograms,
       std::optional<std::int64_t> firstCueInMs={},bool suspended=false,const FixedClock& fixed={});
}
