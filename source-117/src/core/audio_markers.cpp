#include "audio_markers.hpp"
#include <algorithm>

namespace catarina {
std::optional<MarkerWindow> validateMarkers(const AudioMarkers& m,
                                             std::optional<std::int64_t> duration,
                                             std::string& error) {
    error.clear();
    if(m.recordId.empty()) {error="Audio sem ID do acervo";return std::nullopt;}
    if(m.usefulStartMs<0 || (duration && (*duration<=0 || m.usefulStartMs>=*duration))) {
        error="Inicio util fora do arquivo";return std::nullopt;
    }
    if(m.usefulEndMs && (*m.usefulEndMs<=m.usefulStartMs ||
        (duration && *m.usefulEndMs>*duration))) {
        error="Final util invalido: corte rejeitado";return std::nullopt;
    }
    const auto limit=m.usefulEndMs?m.usefulEndMs:duration;
    if(m.mixPointMs && (*m.mixPointMs<m.usefulStartMs ||
        (limit && *m.mixPointMs>*limit))) {
        error="Ponto de mixagem de saida fora da area util";return std::nullopt;
    }
    if(m.mixInDurationMs && (*m.mixInDurationMs<0 ||
        *m.mixInDurationMs>24LL*3600000 ||
        (limit && *m.mixInDurationMs>*limit-m.usefulStartMs))) {
        error="Tempo de mixagem de entrada ultrapassa a duracao util";return std::nullopt;
    }
    if(m.introEndMs && (*m.introEndMs<=m.usefulStartMs ||
        (limit && *m.introEndMs> *limit))) {
        error="Fim da introducao deve ficar apos o inicio util e antes do final util";
        return std::nullopt;
    }
    MarkerWindow out{m.usefulStartMs, m.usefulEndMs,{}};
    if(limit)out.effectiveDurationMs=*limit-m.usefulStartMs;
    return out;
}
TransitionPreview previewTransition(ItemType a, ItemType b,
                                    const MarkerWindow& from,
                                    const MarkerWindow& to,
                                    std::int64_t requestedMs) {
    TransitionPreview out;
    if(a!=ItemType::Music || b!=ItemType::Music || requestedMs<=0 ||
       !from.effectiveDurationMs || !to.effectiveDurationMs)return out;
    // Somente musica->musica pode ter overlap; jamais sobrepor entradas secas
    // de vinhetas, comerciais e chamadas com crossfade musical automaticamente.
    out.overlapMs=std::min({requestedMs,*from.effectiveDurationMs/2,
                           *to.effectiveDurationMs/2});
    out.eligibleForCrossfade=out.overlapMs>0;
    out.dryIncoming=!out.eligibleForCrossfade;
    return out;
}
}
