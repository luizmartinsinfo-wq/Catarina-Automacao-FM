
#include "audio_catalog.hpp"
#include "registered_folders.hpp"
#include "legacy_txt_plan.hpp"
#include "plan_staging.hpp"
#include "tts_identity.hpp"
#include <filesystem>
#include <fstream>
#include <chrono>
#include <stdexcept>
#include <iostream>
using namespace catarina::catalog;
namespace fs=std::filesystem;
static void ck(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
static void write(const fs::path& p,const char* s){std::ofstream f(p,std::ios::binary);f<<s;ck(bool(f),"write");}
int main(){
 const auto root=fs::temp_directory_path()/("catarina112_"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
 try{
  auto com=root/"com",map=root/"map",grade=root/"grade";
  fs::create_directories(com);fs::create_directories(map);fs::create_directories(grade);
  write(com/"C001 - A.mp3","AAAA");write(com/"Ceprag Natal.mp3","BBBB");
  write(com/"Comercio.mp3","CCCC");write(com/"NOME MAIUSCULO.mp3","DDDD");
  FolderRegistry reg;Catalog cat;std::string err;
  ck(reg.add("COMERCIAIS","COMERCIAL",com,err),"register");
  ck(cat.scanRegistered(*reg.byCode("COMERCIAIS"),&reg).newRecords==4,"scan");
  for(const auto& r:cat.records())if(r.filename=="Ceprag Natal.mp3"){
    const auto id=r.id;ck(cat.changeCode(id,"9DAD",err),"free code");break;
  }
  write(map/"01-01-2099.txt","08:00 C001 9DAD\n08:15 Ceprag Natal, Comercio.mp3\n08:30 NOME MAIUSCULO\n08:45 \"Ceprag Natal\"\n09:00 C001;9DAD\n09:15 Comercio\n09:30 c001 9dad\n");
  auto p=catarina::txt::readWindow({},map,"2099-01-01",1);
  ck(p.errors.empty()&&p.blocks.size()==7,"parse MAPA");
  SelectionJournal j;
  for(const auto& block:p.blocks){auto res=resolve(block,cat,j,nullptr,&reg);ck(res.pending==0,"resolve MAPA by code or name");}
  write(grade/"01-01-2099.txt","08:00 MUSIC\n");
  write(grade/"GRADE.txt","08:00 VHT MUSIC\n");
  auto model=catarina::txt::readWindow(grade,{},"2099-01-01",1,true);
  ck(model.errors.empty()&&model.blocks.size()==1&&model.blocks[0].codes=="VHT MUSIC","model bypasses dated file");
  // TTS comercial: preserve the sequence, even before WAV generation.
  write(map/"01-01-2099.txt","08:00 C001;TTS_AC_01;9DAD;TTS_AC_01\n");
  auto ttsPlan=catarina::txt::readWindow({},map,"2099-01-01",1);
  ck(ttsPlan.errors.empty()&&ttsPlan.blocks.size()==1,"parse TTS MAPA");
  SelectionJournal tj;
  const auto audio=(root/"tts").string();
  const auto prepared=catarina::staging::prepare(ttsPlan,cat,tj,&reg,false,audio);
  ck(prepared.ready()&&prepared.blockCount==1&&prepared.itemCount==4&&prepared.missingCount==0,"stage TTS MAPA without generated WAV");
  const auto& b=prepared.timeline.blocks().front();
  ck(b.type==catarina::BlockType::Commercial&&b.items.size()==4,"keep commercial block");
  ck(b.items[0].type==catarina::ItemType::Commercial&&b.items[0].code=="C001","first commercial preserved");
  ck(b.items[2].type==catarina::ItemType::Commercial&&b.items[2].code=="9DAD","second commercial preserved");
  for(const auto i:{1,3}){
    ck(b.items[i].type==catarina::ItemType::Tts&&b.items[i].code=="TTS_AC_01","TTS in commercial sequence");
    ck(b.items[i].path==catarina::ttsbridge::outputFile(audio,b.items[i].id),"per-occurrence WAV");
  }
  ck(b.items[1].id!=b.items[3].id&&b.items[1].path!=b.items[3].path,"repeated TTS must never share WAV");
  fs::remove_all(root);return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';fs::remove_all(root);return 1;}
}
