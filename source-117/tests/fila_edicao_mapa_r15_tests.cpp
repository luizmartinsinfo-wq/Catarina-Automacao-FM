#include "timeline.hpp"
#include "operational_window.hpp"
#include "marker_timing.hpp"
#include "playlist_mix_lab.hpp"
#include <iostream>
#include <stdexcept>
using namespace catarina;
using namespace catarina::mix;
#define CHECK(x) do{if(!(x)){std::cerr<<"FALHA R15 "<<__LINE__<<": "<<#x<<"\n";return 1;}}while(0)
static Item audio(std::string id,ItemType type){return Item{id,id,id,id+".mp3",type,30};}
static Block block(std::string id,int minute,BlockType type,std::vector<Item> items,bool fixed=false){
    return Block{id,"2026-11-19",minute,type,id,std::move(items),fixed};
}
int main(){
    Timeline t;
    CHECK(t.addBlock(block("G1",480,BlockType::Musical,{audio("A",ItemType::Music),audio("B",ItemType::Music),audio("C",ItemType::Music)})));
    CHECK(t.addBlock(block("M1",490,BlockType::Commercial,{audio("SPOT1",ItemType::Commercial),audio("SPOT2",ItemType::Commercial)})));
    CHECK(t.addBlock(block("G2",500,BlockType::Musical,{audio("D",ItemType::Music)})));
    CHECK(t.startFromBeginning());
    CHECK(t.protectQueuedIds({"A","B","C","SPOT1"}));
    // Excluir o PROXIMO ja preparado nao pode impedir a edicao.
    CHECK(t.deleteItem("B"));
    CHECK(t.current()->id=="A" && t.upcoming()->id=="C");
    CHECK(t.insertItem("G1",audio("NOVO",ItemType::Vinheta),"C",InsertSide::Before));
    CHECK(t.upcoming()->id=="NOVO");
    CHECK(t.moveItem("C","G2","D",InsertSide::After));
    CHECK(t.upcoming()->id=="NOVO");
    CHECK(!t.deleteItem("A")); // O que realmente foi ao ar e historico seguem protegidos.
    CHECK(t.protectQueuedIds({"A","NOVO","SPOT1","SPOT2","D","C"}));
    CHECK(t.deleteItem("SPOT1"));
    CHECK(t.insertItem("M1",audio("SPOT3",ItemType::Commercial),"SPOT2",InsertSide::Before));
    CHECK(t.next()&&t.current()->id=="NOVO");
    CHECK(!t.moveItem("NOVO","M1","SPOT3",InsertSide::Before));
    CHECK(t.next()&&t.current()->id=="SPOT3");
    CHECK(t.next()&&t.current()->id=="SPOT2");
    CHECK(t.next()&&t.current()->id=="D");
    CHECK(t.next()&&t.current()->id=="C");
    CHECK(!t.next());

    // Playlist com AGORA e PRÓXIMO no fluxo: o áudio PRÓXIMO pode ser
    // deslocado depois da pré-carga; o primeiro áudio continua no AR.
    Timeline upcomingSwap;
    CHECK(upcomingSwap.addBlock(block("SWAP",510,BlockType::Musical,
          {audio("NOW",ItemType::Music),audio("NEXT",ItemType::Music),
           audio("AFTER",ItemType::Music),audio("LATER",ItemType::Music)})));
    CHECK(upcomingSwap.startFromBeginning());
    CHECK(upcomingSwap.protectQueuedIds({"NOW","NEXT","AFTER","LATER"}));
    CHECK(upcomingSwap.moveItem("NEXT","SWAP","AFTER",InsertSide::After));
    CHECK(upcomingSwap.current()->id=="NOW" && upcomingSwap.upcoming()->id=="AFTER");
    CHECK(!upcomingSwap.deleteItem("NOW"));
    CHECK(upcomingSwap.protectQueuedIds({"NOW","AFTER","NEXT","LATER"}));
    CHECK(upcomingSwap.next() && upcomingSwap.current()->id=="AFTER");

    std::string reason;
    const auto music=playbackWindow(std::nullopt,180000,reason);
    const auto commercial=playbackWindow(std::nullopt,30000,reason);
    CHECK(music && commercial);
    Profile sequential{Style::Sequential,0,0,0,0};
    Profile dry{Style::DryOverlap,5000,0,0,0};
    auto untouched=operationalIncomingProfile(ItemType::Music,ItemType::Commercial,"GRADE","MAPA",*music,*commercial,sequential);
    CHECK(untouched.style==Style::Sequential && untouched.overlapMs==0);
    // Mesmo com perfil SEQUENCIAL herdado, marcador MIX individual prevalece.
    AudioMarkers fromMarked{"M",0,180000,177000};
    const auto outgoing=playbackWindow(fromMarked,180000,reason);
    CHECK(outgoing);
    auto g2m=operationalIncomingProfile(ItemType::Music,ItemType::Commercial,"GRADE","MAPA",*outgoing,*commercial,sequential);
    CHECK(g2m.style==Style::DryOverlap&&g2m.overlapMs==3000);
    AudioMarkers spotMarked{"S",1000,29000,26000};
    const auto spot=playbackWindow(spotMarked,30000,reason);
    CHECK(spot && spot->durationMs==28000);
    auto m2m=operationalIncomingProfile(ItemType::Commercial,ItemType::Commercial,"MAPA1","MAPA2",*spot,*commercial,sequential);
    CHECK(m2m.style==Style::DryOverlap&&m2m.overlapMs==3000);
    auto m2g=operationalIncomingProfile(ItemType::Commercial,ItemType::Music,"MAPA","GRADE",*spot,*music,dry);
    CHECK(m2g.style==Style::DryOverlap && m2g.overlapMs==3000);
    AudioMarkers incomingMarked{"S",0,30000,std::nullopt};
    incomingMarked.mixInDurationMs=2300;
    auto incoming=playbackWindow(incomingMarked,30000,reason);
    CHECK(incoming);
    auto withIncoming=operationalIncomingProfile(ItemType::Music,ItemType::Commercial,"GRADE","MAPA",*music,*incoming,sequential);
    CHECK(withIncoming.style==Style::DryOverlap && withIncoming.overlapMs==2300);
    const std::vector<LabItem> seq{
        {"music",ItemType::Music,180000,dry},
        {"spot",ItemType::Commercial,spot->durationMs,g2m},
        {"spot2",ItemType::Commercial,30000,m2m},
        {"music2",ItemType::Music,180000,m2g}};
    const auto plan=planPlaylistMix(seq,false,reason);
    CHECK(plan && plan->cues.size()==4);
    CHECK(plan->cues[1].startMs==177000);
    CHECK(plan->cues[2].startMs==202000);
    CHECK(plan->cues[3].startMs==229000);
    for(const auto& cue:plan->cues){CHECK(cue.fadeInMs==0 && cue.fadeOutMs==0);}
    CHECK(plan->peakActive<=2);
    std::cout<<"R15: edicao livre do proximo, GRADE/MAPA e marcadores comerciais secos OK\n";
}
