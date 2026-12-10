#include "marker_timing.hpp"
#include "playlist_mix_lab.hpp"
#include <iostream>
using namespace catarina;
using namespace catarina::mix;
#define CHECK(x) do {if(!(x)){std::cerr << "FALHA linha " << __LINE__ << ": " << #x << "\n";return 1;}}while(false)
int main(){
    std::string error;
    const auto music=playbackWindow(std::nullopt,180000,error);
    const auto shortVinheta=playbackWindow(std::nullopt,8000,error);
    CHECK(music && shortVinheta);
    const Profile five{Style::DryOverlap,5000,0,0,0};
    const auto intoV=operationalIncomingProfile(ItemType::Music,ItemType::Vinheta,"g","g",
        *music,*shortVinheta,five);
    const auto intoM=operationalIncomingProfile(ItemType::Vinheta,ItemType::Music,"g","g",
        *shortVinheta,*music,five);
    CHECK(intoV.overlapMs==5000 && intoM.overlapMs==5000);
    const std::vector<LabItem> seq{{"A",ItemType::Music,180000,five},
        {"V",ItemType::Vinheta,8000,intoV},{"B",ItemType::Music,180000,intoM}};
    const auto plan=planPlaylistMix(seq,false,error);
    CHECK(plan && plan->cues.size()==3);
    // R21C: 5 s solicitados sao respeitados com vinheta de 8 s.
    CHECK(plan->cues[1].startMs==175000);
    CHECK(plan->cues[2].startMs==178000);
    CHECK(plan->peakActive<=3);
    AudioMarkers explicitLast{"A",0,180000,180000};
    const auto atEnd=playbackWindow(explicitLast,180000,error);
    CHECK(atEnd);
    const auto toV=operationalIncomingProfile(ItemType::Music,ItemType::Vinheta,"g","g",
        *atEnd,*shortVinheta,five);
    CHECK(toV.overlapMs==0); // escolha explicita 0; nao reativar os 5 s.
    AudioMarkers explicitInput{"V",0,8000,std::nullopt};
    explicitInput.mixInDurationMs=2000;
    const auto withInput=playbackWindow(explicitInput,8000,error);
    CHECK(withInput);
    const auto chosen=operationalIncomingProfile(ItemType::Music,ItemType::Vinheta,"g","g",
        *music,*withInput,five);
    CHECK(chosen.overlapMs==2000);
    const auto sequential=operationalIncomingProfile(ItemType::Music,ItemType::Vinheta,"g","g",
        *music,*shortVinheta,Profile{Style::Sequential,0,0,0,0});
    CHECK(sequential.style==Style::Sequential && sequential.overlapMs==0);
    std::cout<<"R11: prioridades dos marcadores, 5s herdado, limites e encaixe OK\n";
    return 0;
}
