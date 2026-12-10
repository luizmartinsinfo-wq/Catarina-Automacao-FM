#include "daily_contract.hpp"
#include <unordered_set>
#include <string_view>
#include <utility>

namespace catarina::daily {
bool validate(const Timeline& timeline,std::string& error) {
    error.clear();
    // Views are valid throughout the const validation pass; no ID copies.
    std::unordered_set<std::string_view> blockIds,itemIds;
    const Block* previous=nullptr;
    blockIds.reserve(timeline.blocks().size());
    std::size_t count=0;for(const auto& b:timeline.blocks())count+=b.items.size();
    itemIds.reserve(count);
    for(const auto& b:timeline.blocks()) {
        if(b.id.empty() || !blockIds.insert(b.id).second) {
            error="ID de bloco ausente ou repetido";return false;
        }
        if(b.date.size()!=10 || b.minuteOfDay<0 || b.minuteOfDay>1439) {
            error="Data ou horario de bloco invalido";return false;
        }
        if(previous && previous->date>b.date) {
            error="Dias fora de ordem";return false;
        }
        if(previous && previous->date==b.date && previous->minuteOfDay>b.minuteOfDay) {
            error="Blocos do mesmo dia fora da ordem";return false;
        }
        for(const auto& item:b.items) {
            if(item.id.empty() || !itemIds.insert(item.id).second) {
                error="Identidade de audio ausente ou repetida";return false;
            }
        }
        previous=&b;
    }
    return true;
}
std::vector<Day> split(const Timeline& timeline,std::string& error) {
    if(!validate(timeline,error))return {};
    std::vector<Day> days;
    for(const auto& b:timeline.blocks()){
        if(days.empty()||days.back().date!=b.date)days.push_back(Day{b.date,{}});
        days.back().blocks.push_back(b);
    }
    return days;
}
}
