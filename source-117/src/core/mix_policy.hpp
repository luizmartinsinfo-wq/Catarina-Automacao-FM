#pragma once
#include "timeline.hpp"
#include <cstdint>
#include <optional>
#include <string>

namespace catarina::mix {

// Este contrato NAO reproduz audio. Serve para perfis, validacao e
// planejamento deterministico de sobreposicoes; a playlist nao e alterada.
enum class Style { Sequential=0, Crossfade=1, Bridge=2, DryOverlap=3 };
// DryOverlap: comecar o proximo arquivo ANTES do final util, sem rampas de volume.
struct Profile {
    Style style=Style::Sequential;
    std::int64_t overlapMs=0;
    int duckDb=0;
    std::int64_t fadeInMs=0;
    std::int64_t fadeOutMs=0;
    bool protectSpeech=false; // runtime only: no automatic overlap before/after speech
};
struct Globals {
    // R21C: o perfil pertence ao AUDIO QUE ESTA TERMINANDO.
    // Proximo cue inicia ANTES do final util do atual, no volume integral.
    Profile music{Style::DryOverlap,5000,0,0,0};
    Profile vinheta{Style::DryOverlap,2000,0,0,0};
    Profile commercial{Style::DryOverlap,2000,0,0,0};
    Profile other{Style::DryOverlap,2000,0,0,0};
    // R21Z18B: perfis de PASSAGEM para LOCUCOES (AUTOLOC, TTS, gravadas)
    // e para a ULTIMA fala da Hora Certa -> proxima musica.
    // Estes perfis nao misturam HORA_XX com MIN_YY nem alteram BG/ducking.
    Profile locucao{Style::DryOverlap,1800,0,0,0};
    Profile horaCerta{Style::DryOverlap,2000,0,0,0};
};

// Nunca usar o caminho ou o UID de uma ocorrencia na playlist para o override.
const Profile& category(const Globals& globals,ItemType type);
// A proxima ocorrencia vem de Timeline::upcoming(), portanto adjacente.
// Aceita somente continuacao MUSICAL na mesma data, sem FIXO/MAPA.
bool horaCertaCanMixNext(const Block& currentBlock,const Block& nextBlock,
                         const Item& next);
bool validProfile(const Profile& profile,std::string& error);

struct CrossfadePlan {
    std::int64_t firstStartMs=0;
    std::int64_t secondStartMs=0;
    std::int64_t firstEndMs=0;
    std::int64_t secondEndMs=0;
    std::int64_t overlapMs=0;
    bool simultaneous=false;
};
std::optional<CrossfadePlan> previewCrossfade(std::int64_t outgoingDurationMs,
    std::int64_t incomingDurationMs,const Profile& incomingRule);

// Uma VINHETA PONTE sobrepoe o fim da musica A e o inicio da musica B.
// Nenhum audio e cortado ou omitido; todos os instantes sao relativos a A=0.
struct BridgePlan {
    std::int64_t musicAStartMs=0;
    std::int64_t musicAEndMs=0;
    std::int64_t vinhetaStartMs=0;
    std::int64_t vinhetaEndMs=0;
    std::int64_t musicBStartMs=0;
    std::int64_t musicBEndMs=0;
    std::int64_t leadOverAms=0;
    std::int64_t tailOverBms=0;
    int duckDb=0;
    std::int64_t overlapMusicABms=0; // intervalo com 3 audios simultaneos, quando permitido
};
std::optional<BridgePlan> previewBridge(std::int64_t musicADurationMs,
    std::int64_t vinhetaDurationMs,std::int64_t musicBDurationMs,
    const Profile& vinhetaRule,
    const Profile& musicRule);

} // namespace catarina::mix
