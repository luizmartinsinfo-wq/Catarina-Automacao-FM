#pragma once
#include <algorithm>
#include <cstdint>
#include <cmath>
namespace catarina::refrain {
inline constexpr int fadeOutMs=1000;
inline constexpr int fadeInMs=40;
// Return the first frame at/after a requested timestamp. Clamp to the buffer.
inline std::int64_t frameAtOrAfter(std::int64_t ms,std::int64_t baseUs,int rate,std::int64_t count){
    if(count<=0||rate<=0||ms<0)return 0;
    // Audio marker positions are milliseconds (the editor is limited to 24h).
    const long double delta=static_cast<long double>(ms)*1000-baseUs;
    if(delta<=0)return 0;
    const long double frame=delta*rate/1000000;
    if(frame>=count)return count;
    return static_cast<std::int64_t>(std::ceil(frame));
}
inline double clipGain(std::int64_t frame,std::int64_t frames,int rate){
    if(rate<=0||frames<=1||frame<0||frame>=frames)return 0;
    const auto in=std::min<std::int64_t>(std::max(1,rate*fadeInMs/1000),frames/4);
    const auto out=std::min<std::int64_t>(std::max(1,rate*fadeOutMs/1000),frames/2);
    const double a=in>0?std::min(1.,double(frame)/double(in)):1.;
    const double b=out>0?std::min(1.,double(frames-1-frame)/double(out)):1.;
    return std::min(a,b);
}
inline std::int16_t fadeSample(std::int16_t sample,std::int64_t frame,std::int64_t frames,int rate){
    return static_cast<std::int16_t>(std::lround(sample*clipGain(frame,frames,rate)));
}
}
