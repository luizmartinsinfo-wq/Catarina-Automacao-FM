#pragma once
#include "audio_markers.hpp"
#include "mix_policy.hpp"
#include <cstdint>
#include <optional>
#include <string>
namespace catarina::mix {
struct PlaybackWindow {
    std::int64_t beginMs=0,endMs=0,durationMs=0;
    std::optional<std::int64_t> mixAtMs; // ponto absoluto de saida
    std::optional<std::int64_t> mixInDurationMs; // tempo do MIX de entrada relativo ao inicio util
    std::optional<std::int64_t> introEndRelativeMs; // fim da intro relativo ao inicio util
};
std::optional<PlaybackWindow> playbackWindow(const std::optional<AudioMarkers>& markers,
                                            std::int64_t fileDurationMs,std::string& error);
Profile traditionalIncomingProfile(ItemType previous,ItemType incoming,
    const PlaybackWindow& previousWindow,Profile rule);
// A nova sobrecarga usa tambem a marcacao de mixagem de entrada.
Profile traditionalIncomingProfile(ItemType previous,ItemType incoming,
    const PlaybackWindow& previousWindow,const PlaybackWindow& incomingWindow,Profile rule);
// Regra unica usada pelo PLAY continuo em cada transicao, inclusive na
// passagem entre blocos. Entre duas musicas, permite CROSSFADE tambem quando
// o bloco muda. Vinhetas e comerciais continuam entrando secos.
Profile operationalIncomingProfile(ItemType previous,ItemType incoming,
    const std::string& previousBlockId,const std::string& incomingBlockId,
    const PlaybackWindow& from,const PlaybackWindow& to,Profile incomingRule);
// R21C: regra operacional de saida. O perfil da faixa que termina define o
// encaixe padrao, independentemente do tipo do proximo item. Primeiro valem
// os marcadores individuais do audio de saida e do audio de entrada.
// Nao gera NENHUM fade nem ducking, inclusive para perfis legados importados.
Profile operationalOutgoingProfile(ItemType previous,ItemType incoming,
    const PlaybackWindow& from,const PlaybackWindow& to,Profile outgoingRule,
    bool incomingSpeech=false);
// Contagem regressiva da introducao; inexistente quando nao foi marcada.
std::optional<std::int64_t> introRemainingMs(const PlaybackWindow& w,
                                            std::int64_t relativePlaybackPositionMs);
std::optional<int> estimatedUsefulSeconds(const AudioMarkers& markers,
                                         std::optional<std::int64_t> fileDurationMs);
}
