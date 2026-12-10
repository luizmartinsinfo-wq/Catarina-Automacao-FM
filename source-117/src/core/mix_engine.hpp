#pragma once
#include "mix_policy.hpp"
#include <cstdint>
#include <optional>

namespace catarina::mix {
// Engine de planejamento + automacao de ganho de uma PRE-ESCUTA isolada.
// Nao altera a timeline, nao remove itens nem controla a saida AR.
struct LivePreviewPlan {
    std::int64_t durationA=0, durationB=0, durationV=0;
    std::int64_t startB=0, startV=0, end=0;
    std::int64_t fadeA=0, fadeB=0, fadeVIn=0, fadeVOut=0;
    std::int64_t overlapAB=0;
    int duckDb=0;
    bool bridge=false;
};
struct LivePreviewGains { double a=0, b=0, v=0; };
// Modo sem atenuacao, APENAS para testar a VINHETA PONTE com 3 decks.
// A soma pode ultrapassar 1.0. Nao usar em saida AR sem mixer/limiter apropriado.
enum class PreviewGainMode { Standard, FullVolumeBridge };
std::optional<LivePreviewPlan> planLivePreview(
    std::int64_t durationA, std::int64_t durationB,
    std::int64_t durationV, const Profile& musicA, const Profile& musicB, const Profile& vinheta);
LivePreviewGains gainsAt(const LivePreviewPlan& plan, std::int64_t elapsedMs,
                         PreviewGainMode mode=PreviewGainMode::Standard);
} // namespace catarina::mix
