#pragma once
#include "timeline.hpp"
#include <cstdint>
#include <optional>
#include <string>

namespace catarina {

// Contrato inicial para futura interface Catarina Marcadores.
// Chave e codigo PERMANENTE do acervo (nao caminho nem item da playlist).
// Marcadores nao modificam MP3; o PLAY tradicional nao aplica cortes.
struct AudioMarkers {
    std::string recordId;
    std::int64_t usefulStartMs=0;
    std::optional<std::int64_t> usefulEndMs;  // ausente => NAO cortar o final
    std::optional<std::int64_t> mixPointMs;   // MIX DE SAIDA: ponto absoluto no arquivo (legado)
    // MIX DE ENTRADA: no ENCAIXE SECO, duracao de sobreposicao com o audio anterior;
    // no perfil Crossfade legado, ainda e o tempo de fade-in. Nunca corta intro.
    std::optional<std::int64_t> mixInDurationMs;
    // FIM DA INTRO / VOZ: instante absoluto em que termina a fala do locutor.
    // E so uma indicacao/cue; nunca corta a musica nem altera o microfone.
    std::optional<std::int64_t> introEndMs;
};

struct MarkerWindow {
    std::int64_t startMs=0;
    std::optional<std::int64_t> endMs;
    std::optional<std::int64_t> effectiveDurationMs;
};

// Conservador: rejeita marcas invalidas; nenhum corte baseado so em silencio.
std::optional<MarkerWindow> validateMarkers(const AudioMarkers& markers,
                                             std::optional<std::int64_t> fileDurationMs,
                                             std::string& error);

struct TransitionPreview {
    bool eligibleForCrossfade=false;
    std::int64_t overlapMs=0;
    bool dryIncoming=true;
};
// Apenas calculo/previsualizacao para futura engine de 2 decks.
TransitionPreview previewTransition(ItemType outgoing, ItemType incoming,
                                    const MarkerWindow& from,
                                    const MarkerWindow& to,
                                    std::int64_t requestedCrossfadeMs);
}
