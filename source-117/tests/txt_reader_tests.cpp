#include "legacy_txt_plan.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace catarina::txt;
namespace fs=std::filesystem;
int checks=0;
void check(bool cond, std::string msg) {
    ++checks;
    if(!cond) throw std::runtime_error("TXT_FAIL "+msg);
}
void file(const fs::path& p,const std::string& text) {
    std::ofstream f(p,std::ios::binary); if(!f)throw std::runtime_error("unable to write");f<<text;
}
int main(){
    const auto root=fs::temp_directory_path()/"catarina_txt_reader_v05_regression";
    fs::remove_all(root);
    fs::create_directories(root/"grade");fs::create_directories(root/"mapa");
    auto grade=root/"grade",mapa=root/"mapa";
    file(grade/"GRADE.txt","[SABADO]\n23:55 M001 VHT MUSIC\n[DOMINGO]\n00:00 M002\n00:20 M003\n");
    file(mapa/"MAPA.txt","[SABADO]\n23:57 C010\n[DOMINGO]\n!00:00 C000\n00:15 C011\n");
    const auto result=readWindow(grade,mapa,"2026-11-07",2);
    check(result.errors.empty(),"grade mapa read");
    check(result.blocks.size()==6,"48h across midnight");
    check(result.blocks[0].codes=="M001 VHT MUSIC","preserve entire code expression");
    check(result.blocks[1].source=="MAPA","mapa commercial");
    check(result.blocks[2].source=="MAPA" && result.blocks[2].hardStart,"mapa first at same time with hard clock");
    check(result.blocks[3].source=="GRADE","grade after map at same time");
    check(result.blocks[0].id=="GRADE|2026-11-07|23:55","stable block identity");
    check(readWindow(grade,mapa,"2026-11-07",2).blocks[0].id==result.blocks[0].id,"same id reread");
    file(grade/"08-11-2026.txt","01:00 M004\n");
    auto specific=readWindow(grade,mapa,"2026-11-07",2);
    check(specific.errors.empty(),"dated file read");
    check(specific.blocks.size()==5,"date overrides generic only on same day");
    check(specific.blocks.back().codes=="M004","dated wins");
    file(grade/"08-11-2026.txt","01:00 M004\n01:00 M005\n");
    auto malformed=readWindow(grade,mapa,"2026-11-07",2);
    check(malformed.errors.size()==1,"duplicate minute error isolated");
    check(malformed.blocks.size()==4,"keeps saturday and mapa sunday");
    check(malformed.blocks[0].codes=="M001 VHT MUSIC","prior day preserved");
    fs::remove(grade/"08-11-2026.txt");
    file(grade/"TERÇA-FEIRA.txt","# PROGRAMA: BOM DIA 87\n[TERÇA-FEIRA]\n08:00 VHT MUSIC\n08:10 VHT MUSIC # PROGRAMA: CATARINA ESPORTES\n08:20 VHT MUSIC\n# PROGRAMA: CHEGA MAIS\n09:00 VHT MUSIC\n");
    auto tuesday=readWindow(grade,{},"2026-11-10",1);
    check(tuesday.errors.empty() && tuesday.blocks.size()==4,"accent weekday and program");
    check(tuesday.blocks[0].program=="BOM DIA 87","comment header");
    check(tuesday.blocks[1].program=="CATARINA ESPORTES","inline program");
    check(tuesday.blocks[2].program=="BOM DIA 87","inline not sticky");
    check(tuesday.blocks[3].program=="CHEGA MAIS","new program");
    check(tuesday.blocks[0].codes=="VHT MUSIC","preserved symbolic codes");
    file(grade/"10-11-2026.txt","09:00 M003\n");
    check(readWindow(grade,{},"2026-11-10",1).blocks[0].codes=="M003","specific beats weekday");
    fs::remove(grade/"10-11-2026.txt");fs::remove(grade/"TERÇA-FEIRA.txt");
    file(grade/"SEMANA.txt","[TERÇA-FEIRA]\n08:30 M022\n[QUARTA]\n09:00 M033\n");
    auto wk=readWindow(grade,{},"2026-11-10",1);
    check(wk.blocks.size()==1 && wk.blocks[0].codes=="M022","semana section");
    auto wed=readWindow(grade,{},"2026-11-11",1);
    check(wed.blocks.size()==1 && wed.blocks[0].codes=="M033","other weekday in section");
    // Test Latin-1 ANSI, no hard failure for old editor.
    fs::remove(grade/"SEMANA.txt");
    std::string latin="[TER";latin.push_back(char(0xC7)); latin+="A-FEIRA]\n08:35 VHT MUSIC # PROGRAMA: Ac";
    latin.push_back(char(0xF3)); latin+="rda Catarina\n";
    file(grade/"TERÇA-FEIRA.txt",latin);
    auto ansi=readWindow(grade,{},"2026-11-10",1);
    check(ansi.blocks.size()==1 && ansi.errors.empty(),"latin1 decoded");
    check(ansi.blocks[0].program=="Acórda Catarina","latin1 accents preserved");
    check(ansi.blocks[0].codes=="VHT MUSIC","latin1 code unchanged");
    const auto missing=readWindow(grade,root/"missing", "2026-11-10",1);
    check(missing.errors.size()==1 && missing.blocks.size()==1,"missing map does not erase grade");
    check(readWindow(grade,{},"2026-02-29",1).errors.size()==1,"bad date rejected");
    check(readWindow(grade,{},"2026-11-10",8).errors.size()==1,"bad horizon rejected");
    file(grade/"10-11-26.txt","09:00 SHORT\n");
    file(mapa/"Mapa10-11-26.txt","09:00 C001, TTS_HC_CARLOS\n");
    auto shortDay=readWindow(grade,mapa,"2026-11-10",1);
    check(shortDay.errors.empty() && shortDay.blocks.size()==2,"short date sources");
    check(shortDay.blocks[0].codes=="C001 TTS_HC_CARLOS" && shortDay.blocks[1].codes=="SHORT","short date beats weekly");
    file(grade/"10-11-2026.txt","99:00 M001\n");
    auto fail=readWindow(grade,{},"2026-11-10",1);
    check(fail.errors.size()==1 && fail.blocks.empty(),"invalid time rejects day atomically");
    fs::remove_all(root);
    std::cout<<"GRADE_MAPA_TXT_OK "<<checks<<" verificacoes"<<std::endl;
}
