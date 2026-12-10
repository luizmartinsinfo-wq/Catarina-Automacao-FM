#include "legacy_txt_plan.hpp"
#include "operational_window.hpp"
#include "programacao_export.hpp"
#include "timeline.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace catarina;
namespace fs=std::filesystem;
void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
void write(const fs::path& p,const std::string& s){std::ofstream f(p);f<<s;if(!f)throw std::runtime_error("write failed");}
Item audio(std::string id){return {id,id,id,id+".mp3",ItemType::Music,120};}
int main(){
 const auto root=fs::temp_directory_path()/("catarina_labels_"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
 fs::create_directories(root/"grade");fs::create_directories(root/"mapa");
 try{
  write(root/"grade/01-12-2026.txt","08:00 (BOM DIA 87) VHT MUSIC\n08:25(GIRO POR SC)\n    Artista - Musica (Ao Vivo)\n09:00! (Especial #1 (Natal)) M001\n09:10 M002\n");
  write(root/"mapa/MAPA.txt","08:20 (APOIOS CULTURAIS) VHT C001 VHT\n09:20 (COMERCIAL) VHT C002 VHT\n");
  auto r=txt::readWindow(root/"grade",root/"mapa","2026-12-01",1);
  check(r.errors.empty() && r.blocks.size()==6,"read both sources");
  check(r.blocks[0].program=="BOM DIA 87" && r.blocks[0].codes=="VHT MUSIC","prefix separate");
  check(r.blocks[1].program=="APOIOS CULTURAIS" && r.blocks[1].codes=="VHT C001 VHT","map name");
  check(r.blocks[2].program=="GIRO POR SC" && r.blocks[2].codes==" [Artista - Musica (Ao Vivo)]","multiline and audio parentheses");
  check(r.blocks[3].program=="Especial #1 (Natal)" && r.blocks[3].hardStart,"nested name and fixed");
  check(r.blocks[4].program.empty() && r.blocks[4].codes=="M002","not sticky");
  write(root/"grade/01-12-2026.txt","08:00 (Nome sem fim VHT\n");
  check(!txt::readWindow(root/"grade",{},"2026-12-01",1).errors.empty(),"reject malformed label");
  Block a{"GRADE|2026-12-01|08:00","2026-12-01",480,BlockType::Musical,"GRADE / BOM DIA 87",{audio("a"),audio("b"),audio("c")}};
  Block b{"MAPA|2026-12-01|08:20","2026-12-01",500,BlockType::Commercial,"MAPA / COMERCIAL",{audio("d")}};
  Block c{"GRADE|2026-12-01|08:25","2026-12-01",505,BlockType::Musical,"GRADE",{audio("e")}};
  auto exported=dailyEditableGradeTxt({a},a.date);
  check(exported.starts_with("08:00 (BOM DIA 87) "),"export name");
  write(root/"grade/01-12-2026.txt",exported);
  auto round=txt::readWindow(root/"grade",{},a.date,1);
  check(round.errors.empty() && round.blocks[0].program=="BOM DIA 87","round trip name");
  Timeline t;check(t.loadEmptySnapshot({a,b,c}),"timeline");check(t.startFromBeginning(),"start");
  auto prepared=mix::operationalWindow(t,"a",2,true);
  check(mix::preparedFutureMatches(t,prepared.items,prepared.blockIds),"initial prepared match");
  check(t.deleteItem("e"),"far edit");check(mix::preparedFutureMatches(t,prepared.items,prepared.blockIds),"retain unaffected decks");
  auto b2=b;b2.label="MAPA / APOIOS CULTURAIS";auto a2=a;a2.label="GRADE / NAO TROCAR";auto c2=c;c2.label="GRADE / PROTEGIDO";
  Timeline::SyncReport report;
  check(t.synchronizeSources({a2,b2,c2},a.date,{c.id},report),"sync labels");
  check(t.blocks()[0].label==a.label && t.blocks()[1].label==b2.label && t.blocks()[2].label==c.label,"protect active/sealed; update future");
  check(t.blocks()[1].items[0].id=="d" && report.updatedBlocks==1,"metadata only");
  check(t.moveItem("c",a.id,"b",InsertSide::Before),"move next");
  check(!mix::preparedFutureMatches(t,prepared.items,prepared.blockIds),"refresh changed next");
  check(t.current()->id=="a","air preserved");
  fs::remove_all(root);std::cout<<"REV6.13.4 labels, round trip, protected metadata and queue prefix OK\n";
 }catch(...){fs::remove_all(root);throw;}
}
