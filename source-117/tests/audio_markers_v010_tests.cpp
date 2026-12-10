#include "audio_markers.hpp"
#include <cstdlib>
#include <iostream>
using namespace catarina;
// Verificacoes obrigatorias tambem em Release (-DNDEBUG).
// Nunca colocar operacoes de teste dentro de assert(): o compilador as elimina.
#define CHECK(expr) do { \
  if (!(expr)) { \
    std::cerr << "FALHOU: " << #expr << " (" << __FILE__ << ":" << __LINE__ << ")\n"; \
    return EXIT_FAILURE; \
  } \
  ++verifications; \
} while (false)
int main() {
 int verifications=0;
 std::string err;
 AudioMarkers m{"RID-AUDIO-UNICO",0,{},{}};
 auto v=validateMarkers(m,240000,err);
 CHECK(v && !v->endMs && v->effectiveDurationMs==240000 && err.empty());
 m.usefulStartMs=1500;
 v=validateMarkers(m,240000,err);
 CHECK(v && !v->endMs && v->effectiveDurationMs==238500); // final intacto
 m.usefulEndMs=239000;
 m.mixPointMs=235000;
 v=validateMarkers(m,240000,err);
 CHECK(v && v->effectiveDurationMs==237500);
 m.usefulEndMs=241000;
 CHECK(!validateMarkers(m,240000,err)); // nao cortar em marca fora do arquivo
 m.usefulEndMs=200000;m.mixPointMs=205000;
 CHECK(!validateMarkers(m,240000,err));
 m.usefulEndMs=200000;m.mixPointMs=199000;
 v=validateMarkers(m,240000,err); CHECK(v);
 auto music=previewTransition(ItemType::Music,ItemType::Music,*v,*v,2000);
 CHECK(music.eligibleForCrossfade && music.overlapMs==2000 && !music.dryIncoming);
 auto dry=previewTransition(ItemType::Music,ItemType::Vinheta,*v,*v,2000);
 CHECK(!dry.eligibleForCrossfade && dry.overlapMs==0 && dry.dryIncoming);
 dry=previewTransition(ItemType::Music,ItemType::Commercial,*v,*v,2000);
 CHECK(!dry.eligibleForCrossfade && dry.dryIncoming);
 MarkerWindow shortClip{0,{},1500};
 music=previewTransition(ItemType::Music,ItemType::Music,shortClip,shortClip,2000);
 CHECK(music.overlapMs==750);
 CHECK(!previewTransition(ItemType::Music,ItemType::Music,MarkerWindow{},*v,2000).eligibleForCrossfade);
 std::cout<<"OK: marcadores conservadores e regras de transicao: "<<verifications<<" verificacoes reais (sem cortes no player)\n";
}
