#include "marker_timing.hpp"
#include <cstdlib>
#include <iostream>
#include <string>
using namespace catarina;
using namespace catarina::mix;
#define REQUIRE(ok) do {if(!(ok)){std::cerr<<"ERRO: "<<#ok<<" @ "<<__LINE__<<"\n";return EXIT_FAILURE;} ++checks;}while(false)
int main(){
 int checks=0;std::string why;
 AudioMarkers song{"track-01",0,180000,175000};
 song.mixInDurationMs=2000;song.introEndMs=30000;
 auto window=playbackWindow(song,185000,why);
 REQUIRE(window&&why.empty());
 REQUIRE(window->beginMs==0&&window->endMs==180000);
 REQUIRE(window->durationMs==180000); // intro inteira preservada
 REQUIRE(window->mixAtMs==175000);
 REQUIRE(window->mixInDurationMs==2000);
 REQUIRE(window->introEndRelativeMs==30000);
 REQUIRE(introRemainingMs(*window,0)==30000);
 REQUIRE(introRemainingMs(*window,12000)==18000);
 REQUIRE(introRemainingMs(*window,29000)==1000);
 REQUIRE(introRemainingMs(*window,30000)==0);
 REQUIRE(introRemainingMs(*window,32000)==0);
 auto from=playbackWindow(song,185000,why);
 auto to=playbackWindow(song,185000,why);
 REQUIRE(from&&to);
 auto trans=traditionalIncomingProfile(ItemType::Music,ItemType::Music,*from,*to,
          Profile{Style::Crossfade,1000,0,1500,1500});
 REQUIRE(trans.style==Style::Crossfade&&trans.overlapMs==5000);
 REQUIRE(trans.fadeInMs==2000); // entrada ajustavel, independente da saida
 auto dry=traditionalIncomingProfile(ItemType::Music,ItemType::Vinheta,*from,*to,
          Profile{Style::Crossfade,2000,0,1500,1500});
 REQUIRE(dry.style==Style::Sequential&&dry.overlapMs==0);
 song.mixInDurationMs=180001;
 REQUIRE(!playbackWindow(song,185000,why));
 song.mixInDurationMs=2000;song.introEndMs=181000;
 REQUIRE(!playbackWindow(song,185000,why));
 song.introEndMs=0;
 REQUIRE(!playbackWindow(song,185000,why));
 song.introEndMs=30000;song.usefulStartMs=8000;
 auto relative=playbackWindow(song,185000,why);
 REQUIRE(relative&&relative->introEndRelativeMs==22000);
 REQUIRE(introRemainingMs(*relative,5000)==17000);
 AudioMarkers legacy{"legacy",1200,std::nullopt,std::nullopt};
 auto old=playbackWindow(legacy,60000,why);
 REQUIRE(old&&old->durationMs==58800&&!old->introEndRelativeMs&&!old->mixInDurationMs);
 REQUIRE(!introRemainingMs(*old,0));
 std::cout<<"V0.16.3: "<<checks<<" validacoes (intro, mix in/out, legado, vinheta) OK\n";
 return EXIT_SUCCESS;
}
