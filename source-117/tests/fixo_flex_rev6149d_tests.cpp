#include "timeline.hpp"
#include "fixed_schedule.hpp"
#include "fixed_indicator.hpp"
#include "legacy_txt_plan.hpp"
#include "programacao_export.hpp"
#include "operational_window.hpp"
#include "block_serialization_cache.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace catarina;
int checks=0;
#define CHECK(x) do { ++checks; if(!(x))throw std::runtime_error("FALHA linha "+std::to_string(__LINE__)+": " #x); } while(0)
Block block(std::string id,int minute,bool fixed=false,bool flex=false,BlockType type=BlockType::Musical,std::string date="2026-12-05"){
    Block b;b.id=id;b.date=date;b.minuteOfDay=minute;b.type=type;b.label="GRADE / "+id;b.hardStart=fixed;b.flexibleStart=flex;
    b.items.push_back({id+"#1","M001","Audio","C:/audio.mp3",ItemType::Music,180});return b;
}
int main(){
    Timeline t;CHECK(t.addBlock(block("A",660)));CHECK(t.addBlock(block("B",690)));CHECK(t.addBlock(block("F",720)));CHECK(t.addBlock(block("R",721,true)));CHECK(t.addBlock(block("MID",0,true,true,BlockType::Musical,"2026-12-06")));CHECK(t.startFromBeginning());
    const auto before=t.current()->id;
    CHECK(!t.setFixedRule("A",true,true,120,"2026-12-05",700));
    CHECK(!t.setFixedRule("B",true,true,120,"2026-12-05",700));
    CHECK(t.setFixedRule("F",true,true,120,"2026-12-05",700));CHECK(t.current()->id==before);
    CHECK(t.blocks()[2].fixedOverride&&t.blocks()[2].flexibleStart&&t.blocks()[2].fixedWaitSeconds==120);
    auto target=nextFixedTarget(t,"2026-12-05",719*60000LL);CHECK(target&&target->blockId=="F"&&target->flexible&&target->millisecondsUntil==60000);
    CHECK(!flexibleMustFire(0,120,false));CHECK(!flexibleMustFire(119999,120,false));CHECK(flexibleMustFire(120000,120,false));CHECK(flexibleMustFire(2000,120,true));CHECK(!flexibleMustFire(999999999,0,false));CHECK(flexibleMustFire(999999999,0,true));
    auto rigid=nextFixedTarget(t,"2026-12-05",721*60000LL,{}, {},true);CHECK(rigid&&rigid->blockId=="R"&&!rigid->flexible&&rigid->millisecondsUntil==0);
    CHECK(t.jumpToFixedBlock("F"));CHECK(t.current()->id=="F#1");CHECK(t.blocks()[1].items[0].id=="B#1");CHECK(!t.jumpToFixedBlock("F"));
    auto mid=nextFixedTarget(t,"2026-12-05",86399500,"2026-12-05|720");CHECK(mid&&mid->blockId=="MID"&&mid->millisecondsUntil==500);
    mid=nextFixedTarget(t,"2026-12-06",0,"2026-12-05|720");CHECK(mid&&mid->flexible&&mid->millisecondsUntil==0);
    CHECK(!nextFixedTarget(t,"2026-12-06",6000,"2026-12-05|720"));
    Timeline sync;CHECK(sync.addBlock(block("A",660)));CHECK(sync.addBlock(block("B",690)));CHECK(sync.addBlock(block("F",720)));CHECK(sync.startFromBeginning());
    Timeline::SyncReport report;
    CHECK(sync.synchronizeSources({block("A",660,true),block("B",690,true),block("F",720,true,true)},"2026-12-05",{},report,nullptr,nullptr,false,nullptr,false,false,700));
    CHECK(!sync.blocks()[0].hardStart&&!sync.blocks()[1].hardStart&&sync.blocks()[2].flexibleStart);
    CHECK(sync.synchronizeSources({block("F",720)},"2026-12-05",{},report,nullptr,nullptr,false,nullptr,false,false,700));CHECK(!sync.blocks()[2].hardStart);
    CHECK(sync.setFixedRule("F",true,true,60,"2026-12-05",700));
    CHECK(sync.synchronizeSources({block("F",720)},"2026-12-05",{},report,nullptr,nullptr,false,nullptr,false,false,700));CHECK(sync.blocks()[2].flexibleStart);
    CHECK(sync.setFixedRule("F",true,true,-1,"2026-12-05",700,{},false));
    CHECK(sync.synchronizeSources({block("F",720,true)},"2026-12-05",{},report,nullptr,nullptr,false,nullptr,false,false,700));CHECK(sync.blocks()[2].hardStart&&!sync.blocks()[2].flexibleStart);
    CHECK(sync.synchronizeSources({block("F",720,true,true)},"2026-12-05",{"F"},report,nullptr,nullptr,false,nullptr,false,false,700));CHECK(!sync.blocks()[2].flexibleStart);
    Timeline pair;CHECK(pair.addBlock(block("A",660)));CHECK(pair.addBlock(block("MF",720,true,true,BlockType::Commercial)));CHECK(pair.addBlock(block("GR",720,true)));CHECK(pair.startFromBeginning());
    target=nextFixedTarget(pair,"2026-12-05",720*60000LL);CHECK(target&&target->blockId=="GR");
    auto indic=nextFixedForIndicator(pair,"2026-12-05",719*60000LL,"",false);CHECK(indic&&indic->blockId=="GR"&&!indic->flexible);
    CHECK(!nextFixedTarget(pair,"2026-12-05",720*60000LL,"2026-12-05|720"));
    CHECK(mix::operationalWindow(pair,"A#1",4,true).items.size()==1);
    auto b=block("F",720,true,true);CHECK(dailyEditableGradeTxt({b},b.date).find("~12:00")!=std::string::npos);auto changed=b;changed.flexibleStart=false;CHECK(!identicalSerializedBlock(b,changed));changed=b;changed.fixedWaitSeconds=60;CHECK(!identicalSerializedBlock(b,changed));
    const auto path=std::filesystem::temp_directory_path()/"catarina_9d_fixed_test";std::filesystem::remove_all(path);std::filesystem::create_directories(path);
    {std::ofstream f(path/"GRADE.txt");f<<"[TODOS]\n~12:00 M001\n!21:00 M002\n23:00~ M003\n";}
    auto result=txt::readWindow(path,{},"2026-12-05",1);CHECK(result.errors.empty()&&result.blocks.size()==3);CHECK(result.blocks[0].hardStart&&result.blocks[0].flexibleStart);CHECK(result.blocks[1].hardStart&&!result.blocks[1].flexibleStart);CHECK(result.blocks[2].flexibleStart);std::filesystem::create_directories(path/"mapa");
    {std::ofstream f(path/"mapa"/"MAPA.txt");f<<"[TODOS]\n~12:00 C001\n!21:00 C002\n";}
    result=txt::readWindow(path,path/"mapa","2026-12-05",1);
    CHECK(result.errors.empty()&&result.blocks.size()==5);
    CHECK(result.blocks[0].source=="MAPA"&&result.blocks[0].hardStart&&result.blocks[0].flexibleStart);
    CHECK(result.blocks[2].source=="MAPA"&&result.blocks[2].hardStart&&!result.blocks[2].flexibleStart);
    std::filesystem::remove_all(path);
    std::cout<<"FIXO FLEX REV6.14.9D: "<<checks<<" verificacoes OK\n";
}
