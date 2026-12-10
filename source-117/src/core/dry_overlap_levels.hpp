#pragma once
#include "timeline.hpp"
#include <algorithm>
namespace catarina::mix {
// R12: ENCAIXE SECO NAO altera o volume de NENHUM tipo de audio.
// Vinhetas, musicas, locucoes e comerciais mantem o volume definido no AR.
// O Qt/Windows pode clipar se varias fontes fortes forem somadas; nao se aplica
// normalizacao/ducking/fade escondido. Fade so com perfil Crossfade explicito.
inline double dryOverlapWeight(ItemType /*type*/,bool /*vinhetaActive*/) noexcept {
    return 1.0;
}
inline double deckOutputVolume(double masterVolume,double explicitlySelectedFadeGain=1.0) noexcept {
    return std::clamp(masterVolume,0.0,1.0)*std::clamp(explicitlySelectedFadeGain,0.0,1.0);
}
}
