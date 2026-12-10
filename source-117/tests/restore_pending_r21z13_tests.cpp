#include "timeline.hpp"
#include "playlist_forecast.hpp"
#include <cstdlib>
#include <iostream>
#include <string>
using namespace catarina;
#define REQUIRE(x) do{if(!(x)){std::cerr<<"Falha linha "<<__LINE__<<": "<<#x<<'\n';return 1;}}while(0)
static Item music(const std::string& id,const std::string& title,int seconds=30){
    Item x;x.id=id;x.title=title;x.path="/virtual/"+title+".mp3";x.type=ItemType::Music;x.durationSeconds=seconds;return x;
}
static Item pending(const std::string& id,const std::string& txt){
    Item x;x.id=id;x.code=txt;x.title="ITEM PENDENTE - NAO EXECUTAR";x.type=ItemType::Other;return x;
}
int main(){
    Timeline t;
    Block now; now.id="GRADE|2026-11-22|600";now.date="2026-11-22";now.minuteOfDay=600;
    now.items={music("now1","AO VIVO",180)};
    Block later;later.id="GRADE|2026-11-22|745";later.date="2026-11-22";later.minuteOfDay=745;
    later.items={music("b0","VINHETA",10),music("b1","A",50),music("b2","VINHETA",10),music("b3","B",90),music("b4","B",90),music("b5","C",80)};
    REQUIRE(t.addBlock(now));REQUIRE(t.addBlock(later));REQUIRE(t.startFromBeginning());
    Block src=later;src.items={music("b0","VINHETA",10),music("b1","A2",70),pending("b2","vinheta sem registro"),music("b3","B",90),music("b5","C",80)};
    std::string error;
    REQUIRE(t.restoreUnstartedBlock(src,"2026-11-22",error));
    REQUIRE(t.current()->id=="now1");
    REQUIRE(t.blocks()[1].items.size()==5);
    REQUIRE(t.blocks()[1].items[1].title=="A2");
    REQUIRE(t.blocks()[1].items[2].title=="ITEM PENDENTE - NAO EXECUTAR");
    REQUIRE(t.blocks()[1].items[3].title=="B");
    REQUIRE(t.blocks()[1].items[4].title=="C");
    auto times=forecast::project(t,20000,{});
    REQUIRE(times.size()==5);
    REQUIRE(times[0].millisecondsFromNow==20000);
    REQUIRE(times[1].millisecondsFromNow==30000);
    REQUIRE(times[2].millisecondsFromNow==100000);
    REQUIRE(times[3].millisecondsFromNow==100000); // PENDENTE = 0s
    REQUIRE(times[4].millisecondsFromNow==190000);
    // Nao pode restaurar o bloco NO AR.
    Block forbidden=now;forbidden.items={music("forbidden","ERRO",9)};
    REQUIRE(!t.restoreUnstartedBlock(forbidden,"2026-11-22",error));
    REQUIRE(t.current()->id=="now1");
    // PENDENTE nao altera ETA mesmo se metadado espurio for injetado.
    auto bypass=forecast::project(t,20000,{{"b2",120000}});
    REQUIRE(bypass[3].millisecondsFromNow==100000);
    return 0;
}
