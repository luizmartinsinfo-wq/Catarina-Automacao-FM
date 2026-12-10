#include "playlist_forecast.hpp"
#include "hora_certa.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
using namespace catarina;
using namespace catarina::forecast;
static Item item(const char* id,int seconds,ItemType type=ItemType::Music){
    Item i; i.id=id;i.code=id;i.title=id;i.type=type;
    i.durationSeconds=seconds;i.path=type==ItemType::Pause?"":"/tmp/teste.mp3";return i;
}
static Timeline timeline(std::vector<Item> items){
    Timeline t;Block b;b.id="block1";b.date="2026-11-22";b.items=std::move(items);
    assert(t.addBlock(std::move(b)));assert(t.startFromBeginning());return t;
}
int main(){
    Item clock=item("clock",0,ItemType::Other);
    clock.title="HORA CERTA (SORTEIO DE VOZ)";clock.code="HORA_CERTA";clock.path="";
    Item voice=item("voice",0,ItemType::Other);
    voice.title="HORA CERTA - HC_CARLOS";voice.code="HC_CARLOS";voice.path="";
    assert(isHoraCertaCommand(clock) && isHoraCertaCommand(voice));
    assert(!isHoraCertaCommand(item("vinheta",7,ItemType::Vinheta)));
    {
        auto t=timeline({item("agora",60),clock,item("depois",9),voice,item("fim",30)});
        const auto result=project(t,20000,{});
        assert(result.size()==4);
        assert(result[0].itemId=="clock" && *result[0].millisecondsFromNow==20000);
        assert(result[1].itemId=="depois" && *result[1].millisecondsFromNow==32000);
        assert(result[2].itemId=="voice" && *result[2].millisecondsFromNow==41000);
        assert(result[3].itemId=="fim" && *result[3].millisecondsFromNow==53000);
        assert(!result[0].approximate && result[1].approximate && result[3].approximate);
        const auto measured=project(t,20000,{{"clock",8000},{"voice",14500}});
        assert(*measured[1].millisecondsFromNow==28000);
        assert(*measured[3].millisecondsFromNow==51500);
        assert(measured[3].approximate);
    }
    {
        auto t=timeline({item("agora",20),clock,item("p",0,ItemType::Pause),item("depois",5)});
        const auto result=project(t,6000,{});
        assert(result.size()==3);
        assert(*result[0].millisecondsFromNow==6000);
        assert(*result[1].millisecondsFromNow==18000);
        assert(!result[2].millisecondsFromNow && result[2].unavailableReason=="APOS PAUSA MANUAL");
    }
    {
        auto t=timeline({clock,item("depois",30)});
        const auto result=project(t,12000,{});
        assert(result.size()==1 && *result[0].millisecondsFromNow==12000 && result[0].approximate);
    }
    {
        namespace fs=std::filesystem;
        const auto folder=fs::temp_directory_path()/"catarina_forecast_r21z9_test";
        std::error_code ec;fs::remove_all(folder,ec);fs::create_directories(folder);
        for(const char* n:{"HORA_09.mp3","MIN_27.mp3","FR_MANHA_01.mp3","HORA_10.mp3"}){
            std::ofstream f(folder/n,std::ios::binary);f<<"SAMPLE";
        }
        catalog::FolderRegistry registry;std::string err;
        assert(registry.add("HC_CARLOS","HORA_CERTA",folder,err));
        const auto candidates=hora_certa::forecastCandidates(registry,"HORA_CERTA",9,27);
        assert(candidates.size()==1 && candidates[0].clips.size()==3);
        const auto onHour=hora_certa::forecastCandidates(registry,"HC_CARLOS",10,0);
        assert(onHour.size()==1 && onHour[0].clips.size()==2); // FR + HORA
        assert(hora_certa::forecastCandidates(registry,"HC_CARLOS",10,35).empty());
        fs::remove_all(folder,ec);
    }
}
