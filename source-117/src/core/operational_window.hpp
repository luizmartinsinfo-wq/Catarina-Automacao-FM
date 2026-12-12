#pragma once
#include "timeline.hpp"
#include <cstddef>
#include <string>
#include <vector>

namespace catarina::mix {
// Descriptor budget, not decoder count. The worker opens one future deck.
inline constexpr std::size_t operationalReserveLimit=32;
// Leitura da playlist REAL (sem alterar cursor ou inventar vinhetas).
// O bloco FIXO e comandos especiais sao barreiras de pre-carregamento.
struct OperationalWindow {
    std::vector<Item> items;
    std::vector<std::string> blockIds;
    std::string stopReason;
};
OperationalWindow operationalWindow(const Timeline& timeline,
                                    const std::string& anchorId,
                                    std::size_t maximum,
                                    bool includeAnchor);
// Ordinary audio immediately following the active stream. Never cross a FIXO,
// another stream, dynamic command, loop, missing path or civil-day boundary.
OperationalWindow afterStreamWindow(const Timeline& timeline,std::size_t maximum=8);
// Ordinary audio from the start of a specific future FIXO. No dynamic commands.
OperationalWindow fixedAudioWindow(const Timeline& timeline,const std::string& blockId,std::size_t maximum=8);
// The exact ordinary audio immediately preceding a future rigid block.
// Empty when the predecessor cannot be used for an autonomous wait.
std::string rigidWaitPredecessor(const Timeline& timeline,const std::string& blockId);
// Current local files can be adopted only without an active intro; dynamic TTS
// still requires its separate recovery proof. Future descriptors are already
// owned by the worker, not new PLAYs.
inline bool recoverablePreparedFile(ItemType type,bool current,int introMs){
    if(current)return introMs<0&&(type==ItemType::Music||type==ItemType::Vinheta||type==ItemType::Commercial||
                               type==ItemType::Other||type==ItemType::Track);
    return type==ItemType::Music||type==ItemType::Vinheta||type==ItemType::Commercial||
           type==ItemType::Other||type==ItemType::Track||type==ItemType::Tts;
}
// Prove an observed cue prefix without crossing operational barriers.
bool verifiedRecoveryAdvance(const Timeline& timeline,const std::vector<std::string>& observed);
// Exact next native clock command, after a verified playable prefix.
std::optional<Timeline> clockBoundaryAfter(const Timeline& timeline,const std::string& tailId);
OperationalWindow afterClockWindow(const Timeline& timeline,std::size_t maximum=8);
// Prove a natural stream-to-file return from the checkpoint stream.
bool verifiedStreamRecoveryAdvance(const Timeline& timeline,const std::vector<std::string>& observed);
bool verifiedClockRecoveryAdvance(const Timeline& timeline,const std::vector<std::string>& observed);
// True only if the entire prepared prefix after NO AR is still exact.
// A zero-length future must be refreshed to discover a new insertion.
bool preparedFutureMatches(const Timeline& timeline, const std::vector<Item>& prepared,
                           const std::vector<std::string>& blockIds);
} // namespace catarina::mix
