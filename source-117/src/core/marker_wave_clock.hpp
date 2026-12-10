#pragma once
#include <cstdint>
#include <algorithm>
namespace catarina {
// Continuous PCM sample clock, independent of decoder buffer timestamps.
class MarkerWaveClock {
    long double elapsed_=0;
public:
    std::int64_t elapsedUs() const { return static_cast<std::int64_t>(elapsed_); }
    std::int64_t append(std::int64_t frames,int rate) {
        const auto base=elapsedUs();
        if(frames>0&&rate>0)elapsed_+=static_cast<long double>(frames)*1000000.0L/rate;
        return base;
    }
};
}
