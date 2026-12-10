#include "audio_catalog.hpp"
#include "registered_folders.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <chrono>
#include <set>
using namespace catarina::catalog;
namespace fs=std::filesystem;
static void ck(bool b,const char* message){if(!b)throw std::runtime_error(message);}
static void write(const fs::path& p,const char* bytes){std::ofstream f(p,std::ios::binary|std::ios::trunc);f<<bytes;ck(bool(f),"write");}
int main(){
 const auto root=fs::temp_directory_path()/("catarina110_"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
 try{
  const auto folder=root/"com";fs::create_directories(folder);
  write(folder/"C001 - A.mp3","AAAA");write(folder/"Livre.mp3","BBBB");write(folder/"Apagar.mp3","CCCC");
  FolderRegistry reg;Catalog cat;std::string err;
  ck(reg.add("COMERCIAIS","COMERCIAL",folder,err),"register");
  const auto f=*reg.byCode("COMERCIAIS");
  ck(cat.scanRegistered(f,&reg).newRecords==3,"scan prefix and free");
  ck(cat.byCode("C001").size()==1,"legacy");
  std::string a=cat.byCode("C001").front()->id,b,c;
  for(const auto& rec:cat.records()){if(rec.filename=="Livre.mp3")b=rec.id;if(rec.filename=="Apagar.mp3")c=rec.id;}
  ck(!b.empty()&&!c.empty(),"find records");
  ck(cat.changeCode(a,"CEPRAG",err)&&cat.changeCode(b,"CEPRAG",err),"manual code shared");
  ck(cat.setValidity(a,"2026-01-01","2099-12-31",err),"validity");
  ck(cat.save(root/"catalog.txt",err)&&cat.saveValidity(root/"catalog.txt",err),"save");
  Catalog loaded;ck(loaded.load(root/"catalog.txt",err),"reload");
  ck(loaded.byCode("CEPRAG").size()==2,"persist free code");
  catarina::txt::PlannedBlock block;block.source="MAPA";block.date="2099-01-01";block.codes="CEPRAG";block.id="MAPA-A";block.minuteOfDay=480;
  SelectionJournal journal;auto one=resolve(block,loaded,journal,nullptr,&reg);
  block.id="MAPA-B";auto two=resolve(block,loaded,journal,nullptr,&reg);
  ck(one.pending==0&&two.pending==0&&one.tokens[0].recordId!=two.tokens[0].recordId,"free code rotation");
  fs::remove(folder/"Apagar.mp3");
  fs::rename(folder/"Livre.mp3",folder/"Renomeado.mp3");
  write(folder/"C001 - A.mp3","AAAA nova versao");write(folder/"Novo.mp3","DDDD");
  const auto sync=loaded.scanRegistered(f,&reg);
  ck(sync.removedRecords==1&&sync.movedFiles==1&&sync.updatedRecords==1&&sync.newRecords==1,"sync diff");
  ck(!loaded.byId(c)&&loaded.byId(b)&&loaded.byId(b)->filename=="Renomeado.mp3","rename identity and removal");
  ck(loaded.byId(a)&&loaded.byId(a)->code=="CEPRAG"&&loaded.byId(a)->validFrom=="2026-01-01","settings survive replace");
  ck(loaded.byCode("CEPRAG").size()==2,"manual code not overwritten");
  ck(loaded.save(root/"catalog.txt",err),"save sync");
  Catalog again;ck(again.load(root/"catalog.txt",err)&&again.records().size()==3,"reload sync and existing validity");
  ck(again.scanRegistered(f,&reg).newRecords==0,"idempotent");
  fs::rename(folder,root/"offline");
  const auto offline=again.scanRegistered(f,&reg);
  ck(offline.removedRecords==0&&again.records().size()==3&&!offline.warnings.empty(),"offline protection");
  fs::remove_all(root);std::cout<<"ACERVO_110_OK\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';fs::remove_all(root);return 1;}
}
