#include "operational_window.hpp"
#include "playlist_mix_lab.hpp"
#include "marker_timing.hpp"
#include <cstdlib>
#include <iostream>
#include <stdexcept>
using namespace catarina;
using namespace catarina::mix;
static int count=0;
#define CHECK(x) do{++count;if(!(x)){std::cerr<<"FALHOU: "<<__LINE__<<": "<<#x<<"\n";return EXIT_FAILURE;}}while(false)
int main(){
    Timeline tl;
    const auto music=Item{"m","","musica","m.mp3",ItemType::Music,90};
    const auto track=Item{"t","","trilha","t.mp3",ItemType::Track,20};
    const auto pause=Item{"p","","PAUSA PROGRAMADA","",ItemType::Pause,0};
    const auto spot=Item{"c","","comercial","c.mp3",ItemType::Commercial,30};
    CHECK(tl.addBlock(Block{"G","2026-11-20",540,BlockType::Musical,"GRADE",{music,track,pause}}));
    CHECK(tl.addBlock(Block{"M","2026-11-20",550,BlockType::Commercial,"MAPA",{spot}}));
    CHECK(tl.startFromBeginning());
    const auto first=operationalWindow(tl,"m",8,true);
    CHECK(first.items.size()==2 && first.items[0].id=="m" && first.items[1].id=="t");
    CHECK(first.stopReason.find("LOOP")!=std::string::npos);
    CHECK(operationalWindow(tl,"t",8,false).items.empty());
    CHECK(operationalWindow(tl,"t",8,true).items.size()==1);
    CHECK(operationalWindow(tl,"t",8,true).items[0].id=="t");
    // Loop nao e um fade: a trilha entra em volume integral, sem precarga apos ela.
    std::string why;
    auto plan=planPlaylistMix({
        LabItem{"m",ItemType::Music,90000,{Style::DryOverlap,5000,0,0,0}},
        LabItem{"t",ItemType::Track,20000,{Style::DryOverlap,5000,0,0,0}}
    },false,why);
    CHECK(plan && plan->cues.size()==2);
    CHECK(plan->cues[1].startMs==85000);
    CHECK(plan->cues[0].fadeOutMs==0 && plan->cues[1].fadeInMs==0);
    CHECK(!planPlaylistMix({
        LabItem{"t",ItemType::Track,20000,{Style::DryOverlap,5000,0,0,0}},
        LabItem{"c",ItemType::Commercial,30000,{Style::DryOverlap,2000,0,0,0}}
    },false,why)); // jamais precarga de comercial apos trilha infinita
    AudioMarkers marker{"t",2000,17000,std::nullopt,std::nullopt,std::nullopt};
    auto useful=playbackWindow(marker,20000,why);
    CHECK(useful && useful->beginMs==2000 && useful->endMs==17000);
    CHECK(tl.next() && tl.current()->type==ItemType::Track);
    CHECK(tl.upcoming() && tl.upcoming()->type==ItemType::Pause);
    CHECK(tl.next() && tl.current()->type==ItemType::Pause); // somente NEXT manual
    CHECK(tl.next() && tl.current()->type==ItemType::Commercial);
    std::cout<<"R21D: "<<count<<" verificacoes de trilha, marcadores, parada e precoarga.\n";
    return EXIT_SUCCESS;
}
