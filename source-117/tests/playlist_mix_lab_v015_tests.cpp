#include "playlist_mix_lab.hpp"
#include <cstdlib>
#include <iostream>
using namespace catarina;
using namespace catarina::mix;
#define REQUIRE(x) do {if(!(x)){std::cerr<<"FALHOU: "<<#x<<" linha "<<__LINE__<<"\n";std::exit(1);}}while(0)
int main(){
  const Profile music{Style::Crossfade,2000,0,2000,2000};
  const Profile vinheta{Style::Sequential,0,0,0,0};
  std::string err;
  std::vector<LabItem> simple={{"a",ItemType::Music,10000,music},{"b",ItemType::Music,12000,music},{"c",ItemType::Music,15000,music}};
  auto p=planPlaylistMix(simple,true,err);REQUIRE(p);REQUIRE(p->cues.size()==3);
  REQUIRE(p->cues[0].startMs==0);REQUIRE(p->cues[1].startMs==8000);
  REQUIRE(p->cues[2].startMs==18000);REQUIRE(p->endMs==33000);REQUIRE(p->peakActive==2);
  std::vector<LabItem> bridge={{"a",ItemType::Music,10000,music},{"v",ItemType::Vinheta,6000,vinheta},{"b",ItemType::Music,10000,music}};
  p=planPlaylistMix(bridge,true,err);REQUIRE(p);REQUIRE(p->cues[1].startMs==7000);
  REQUIRE(p->cues[2].startMs==8000);REQUIRE(p->peakActive==3);
  REQUIRE(p->cues[0].fadeOutMs==0 && p->cues[1].fadeInMs==0 && p->cues[2].fadeInMs==0);
  p=planPlaylistMix(bridge,false,err);REQUIRE(p);REQUIRE(p->cues[1].startMs==10000);
  REQUIRE(p->cues[2].startMs==14000);
  auto chained=bridge;chained.push_back({"v2",ItemType::Vinheta,6000,vinheta});chained.push_back({"c",ItemType::Music,10000,music});
  p=planPlaylistMix(chained,true,err);REQUIRE(p);REQUIRE(p->cues.size()==5);
  // Em musica curta com duas pontes, o escalonador deve rejeitar quatro decks simultaneos.
  auto dense=chained;dense[2].durationMs=1000;dense[2].profile.overlapMs=2000;
  p=planPlaylistMix(dense,true,err);REQUIRE(!p || p->peakActive<=3);
  auto invalid=simple;invalid[1].itemId="a";REQUIRE(!planPlaylistMix(invalid,true,err));
  Timeline timeline;Block block;block.id="bloco";block.date="2026-11-18";block.items={
    Item{"id1","M","Musica 1","a.mp3",ItemType::Music,10},
    Item{"id2","V","Vinheta","v.mp3",ItemType::Vinheta,2},
    Item{"id3","M","Musica 2","b.mp3",ItemType::Music,10},
    Item{"id4","P","Pausa","",ItemType::Pause,0},
    Item{"id5","M","Musica 3","c.mp3",ItemType::Music,10}};
  REQUIRE(timeline.addBlock(block));
  auto collected=labItemsFromSelected(timeline,"id1",8,err);REQUIRE(collected.size()==3);
  REQUIRE(collected[0].id=="id1" && collected[2].id=="id3");
  REQUIRE(labItemsFromSelected(timeline,"id3",8,err).empty());
  REQUIRE(labItemsFromSelected(timeline,"id1",1,err).empty());
  REQUIRE(labItemsFromSelected(timeline,"id4",8,err).empty());
  std::cout<<"Playlist mixada V015: PASSOU\n";
}
