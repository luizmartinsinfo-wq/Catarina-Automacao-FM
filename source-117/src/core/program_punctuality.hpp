#pragma once
// CATARINA FM — R21Z18D — observacao de pontualidade, SEM comandos para o AR.
// Os horarios agendados devem ser convertidos em milissegundos Unix LOCAIS
// na camada Qt. Nunca deduzir o inicio de um programa apenas pelo relogio.
#include "forecast_long_horizon.hpp"
#include "timeline.hpp"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace catarina::punctuality {
struct ProgramOccurrence {
    std::string programId;             // chave persistente do cadastro de programa
    std::string programName;
    std::string localDate;             // yyyy-MM-dd
    int startMinute=0;                // 0 a 1439
    std::int64_t scheduledUnixMs=0;
    int toleranceMinutes=2;
    bool monitored=true;
    // Opcional: ID da OCORRENCIA selecionada como inicio deste programa.
    // Se vazio, o sistema procura bloco MUSICAL de inicio exato.
    std::string explicitItemId;
    // Identidade persistente da VINHETA/FAIXA DE ABERTURA do programa.
    // Resolve a ocorrencia do dia por caminho do audio, sem reaproveitar UID
    // de uma Grade anterior; nunca utiliza apenas o titulo do arquivo.
    std::string openingAudioPath;
};

enum class AnchorKind{Explicit,OpeningAudio,ExactMusicalBlock,Missing,OutOfRange};
struct ResolvedAnchor {
    ProgramOccurrence source;
    std::string firstItemId;
    AnchorKind kind=AnchorKind::Missing;
    std::string warning;
};
// Mapeamento conservador: nao associar programa a bloco MAPA nem ao bloco
// 'mais proximo'. Exige Musical/Grade com dia e minuto exatos, ou marco manual.
std::vector<ResolvedAnchor> resolveAnchors(const std::vector<ProgramOccurrence>& occurrences,
                                            const Timeline& timeline);

enum class PunctualityState {
    OnTime, Ahead, Late, Approximate, Conditional, MissingMarker, OutOfHorizon
};
struct ProgramRow {
    ProgramOccurrence source;
    std::optional<std::int64_t> predictedUnixMs;
    std::optional<std::int64_t> deviationMs;
    long_forecast::Confidence confidence=long_forecast::Confidence::Unknown;
    PunctualityState state=PunctualityState::MissingMarker;
    AnchorKind anchor=AnchorKind::Missing;
    std::string anchorItemId; // origem exata (ID da ocorrencia, nao titulo)
    std::string warning;
};
struct Dashboard {
    int horizonHours=24;
    std::vector<ProgramRow> programs;   // ordenado pelo horario agendado
    std::optional<std::size_t> nextProgram; // proximo horario cadastrado, mesmo se sem marco
    bool continuousToHorizon=false;
    std::string warning;
};
Dashboard calculate(const Timeline& timeline, long_forecast::Input current,
                    const std::vector<ProgramOccurrence>& occurrences,
                    const long_forecast::Config& config);
// Renderizador textual puro para mensagens, logs e testes. Sem 'pontual' falso
// quando duracao/pausa/marco nao sao confiaveis.
std::string stateLabel(PunctualityState state);
} // namespace catarina::punctuality
