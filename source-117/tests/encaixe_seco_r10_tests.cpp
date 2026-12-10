#include "marker_timing.hpp"
#include "dry_overlap_levels.hpp"
#include "playlist_mix_lab.hpp"
#include <cstdlib>
#include <iostream>
using namespace catarina;
using namespace catarina::mix;
#define CHECK(x) do{if(!(x)){std::cerr<<"ERRO "<<__LINE__<<": "<<#x<<"\n";return EXIT_FAILURE;}}while(false)
int main(){
    std::string err;
    const auto musicA=playbackWindow(std::nullopt,180000,err);
    const auto vinheta=playbackWindow(std::nullopt,8000,err);
    const auto musicB=playbackWindow(std::nullopt,190000,err);
    CHECK(musicA&&vinheta&&musicB);
    const Profile dry{Style::DryOverlap,2000,0,800,1000};
    auto aToV=operationalIncomingProfile(ItemType::Music,ItemType::Vinheta,"GRADE_23H","GRADE_00H",
        *musicA,*vinheta,dry);
    CHECK(aToV.style==Style::DryOverlap && aToV.overlapMs==2000 && aToV.fadeInMs==0 && aToV.fadeOutMs==0);
    auto vToB=operationalIncomingProfile(ItemType::Vinheta,ItemType::Music,"GRADE_00H","GRADE_01H",
        *vinheta,*musicB,dry);
    CHECK(vToB.style==Style::DryOverlap && vToB.overlapMs==2000 && vToB.fadeInMs==0);
    const std::vector<LabItem> items{{"A",ItemType::Music,180000,dry},
         {"V",ItemType::Vinheta,8000,aToV},{"B",ItemType::Music,190000,vToB}};
    const auto plan=planPlaylistMix(items,false,err);
    CHECK(plan && plan->cues.size()==3 && plan->peakActive==2);
    CHECK(plan->cues[1].startMs==178000);  // vinheta ANTES do fim da musica
    CHECK(plan->cues[2].startMs==184000);  // proxima musica ANTES do fim da vinheta (186000)
    CHECK(plan->cues[0].fadeOutMs==0 && plan->cues[1].fadeInMs==0 &&
          plan->cues[1].fadeOutMs==0 && plan->cues[2].fadeInMs==0);
    // Marcador de saida no ultimo 1,2 s prevalece sobre perfil 2 s.
    AudioMarkers markA{"A",0,180000,178800};
    auto markedA=playbackWindow(markA,180000,err);CHECK(markedA);
    auto marked=operationalIncomingProfile(ItemType::Music,ItemType::Vinheta,"A","V",*markedA,*vinheta,dry);
    CHECK(marked.overlapMs==1200);
    // Marcacao de entrada 2,8 s na musica: sua intro permanece inteira.
    AudioMarkers markB{"B",0,190000,std::nullopt};markB.mixInDurationMs=2800;
    markB.introEndMs=30000;
    auto markedB=playbackWindow(markB,190000,err);CHECK(markedB);
    auto toMarked=operationalIncomingProfile(ItemType::Vinheta,ItemType::Music,"V","B",*vinheta,*markedB,dry);
    CHECK(toMarked.overlapMs==2800 && markedB->introEndRelativeMs==30000);
    // Se a vinheta tem MIX SAIDA, vence o MIX ENTRADA da musica.
    AudioMarkers markV{"V",0,8000,7000};
    auto markedV=playbackWindow(markV,8000,err);CHECK(markedV);
    CHECK(operationalIncomingProfile(ItemType::Vinheta,ItemType::Music,"V","B",*markedV,*markedB,dry).overlapMs==1000);
    // R15: comerciais com perfil seco e marcacoes configuradas respeitam MIX,
    // inclusive na transicao de blocos; sem reduzir volume ou encurtar audio.
    CHECK(operationalIncomingProfile(ItemType::Music,ItemType::Commercial,"GRADE","MAPA",*musicA,*musicB,dry).style==Style::DryOverlap);
    CHECK(operationalIncomingProfile(ItemType::Commercial,ItemType::Music,"MAPA","GRADE",*musicA,*musicB,dry).overlapMs==2000);
    // Sequencial continua possivel quando o operador desliga o encaixe.
    const Profile sequential{Style::Sequential,0,0,0,0};
    CHECK(operationalIncomingProfile(ItemType::Music,ItemType::Vinheta,"A","B",*musicA,*vinheta,sequential).overlapMs==0);
    // Na R21C, vinheta curta continua integral; a sobreposicao pode ter 3 decks.
    const std::vector<LabItem> shortV{{"A",ItemType::Music,180000,dry},
        {"V",ItemType::Vinheta,1000,aToV}, {"B",ItemType::Music,180000,vToB}};
    const auto shortPlan=planPlaylistMix(shortV,false,err);
    CHECK(shortPlan && shortPlan->cues[1].startMs==179001 &&
          shortPlan->cues[2].startMs==179002 && shortPlan->peakActive==3);
    CHECK(dryOverlapWeight(ItemType::Music,true)==1.0);
    CHECK(dryOverlapWeight(ItemType::Vinheta,true)==1.0);
    CHECK(dryOverlapWeight(ItemType::Music,false)==1.0);
    std::cout<<"R10: encaixe sem fade, vinheta tradicional e marcadores OK\n";
    return EXIT_SUCCESS;
}
