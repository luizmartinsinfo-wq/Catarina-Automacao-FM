#pragma once
#include <cstdint>
#include <string_view>

namespace catarina::probe {
// Parse only FFmpeg's input-container duration, never progress/output clocks.
// Reject unavailable, invalid or over-24h metadata without inventing a time.
inline std::int64_t durationMs(std::string_view log){
    constexpr std::string_view label="Duration: ";
    const auto input=log.find("Input #0,");
    if(input==std::string_view::npos)return 0;
    const auto pos=log.find(label,input);
    if(pos==std::string_view::npos)return 0;
    auto value=log.substr(pos+label.size());
    if(value.size()<11)return 0;
    auto digit=[](char c){return c>='0'&&c<='9';};
    if(!digit(value[0])||!digit(value[1])||value[2]!=':'||
       !digit(value[3])||!digit(value[4])||value[5]!=':'||
       !digit(value[6])||!digit(value[7])||value[8]!='.'||
       !digit(value[9])||!digit(value[10]))return 0;
    const auto pair=[&](int n){return (value[n]-'0')*10+value[n+1]-'0';};
    const int h=pair(0),m=pair(3),s=pair(6);
    if(h>24||m>=60||s>=60)return 0;
    std::int64_t ms=((h*60LL+m)*60+s)*1000+pair(9)*10;
    if(value.size()>11&&digit(value[11]))ms+=value[11]-'0';
    return ms>0&&ms<=86400000?ms:0;
}
}
