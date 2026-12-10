#pragma once
#include "timeline.hpp"

namespace catarina::rds {
// Uma faixa deve aparecer no RDS apenas quando for MUSICA realmente no AR.
// Nao confundir a selecao atual da playlist com audio tocando: pausa,
// comerciais, vinhetas, hora certa, trilhas e pre-carga usam a frase de intervalo.
inline bool publishMusic(const Item* current,bool playerPlaying,bool manualPause,
                         bool waitingFixed,bool programmedPause,bool speakingClock){
    return current && current->type==ItemType::Music && playerPlaying &&
           !manualPause && !waitingFixed && !programmedPause && !speakingClock;
}
}
