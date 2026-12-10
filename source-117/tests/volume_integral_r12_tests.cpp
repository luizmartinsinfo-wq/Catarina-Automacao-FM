#include "dry_overlap_levels.hpp"
#include "playlist_mix_lab.hpp"
#include <cmath>
#include <iostream>
using namespace catarina;
using namespace catarina::mix;
#define CHECK(x) do{if(!(x)){std::cerr<<"FALHA linha "<<__LINE__<<": "<<#x<<"\n";return 1;}}while(false)
int main(){
    // Sem divisao por numero de decks, ducking, fades ou prioridade da vinheta.
    for(const auto type:{ItemType::Music,ItemType::Vinheta,ItemType::Commercial,ItemType::Other}){
        CHECK(dryOverlapWeight(type,false)==1.0);
        CHECK(dryOverlapWeight(type,true)==1.0);
    }
    for(const double master:{0.0,0.33,0.75,1.0}){
        const double a=deckOutputVolume(master),b=deckOutputVolume(master);
        const double c=deckOutputVolume(master);
        CHECK(std::abs(a-master)<1e-12);
        CHECK(std::abs(b-master)<1e-12);
        CHECK(std::abs(c-master)<1e-12);
        // A soma pode superar 1, mas nao se reduz nenhum deck.
        CHECK(std::abs(a+b-2*master)<1e-12);
    }
    const Profile dry{Style::DryOverlap,5000,0,0,0};
    std::string err;
    const std::vector<LabItem> cues{{"musica",ItemType::Music,180000,dry},
        {"vinheta",ItemType::Vinheta,12000,dry},
        {"locucao",ItemType::Other,10000,dry}};
    // Outro tipo nao entra no planner, validar volumes individualmente acima.
    const std::vector<LabItem> sequence{{"musica",ItemType::Music,180000,dry},
        {"vinheta",ItemType::Vinheta,12000,dry},
        {"musica2",ItemType::Music,180000,dry}};
    const auto plan=planPlaylistMix(sequence,false,err);
    CHECK(plan.has_value());
    CHECK(plan->cues.size()==3);
    for(const auto& cue:plan->cues)
        CHECK(cue.fadeInMs==0&&cue.fadeOutMs==0);
    CHECK(plan->cues[1].startMs < plan->cues[0].durationMs);
    CHECK(plan->cues[2].startMs < plan->cues[1].startMs+plan->cues[1].durationMs);
    CHECK(deckOutputVolume(1.0,0.3)==0.3); // quando fade EXPLICITAMENTE escolhido
    std::cout<<"R12: sem atenuacao em 2/3 decks; fades somente explicitos OK\n";
    return 0;
}
