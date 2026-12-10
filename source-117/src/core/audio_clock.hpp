#pragma once
#include <cstdint>
#include <vector>
namespace catarina::mix {
// Amostra da posicao efetiva reportada por um deck Qt (ou outro backend).
// playing/ended sao mutualmente exclusivos e a duracao e UTIL.
struct AudioClockSample {
    std::int64_t cueStartMs=0;
    std::int64_t usefulPositionMs=0;
    std::int64_t usefulDurationMs=0;
    bool playing=false;
    bool ended=false;
};
// Um relógio de audio monotônico: nunca avança a música baseada apenas no
// wall clock enquanto o backend ainda não iniciou ou está buffering.
// wallElapsedMs é usado SOMENTE antes de qualquer cue ter sido iniciado.
std::int64_t audibleTimelineTime(std::int64_t lastMs,
    std::int64_t wallElapsedMs, bool hasStarted,
    const std::vector<AudioClockSample>& samples);
}
