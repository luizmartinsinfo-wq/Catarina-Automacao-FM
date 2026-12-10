#include "marker_timing.hpp"
#include "playlist_mix_lab.hpp"
#include <iostream>
#include <cstdlib>
using namespace catarina;
using namespace catarina::mix;
#define CHECK(x) do{if(!(x)){std::cerr << "Falha: " << #x << " linha " << __LINE__ << '\n';return EXIT_FAILURE;}}while(false)
int main(){
    std::string err;
    const auto songA=playbackWindow(std::nullopt,180000,err);
    const auto songB=playbackWindow(std::nullopt,200000,err);
    CHECK(songA&&songB);
    const Profile cross{Style::Crossfade,2000,0,2000,2000};
    auto across=operationalIncomingProfile(ItemType::Music,ItemType::Music,
        "GRADE_10H","GRADE_11H",*songA,*songB,cross);
    CHECK(across.style==Style::Crossfade&&across.overlapMs==2000);
    auto same=operationalIncomingProfile(ItemType::Music,ItemType::Music,
        "GRADE_10H","GRADE_10H",*songA,*songB,cross);
    CHECK(same.style==Style::Crossfade&&same.overlapMs==2000);
    auto musicToVinheta=operationalIncomingProfile(ItemType::Music,ItemType::Vinheta,
        "GRADE_10H","GRADE_11H",*songA,*songB,cross);
    CHECK(musicToVinheta.style==Style::Sequential&&musicToVinheta.overlapMs==0);
    auto musicToMap=operationalIncomingProfile(ItemType::Music,ItemType::Commercial,
        "GRADE_10H","MAPA_10H",*songA,*songB,cross);
    CHECK(musicToMap.style==Style::Sequential&&musicToMap.overlapMs==0);
    auto mapToMusic=operationalIncomingProfile(ItemType::Commercial,ItemType::Music,
        "MAPA_10H","GRADE_11H",*songA,*songB,cross);
    CHECK(mapToMusic.style==Style::Sequential&&mapToMusic.overlapMs==0);
    auto without=operationalIncomingProfile(ItemType::Music,ItemType::Music,
        "GRADE_A","GRADE_B",*songA,*songB,Profile{Style::Sequential,0,0,0,0});
    CHECK(without.style==Style::Sequential&&without.overlapMs==0);
    AudioMarkers m{"A",0,180000,177000};
    const auto marked=playbackWindow(m,180000,err);
    CHECK(marked);
    auto markedCross=operationalIncomingProfile(ItemType::Music,ItemType::Music,
        "A","B",*marked,*songB,cross);
    CHECK(markedCross.style==Style::Crossfade&&markedCross.overlapMs==3000);
    std::vector<LabItem> items{{"A",ItemType::Music,180000,cross},
                               {"B",ItemType::Music,200000,across}};
    auto plan=planPlaylistMix(items,false,err);
    CHECK(plan&&plan->cues.size()==2);
    CHECK(plan->cues[1].startMs==178000); // entrada 2s antes do fim
    CHECK(plan->cues[0].fadeOutMs==2000&&plan->cues[1].fadeInMs==2000);
    std::cout<<"Crossfade entre blocos, sequencial MAPA e marcadores: OK\n";
    return EXIT_SUCCESS;
}
