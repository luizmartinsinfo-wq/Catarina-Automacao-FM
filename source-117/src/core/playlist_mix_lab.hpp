#pragma once

#include "mix_policy.hpp"
#include "timeline.hpp"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace catarina::mix {
// Exclusivamente planejamento de pre-escuta, sem alterar a timeline operacional.
struct LabItem {
    std::string itemId;
    ItemType type=ItemType::Other;
    std::int64_t durationMs=0;
    Profile profile{};
};
struct LabCue {
    std::string itemId;
    std::int64_t startMs=0;
    std::int64_t durationMs=0;
    std::int64_t fadeInMs=0;
    std::int64_t fadeOutMs=0;
    bool bridgeFullVolume=false;
};
struct LabPlan {
    std::vector<LabCue> cues;
    std::int64_t endMs=0;
    int peakActive=0;
};
// Ponte ocupa 3 decks em 100%, sem duck/fade no trecho triplo.
// Se a configuracao exigiria 4 decks simultaneos, recusar em vez de cortar.
std::optional<LabPlan> planPlaylistMix(const std::vector<LabItem>& items,
                                      bool bridgePreview,
                                      std::string& error);
// Snapshot do bloco em ordem ATUAL (IDs, sem indices de tabela).
std::vector<Item> labItemsFromSelected(const Timeline& timeline,
                                       const std::string& selectedItemId,
                                       std::size_t maximum,
                                       std::string& error);
} // namespace catarina::mix
