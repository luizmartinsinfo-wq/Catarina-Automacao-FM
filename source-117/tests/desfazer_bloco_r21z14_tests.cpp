#include "timeline.hpp"
#include <iostream>
#include <string>
#include <algorithm>
using namespace catarina;
#define REQUIRE(expr) do { if(!(expr)) {std::cerr << "R21Z14 teste falhou linha " << __LINE__ << ": " << #expr << '\n';return 1;} }while(0)
static Item audio(const std::string& id) {
    Item x;x.id=id;x.title=id;x.code=id;x.path="/radio/"+id+".mp3";
    x.type=ItemType::Music;x.durationSeconds=20;return x;
}
static Block block(const std::string& id,int minute,BlockType type){
    Block b;b.id=id;b.date="2026-11-22";b.minuteOfDay=minute;b.type=type;
    b.items={audio(id+"-vinheta"),audio(id+"-musica")};return b;
}
int main(){
    Timeline t;
    const Block live=block("no-ar",600,BlockType::Musical);
    const Block grade=block("grade-futuro",780,BlockType::Musical);
    const Block mapa=block("mapa-futuro",800,BlockType::Commercial);
    REQUIRE(t.addBlock(live));REQUIRE(t.addBlock(grade));REQUIRE(t.addBlock(mapa));
    REQUIRE(t.startFromBeginning());
    REQUIRE(!t.clearBlock(live.id)); // no ar protegido
    for(const Block& original: {grade,mapa}){
        REQUIRE(t.clearBlock(original.id));
        const auto& blocks=t.blocks();
        const auto found=std::find_if(blocks.begin(),blocks.end(),[&](const Block& b){return b.id==original.id;});
        REQUIRE(found!=blocks.end());REQUIRE(found->items.empty());
        std::string reason;
        REQUIRE(t.restoreUnstartedBlock(original,"2026-11-22",reason));
        const auto restored=std::find_if(t.blocks().begin(),t.blocks().end(),[&](const Block& b){return b.id==original.id;});
        REQUIRE(restored!=t.blocks().end());REQUIRE(restored->type==original.type);
        REQUIRE(restored->items.size()==original.items.size());
        REQUIRE(restored->items[0].id==original.items[0].id);
        REQUIRE(restored->items[1].id==original.items[1].id);
        REQUIRE(t.current()->id==live.items.front().id);
        REQUIRE(!t.restoreUnstartedBlock(original,"2026-11-23",reason));
    }
    std::string reason;
    REQUIRE(!t.restoreUnstartedBlock(live,"2026-11-22",reason));
    std::cout<<"R21Z14 PASS: restauracao segura de GRADE e MAPA, AR protegido\n";
}
