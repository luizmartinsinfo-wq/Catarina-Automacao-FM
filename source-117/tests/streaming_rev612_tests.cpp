#include "streaming_item.hpp"
#include "block_duration.hpp"
#include "operational_window.hpp"
#include "programacao_export.hpp"
#include "plan_staging.hpp"
#include <cassert>
#include <iostream>
#include <filesystem>
#include <fstream>
using namespace catarina;
int main(){
    Item stream{"stream","@STREAMING","A Voz do Brasil","https://example.invalid/live.mp3",ItemType::Other,3600};
    const auto encoded=streaming::token(stream);assert(!encoded.empty());
    auto decoded=streaming::parse(encoded);assert(decoded&&decoded->title==stream.title&&decoded->path==stream.path&&decoded->durationSeconds==3600);
    assert(!streaming::parse("[STREAM:0|Teste|https://example.invalid/live]"));
    assert(!streaming::parse("[STREAM:3600|Teste|file:///tmp/test]"));
    assert(!streaming::parse("[STREAM:3600|Teste|https://example.invalid/a|b]"));
    Item a{"a","A","a","a.mp3",ItemType::Music,120};Item b{"b","B","b","b.mp3",ItemType::Music,180};
    Block block{"G","2026-11-29",1140,BlockType::Musical,"GRADE",{a,stream,b},true};
    auto total=blockDuration(block,[](const Item& i){return i.durationSeconds;});assert(total.seconds==3900&&!total.partial);
    block.items.push_back(Item{"pause","PAUSA","PAUSA","",ItemType::Pause,0});
    total=blockDuration(block,[](const Item& i){return i.durationSeconds;});assert(total.seconds==3900&&total.partial);
    Timeline t;assert(t.addBlock(block));assert(t.startFromBeginning());
    assert(mix::operationalWindow(t,"a",5,true).items.size()==1);assert(t.next());assert(t.current()->id=="stream");
    assert(mix::operationalWindow(t,"stream",5,true).items.empty());assert(t.next());assert(t.current()->id=="b");
    auto changed=stream;changed.durationSeconds=1800;assert(Timeline::sourceSignature(stream)!=Timeline::sourceSignature(changed));
    auto exported=dailyEditableGradeTxt({Block{"G","2026-11-29",1140,BlockType::Musical,"GRADE",{stream},true}},"2026-11-29");
    assert(exported.find(encoded)!=std::string::npos);
    txt::ReadResult request;txt::PlannedBlock input;input.id="G";input.date="2026-11-29";input.minuteOfDay=1140;input.source="GRADE";input.codes=encoded;input.hardStart=true;request.blocks.push_back(input);
    catalog::Catalog catalog;catalog::SelectionJournal journal;auto prepared=staging::prepare(request,catalog,journal);
    assert(prepared.errors.empty());assert(prepared.timeline.blocks().size()==1);assert(prepared.timeline.blocks().front().items.front().path==stream.path);
    // A mesma fonte salva pode ser usada em datas diferentes sem intervenção.
    auto day2=input;day2.id="G2";day2.date="2026-11-30";request.blocks.push_back(day2);
    auto repeated=staging::prepare(request,catalog,journal);assert(repeated.errors.empty());assert(repeated.timeline.blocks().size()==2);
    for(const auto& day:repeated.timeline.blocks()){
        assert(day.hardStart&&day.minuteOfDay==1140&&day.items.size()==1);
        const auto& item=day.items.front();assert(item.path==stream.path&&item.durationSeconds==3600&&item.title==stream.title);
    }
    assert(repeated.timeline.blocks()[0].items.front().id!=repeated.timeline.blocks()[1].items.front().id);
    // Parse the real weekly TXT format, not just an in-memory staging request.
    namespace fs=std::filesystem;const auto temp=fs::temp_directory_path()/"catarina_rev149_weekly_stream_test";
    fs::create_directories(temp);{std::ofstream file(temp/"GRADE.txt");file<<"[DOMINGO]\n!19:00 "<<encoded<<"\n[SEGUNDA]\n!19:00 "<<encoded<<"\n";}
    const auto weekly=txt::readWindow(temp,{},"2026-11-29",2);assert(weekly.errors.empty()&&weekly.blocks.size()==2);
    for(const auto& day:weekly.blocks)assert(day.codes==encoded&&day.hardStart&&day.minuteOfDay==1140);
    const auto weeklyPrepared=staging::prepare(weekly,catalog,journal);assert(weeklyPrepared.errors.empty()&&weeklyPrepared.timeline.blocks().size()==2);
    fs::remove(temp/"GRADE.txt");fs::remove(temp);
    std::cout<<"REV6.14.9: token, staging, export, duração, assinatura, barreira e reutilização em dois dias aprovados\n";
}
