#pragma once
// CATARINA FM — MOTOR DE PREVISAO ESTENDIDA v1.0
// Biblioteca observacional: nao altera, move ou dispara audio no AR.
// Integracao ao modelo Timeline/Qt e intencionalmente isolada do audio.
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace catarina::long_forecast {

enum class Kind { Music, Vinheta, Commercial, Tts, Other, HoraCerta,
                  Pending, Pause, TrackLoop, Txt, FixedBoundary };

enum class Confidence { Exact, Approximate, OperatorDependent, Unknown };

struct Event {
    std::string itemId;  // UID de ocorrencia unico da Playlist (nao codigo do Acervo)
    std::string blockId;
    std::string blockDate; // yyyy-MM-dd, apenas rotulo; nunca usado para reiniciar a soma
    Kind kind = Kind::Other;
    // 0 ou negativo indica que o probe ainda nao encontrou duracao.
    std::int64_t knownDurationMs = 0;
    // Anticipacao de entrada do audio SEGUINTE (marcador/mix, maximo limitado).
    std::int64_t outgoingLeadMs = 0;
    bool hardStart = false; // primeiro item de bloco FIXO; duracao normal preservada
    std::optional<std::int64_t> fixedOffsetMs; // horario civil relativo a now, nao a soma da fila
    bool flexibleStart = false;
    int fixedWaitSeconds = 120; // 0 = aguardar fim
};

struct ProgramTarget {
    std::string name;
    std::string firstItemId;   // Selecionado na Playlist, nunca inferido so por hora.
    std::int64_t scheduledUnixMs = 0; // inicio local convertido em timestamp pelo Qt
};

struct Config {
    int horizonHours = 24; // aceita 12,24,48,72
    std::int64_t musicFallbackMs = 210000;
    std::int64_t vinhetaFallbackMs = 18000;
    std::int64_t commercialFallbackMs = 30000;
    std::int64_t ttsFallbackMs = 60000;
    std::int64_t horaCertaFallbackMs = 12000;
    std::int64_t otherFallbackMs = 60000;
};

struct Input {
    std::int64_t nowUnixMs = 0;
    // Comecar pelo item ATUAL (index 0) seguido dos itens FUTUROS, na ordem real.
    std::vector<Event> ordered;
    std::optional<std::int64_t> remainingCurrentMs;
    // Na transicao do mix em execucao, o tempo exato ate a proxima entrada.
    std::optional<std::int64_t> firstCueInMs;
    bool arSuspended = false;
    std::vector<ProgramTarget> targets;
    bool fixedOverridesStops = true;
    std::int64_t currentStartDelayMs = 0; // primeiro audio ainda aguardando o FIXO
};

struct Entry {
    std::string itemId;
    std::string blockId;
    std::int64_t millisecondsFromNow = 0;
    std::int64_t predictedUnixMs = 0;
    Kind kind = Kind::Other;
    Confidence confidence = Confidence::Exact;
    std::string warning;
};

struct Alignment {
    std::string program;
    std::string itemId;
    std::int64_t targetUnixMs = 0;
    std::optional<std::int64_t> predictedUnixMs;
    std::optional<std::int64_t> deviationMs; // + atrasado, - adiantado
    Confidence confidence = Confidence::Unknown;
    std::string warning;
};

struct Result {
    int effectiveHorizonHours = 24;
    std::vector<Entry> entries;
    std::vector<std::string> skippedByFixed; // apenas previsao; jamais altera GRADE
    std::optional<Entry> nextStop;
    std::vector<Alignment> alignments;
    bool loadedToHorizon = false;
    std::string warning;
};

bool isStop(Kind type);
std::int64_t estimateDuration(const Event& item,const Config& cfg,bool& guessed);
Result calculate(const Input& input,const Config& cfg);

} // namespace catarina::long_forecast
