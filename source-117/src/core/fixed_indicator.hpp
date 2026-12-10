#pragma once

#include "timeline.hpp"
#include <cstdint>
#include <optional>
#include <set>
#include <string>

namespace catarina {

// Consulta EXCLUSIVAMENTE visual. Nao altera posicao, sorteios, audio ou relogio.
// Diferente da rotina de disparo, pode exibir um horario ja vencido no futuro
// da fila, para alertar o operador (sem executa-lo retroativamente).
struct FixedIndicatorTarget {
    std::string blockId;
    std::string date;
    int minuteOfDay = 0;
    BlockType type = BlockType::Musical;
    std::int64_t millisecondsUntil = 0;
    bool isCurrentWaitingBlock = false;
    bool flexible = false;
};

std::optional<FixedIndicatorTarget> nextFixedForIndicator(
    const Timeline& timeline, const std::string& localDate,
    std::int64_t millisOfDay, const std::string& alreadyTriggeredSlot,
    bool waitingForCurrentFixed,
    const std::set<std::string>& recordedSlots = {});

// Janela somente visual: 0 desativa; ignora vencidos fora da janela de
// disparo, exceto o flexivel efetivamente aguardando o fim do audio.
std::optional<FixedIndicatorTarget> nextFixedForWarning(
    const Timeline& timeline, const std::string& localDate,
    std::int64_t millisOfDay, const std::string& alreadyTriggeredSlot,
    bool waitingForCurrentFixed, const std::set<std::string>& recordedSlots,
    int warningMinutes, const std::string& pendingFlexibleBlock = {});

} // namespace catarina
