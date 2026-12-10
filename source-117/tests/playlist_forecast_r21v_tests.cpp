#include "playlist_forecast.hpp"
#include <cassert>
#include <string>
using namespace catarina;
using namespace catarina::forecast;

static Timeline sample(const std::vector<Item>& items){
    Timeline t;
    Block b; b.id="b1";b.date="2026-11-21";b.items=items;
    assert(t.addBlock(b));assert(t.startFromBeginning());return t;
}
static Item audio(const char* id,int sec=30,ItemType type=ItemType::Music){
    Item a; a.id=id;a.title=id;a.path="/tmp/exemplo.mp3";a.durationSeconds=sec;a.type=type;
    if(type==ItemType::Pause){a.path="";a.durationSeconds=0;}
    return a;
}
int main(){
    {
        auto t=sample({audio("a"),audio("b",20),audio("c",30)});
        auto result=project(t,15000,{},{});
        assert(result.size()==2 && *result[0].millisecondsFromNow==15000);
        assert(*result[1].millisecondsFromNow==35000);
    }
    {
        auto t=sample({audio("a"),audio("b",20),audio("c",30)});
        auto result=project(t,15000,{},{{"a",5000},{"b",3000}});
        assert(*result[0].millisecondsFromNow==10000);
        assert(*result[1].millisecondsFromNow==27000);
        auto measured=project(t,15000,{},{{"a",5000}},6500);
        assert(*measured[0].millisecondsFromNow==6500);
    }
    {
        auto t=sample({audio("a"),audio("p",0,ItemType::Pause),audio("b")});
        auto result=project(t,7000,{},{{"a",2000}});
        assert(*result[0].millisecondsFromNow==7000);
        assert(!result[1].millisecondsFromNow && result[1].unavailableReason=="APOS PAUSA MANUAL");
    }
    {
        auto t=sample({audio("a"),audio("loop",40,ItemType::Track),audio("b")});
        auto result=project(t,7000,{},{});
        assert(*result[0].millisecondsFromNow==7000);
        assert(!result[1].millisecondsFromNow && result[1].unavailableReason=="TRILHA EM LOOP");
    }
    {
        auto t=sample({audio("a"),audio("unknown",0),audio("next")});
        auto result=project(t,7000,{},{});
        assert(*result[0].millisecondsFromNow==7000);
        assert(!result[1].millisecondsFromNow && result[1].unavailableReason=="DURACAO DO AUDIO DESCONHECIDA");
        auto recovered=project(t,7000,{{"unknown",16500}},{});
        assert(*recovered[1].millisecondsFromNow==23500);
    }
    {
        auto t=sample({audio("a"),audio("txt",0,ItemType::Txt),audio("next")});
        auto result=project(t,1000,{},{});
        assert(*result[0].millisecondsFromNow==1000 && !result[1].millisecondsFromNow);
        auto paused=project(t,1000,{},{},std::nullopt,true);
        assert(!paused[0].millisecondsFromNow);
    }
    {
        auto t=sample({audio("a"),audio("b",4),audio("c",3)});
        auto result=project(t,2000,{},{{"b",30000}});
        assert(*result[1].millisecondsFromNow==3001); // sobreposição limitada por (duração do próximo - 1 ms)
    }
}
