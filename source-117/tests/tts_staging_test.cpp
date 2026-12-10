#include "plan_staging.hpp"
#include "tts_identity.hpp"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <iostream>
int main(){
    catarina::txt::ReadResult txt;
    catarina::txt::PlannedBlock b;
    b.id="GRADE|2026-11-24|300";b.date="2026-11-24";b.minuteOfDay=300;
    b.source="GRADE";b.codes="TTS_AC_01";
    txt.blocks.push_back(b);
    catarina::catalog::Catalog catalog;
    catarina::catalog::SelectionJournal journal;
    const auto out=catarina::staging::prepare(txt,catalog,journal,nullptr,false,"/tmp/tts_bridge");
    assert(out.ready());assert(out.itemCount==1);
    const auto& i=out.timeline.blocks()[0].items[0];
    assert(i.type==catarina::ItemType::Tts);
    assert(i.code=="TTS_AC_01");
    assert(i.path==catarina::ttsbridge::outputFile("/tmp/tts_bridge",i.id));
    const auto repeated=catarina::staging::prepare(txt,catalog,journal,nullptr,false,"/tmp/tts_bridge");
    assert(repeated.ready()&&repeated.timeline.blocks()[0].items[0].path==i.path);
    // Um mesmo codigo em dias distintos NAO pode reutilizar o WAV anterior.
    catarina::txt::ReadResult twoDays=txt;
    auto nextDay=b;nextDay.id="GRADE|2026-11-25|300";
    nextDay.date="2026-11-25";
    twoDays.blocks.push_back(nextDay);
    const auto two=catarina::staging::prepare(twoDays,catalog,journal,nullptr,false,"/tmp/tts_bridge");
    assert(two.ready() && two.itemCount==2);
    assert(two.timeline.blocks()[0].items[0].code==two.timeline.blocks()[1].items[0].code);
    assert(two.timeline.blocks()[0].items[0].path!=two.timeline.blocks()[1].items[0].path);
    auto mapa=b;
    mapa.source="MAPA";mapa.id="MAPA|2026-11-24|300";
    mapa.codes="C001 TTS_AC_01 TTS_AC_01 C002";
    txt.blocks.push_back(mapa);
    const auto both=catarina::staging::prepare(txt,catalog,journal,nullptr,false,"/tmp/tts_bridge");
    assert(both.ready() && both.itemCount==5);
    const auto& mapBlock=both.timeline.blocks()[0];
    assert(mapBlock.type==catarina::BlockType::Commercial);
    assert(mapBlock.items[0].code=="C001" && mapBlock.items[3].code=="C002");
    assert(mapBlock.items[1].type==catarina::ItemType::Tts);
    assert(mapBlock.items[2].type==catarina::ItemType::Tts);
    assert(mapBlock.items[1].id!=mapBlock.items[2].id);
    assert(mapBlock.items[1].path!=mapBlock.items[2].path);
    assert(mapBlock.items[1].path!=i.path);
    const auto again=catarina::staging::prepare(txt,catalog,journal,nullptr,false,"/tmp/tts_bridge");
    assert(again.ready() && again.timeline.blocks()[0].items[1].path==mapBlock.items[1].path);
    std::cout<<"OK: token TTS na GRADE e MAPA, ordem comercial e identidade por ocorrencia\n";
}
