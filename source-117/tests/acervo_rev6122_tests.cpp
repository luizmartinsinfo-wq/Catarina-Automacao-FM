#include "audio_catalog.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
namespace fs=std::filesystem;
using namespace catarina::catalog;
int main(){
 const auto root=fs::temp_directory_path()/"catarina_acervo_rev6122";
 fs::remove_all(root);fs::create_directories(root/"pontes");fs::create_directories(root/"outros");
 auto check=[](bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);};
 try {
 auto write=[](const fs::path& p,const char* contents){std::ofstream out(p,std::ios::binary);out<<contents;};
 write(root/"pontes"/"vinheta.mp3","vinheta original");write(root/"pontes"/"alterada.mp3","original");
 FolderRegistry folders;Catalog catalog;std::string error;
 check(folders.add("GERAL","GERAL",root/"pontes",error),"old folder");
 const auto old=*folders.byCode("GERAL");
 check(catalog.scanRegistered(old,&folders).newRecords==2,"initial scan");
 const auto original=catalog.records();
 check(folders.remove(old.id,error),"remove old folder keeps records");
 check(folders.add("VHT","VINHETA",root/"pontes",error),"new folder");
 const auto dest=*folders.byCode("VHT");
 auto result=catalog.scanRegistered(dest,&folders);
 check(result.uncatalogued==2&&result.transferred==0,"default never takes existing links");
 write(root/"pontes"/"alterada.mp3","changed content");
 result=catalog.scanRegistered(dest,&folders,true);
 check(result.transferred==1&&result.uncatalogued==1&&result.newRecords==0,"explicit transfer verifies signature");
 for(const auto& before:original){
  const auto* after=catalog.byId(before.id);
  check(after&&after->code==before.code&&after->signature==before.signature&&after->manualCode==before.manualCode,"preserved identity and code");
  if(before.filename=="vinheta.mp3")check(after->folderId==dest.id&&after->category=="VINHETA","transferred category");
  else check(after->folderId==old.id,"changed audio kept pending");
 }
 check(catalog.save(root/"catalogo.txt",error),"save transferred records");
 Catalog loaded;check(loaded.load(root/"catalogo.txt",error),"reload catalog V3");
 check(loaded.byFolder(dest.id).size()==1,"persisted folder ownership");
 const auto* linked=loaded.byFolder(dest.id).front();
 catarina::txt::PlannedBlock grade{"GRADE|2026-11-29|08:00","2026-11-29",480,"GRADE",linked->code+", VHT","","DOMINGO.txt",false};
 SelectionJournal journal;check(resolve(grade,loaded,journal,nullptr,&folders).pending==0,"individual code and new folder resolve");
 check(loaded.scanRegistered(dest,&folders,true).transferred==0,"repeat recovery idempotent");
 check(folders.changePath(dest.id,root/"outros",error),"active source path changed");
 check(folders.add("PONTES","VINHETA",root/"pontes",error),"active source reassignment");
 result=loaded.scanRegistered(*folders.byCode("PONTES"),&folders,true);
 check(result.transferred==1&&loaded.records().size()==2,"transfer active source without duplicates");
 fs::create_directories(root/"comerciais");write(root/"comerciais"/"C001 - teste.mp3","spot");
 check(folders.add("COMERCIAIS","COMERCIAL",root/"comerciais",error),"commercial folder");
 const auto commercial=*folders.byCode("COMERCIAIS");
 check(loaded.scanRegistered(commercial,&folders).newRecords==1,"commercial registered");
 check(folders.remove(commercial.id,error),"remove commercial link");
 check(folders.add("SPOTS","SPOT",root/"comerciais",error),"non-commercial destination");
 result=loaded.scanRegistered(*folders.byCode("SPOTS"),&folders,true);
 check(result.transferred==0&&result.uncatalogued==1&&loaded.byCode("C001").size()==1,"MAPA code intact");
 check(fs::exists(root/"pontes"/"vinheta.mp3"),"original file exists");
 fs::remove_all(root);std::cout<<"ACERVO REV6.12.2 OK\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';fs::remove_all(root);return 1;}
}
