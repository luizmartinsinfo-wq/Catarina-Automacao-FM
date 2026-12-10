#pragma once

#include "timeline.hpp"
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace catarina::forecast {

// Comando de voz montado no instante do AR. Nunca e PAUSA ou TRILHA.
// Sem metadados, o ETA segue com DURACAO PROVISORIA, jamais com zero.
inline constexpr std::int64_t kHoraCertaFallbackMs = 12000;
bool isHoraCertaCommand(const Item& item);
// Item ausente/ambiguo no TXT e nao-executavel: soma ZERO e nao barra o ETA.
inline bool isMissingAudioPlaceholder(const Item& item){
    return item.path.empty() && item.title.rfind("AUDIO AUSENTE - ",0)==0;
}
bool isPendingItem(const Item& item);

// SOMENTE visualizacao. Nao aciona, edita ou reordena a Timeline e nao altera
// o plano em execucao dos decks. Todos os tempos sao relativos ao relogio real.
// Duracoes e antecipacoes em milissegundos (nao em segundos arredondados).
struct Entry {
    std::string itemId;
    std::optional<std::int64_t> millisecondsFromNow;
    // Motivo quando a hora depende do operador ou de metadados incompletos.
    std::string unavailableReason;
    bool approximate=false; // ha HORA CERTA ainda nao aferida antes deste horario
};

// A primeira parada operacional na ordem de execucao, seja PAUSA silenciosa
// ou TRILHA em loop. A entrada da propria parada ainda pode ser prevista;
// tudo depois dela depende da decisao manual do operador.
struct OperatorStop {
    std::string itemId;
    ItemType type=ItemType::Pause;
    std::optional<std::int64_t> millisecondsFromNow;
    std::string unavailableReason;
};
std::optional<OperatorStop> nextOperatorStop(const Timeline& timeline,
    const std::vector<Entry>& forecast);

std::vector<Entry> project(const Timeline& timeline,
    std::optional<std::int64_t> remainingCurrentMs,
    const std::unordered_map<std::string,std::int64_t>& effectiveDurationsMs,
    const std::unordered_map<std::string,std::int64_t>& outgoingMixLeadMs={},
    std::optional<std::int64_t> firstNextCueMs=std::nullopt,
    bool suspended=false);

} // namespace catarina::forecast
