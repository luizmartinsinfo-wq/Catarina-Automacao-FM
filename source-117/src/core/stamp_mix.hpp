#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace catarina::stampmix {
inline double envelope(std::int64_t frame,std::int64_t count,int rate,int inMs,int outMs){
    if(frame<0||frame>=count||rate<=0)return 0;
    auto n=[&](int ms){return std::min<std::int64_t>(count/2,std::int64_t(rate)*std::max(0,ms)/1000);};
    const auto a=n(inMs),b=n(outMs);
    return std::min(a?std::min(1.,double(frame)/a):1.,b?std::min(1.,double(count-1-frame)/b):1.);
}
inline std::int16_t sample(double value){return static_cast<std::int16_t>(std::lround(std::clamp(value,-32768.,32767.)));}
inline double overlay(double base,double voice,double level,double musicLevel,double fade){
    fade=std::clamp(fade,0.,1.);return base*(1.-fade*(1.-std::clamp(musicLevel,0.,1.)))+voice*std::clamp(level,0.,2.)*fade;
}
}
