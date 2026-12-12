#pragma once
#include "timeline.hpp"
#include <cstdint>
#include <optional>
#include <set>
#include <string>
namespace catarina {
struct FixedTarget {
    std::string blockId;
    std::string slotKey; // yyyy-MM-dd|HH:MM - blocos simultaneos disparam uma unica transicao
    std::int64_t millisecondsUntil = 0;
    bool flexible = false;
};
// Somente consulta - nao altera o estado da timeline nem busca relogio interno.
std::optional<FixedTarget> nextFixedTarget(const Timeline& timeline,
    const std::string& localDate, std::int64_t millisOfDay,
    const std::string& alreadyTriggeredSlot = {},
    const std::set<std::string>& recordedSlots = {},
    bool rigidOnly = false);
// Only the immediately following civil date may drain an already audible batch.
// No stale reserve, new PLAY, or backwards clock adjustment is authorized here.
bool nextCivilDay(const std::string& sessionDate,const std::string& localDate);
// A espera so comeca dentro da janela de disparo, nunca retroativamente.
bool flexibleMustFire(std::int64_t elapsedMs, int waitSeconds, bool audioFinished);
// Usado para impedir inicio antecipado quando a fila alcanca um FIXO cedo.
std::optional<std::int64_t> millisecondsUntilBlock(const Block& block,
    const std::string& localDate, std::int64_t millisOfDay);
}
