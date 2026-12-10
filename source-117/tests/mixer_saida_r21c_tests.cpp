#include "marker_timing.hpp"
#include "playlist_mix_lab.hpp"
#include <iostream>
#include <vector>
using namespace catarina;
using namespace catarina::mix;
#define CHECK(X) do{if(!(X)){std::cerr<<"FALHA R21C "<<__LINE__<<": "<<#X<<"\n";return 1;}}while(false)
int main(){
  std::string err;
  Globals g;
  CHECK(g.music.style==Style::DryOverlap && g.music.overlapMs==5000);
  CHECK(g.vinheta.style==Style::DryOverlap && g.vinheta.overlapMs==2000);
  CHECK(g.commercial.style==Style::DryOverlap && g.commercial.overlapMs==2000);
  auto m=playbackWindow(std::nullopt,180000,err);
  auto v=playbackWindow(std::nullopt,8000,err);
  auto c=playbackWindow(std::nullopt,30000,err);
  CHECK(m && v && c);
  // Saida da MUSICA define 5 s. Saida da VINHETA define 2 s.
  auto toV=operationalOutgoingProfile(ItemType::Music,ItemType::Vinheta,*m,*v,g.music);
  auto toM=operationalOutgoingProfile(ItemType::Vinheta,ItemType::Music,*v,*m,g.vinheta);
  CHECK(toV.overlapMs==5000 && toM.overlapMs==2000);
  CHECK(operationalOutgoingProfile(ItemType::Other,ItemType::Music,*c,*m,g.other).overlapMs==2000);
  CHECK(operationalOutgoingProfile(ItemType::Tts,ItemType::Commercial,*c,*c,g.other).overlapMs==2000);
  CHECK(toV.fadeInMs==0 && toV.fadeOutMs==0 && toV.duckDb==0);
  std::vector<LabItem> seq{{"M1",ItemType::Music,180000,g.music},
      {"V",ItemType::Vinheta,8000,toV},{"M2",ItemType::Music,180000,toM}};
  auto plan=planPlaylistMix(seq,false,err);
  CHECK(plan && plan->cues.size()==3);
  CHECK(plan->cues[1].startMs==175000); // EXATAMENTE 5 s, nao 4
  CHECK(plan->cues[2].startMs==181000); // vinheta iniciou 175k, dura 8k, overlap 2k
  CHECK(plan->cues[0].fadeOutMs==0 && plan->cues[1].fadeInMs==0);
  // Um único item antes da PAUSA deve ser reproduzido no motor de marcadores.
  const auto alone=planPlaylistMix({{"SOLO",ItemType::Music,40000,g.music}},false,err);
  CHECK(alone && alone->cues.size()==1 && alone->cues[0].durationMs==40000);
  CHECK(alone->peakActive==1);
  // Sequencia GRADE -> MAPA -> MAPA -> GRADE sem excecao comercial.
  const auto toCom=operationalOutgoingProfile(ItemType::Music,ItemType::Commercial,*m,*c,g.music);
  const auto comCom=operationalOutgoingProfile(ItemType::Commercial,ItemType::Commercial,*c,*c,g.commercial);
  const auto comMusic=operationalOutgoingProfile(ItemType::Commercial,ItemType::Music,*c,*m,g.commercial);
  CHECK(toCom.overlapMs==5000 && comCom.overlapMs==2000 && comMusic.overlapMs==2000);
  // Final util cortado e MIX SAIDA individual prioritario.
  AudioMarkers marked{"m",1200,150000,145000};
  auto shortened=playbackWindow(marked,180000,err);
  CHECK(shortened && shortened->durationMs==148800);
  CHECK(operationalOutgoingProfile(ItemType::Music,ItemType::Vinheta,*shortened,*v,g.music).overlapMs==5000);
  marked.mixPointMs=150000;
  auto noOverlap=playbackWindow(marked,180000,err);
  CHECK(noOverlap && operationalOutgoingProfile(ItemType::Music,ItemType::Vinheta,*noOverlap,*v,g.music).overlapMs==0);
  // Sem MIX SAIDA, a ENTRADA individual do proximo e respeitada, ate com 0.
  AudioMarkers vin{"v",0,8000,std::nullopt};vin.mixInDurationMs=3500;
  auto incoming=playbackWindow(vin,8000,err);
  CHECK(incoming && operationalOutgoingProfile(ItemType::Music,ItemType::Vinheta,*m,*incoming,g.music).overlapMs==3500);
  vin.mixInDurationMs=0;incoming=playbackWindow(vin,8000,err);
  CHECK(incoming && operationalOutgoingProfile(ItemType::Music,ItemType::Vinheta,*m,*incoming,g.music).overlapMs==0);
  // Override individual do audio que termina ganha do padrao da categoria.
  Profile custom{Style::Crossfade,7000,12,1000,2000};
  const auto dry=operationalOutgoingProfile(ItemType::Music,ItemType::Vinheta,*m,*v,custom);
  CHECK(dry.overlapMs==7000 && dry.style==Style::DryOverlap);
  CHECK(dry.fadeInMs==0 && dry.fadeOutMs==0 && dry.duckDb==0);
  CHECK(operationalOutgoingProfile(ItemType::Music,ItemType::Pause,*m,*v,custom).overlapMs==0);
  std::cout<<"R21C: mix universal, saida 5s/2s, GRADE/MAPA, marcas e sem fades OK\n";
}
