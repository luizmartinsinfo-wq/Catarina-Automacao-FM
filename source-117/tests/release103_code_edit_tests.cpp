#include "catalog_scan_worker.hpp"
#include "hora_certa.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <chrono>
namespace fs=std::filesystem;
using namespace catarina::catalog;
int main(){
 int checks=0;auto ck=[&](bool ok,const char* why){++checks;if(!ok)throw std::runtime_error(why);};
 auto root=fs::temp_directory_path()/("cat103_"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
 try{
 auto c=root/"catalog.txt",f=root/"folders.txt",audio=root/"vinhetas";
 fs::create_directories(audio);for(int i=0;i<12;++i){std::ofstream out(audio/(std::to_string(i)+".wav"));out<<"file "<<i;}
 FolderRegistry reg;std::string err;ck(reg.add("VHTESP","VINHETA",audio,err),"folder");ck(reg.save(f,err),"folder save");Catalog cat;ck(cat.scanRegistered(*reg.byCode("VHTESP"),&reg).newRecords==12,"scan");ck(cat.save(c,err),"save");
 auto original=FileSnapshot::read(c);std::vector<std::string> ids;for(const auto& r:cat.records())ids.push_back(r.id);
 {auto e=prepareCodeEdit(c,f,ids,"VHTDOM");ck(e->error.empty(),"prepare");ck(fs::exists(e->stagedFile),"stage exists");ck(original.unchanged(c),"stage does not write live");}
 ck(original.unchanged(c),"cancel preserves live");auto e=prepareCodeEdit(c,f,ids,"87");ck(e->error.empty(),"prepare numeric");ck(commitCodeEdit(*e,c,f,err),"commit");Catalog updated;ck(updated.load(c,err),"reload");ck(updated.byCode("87").size()==12,"shared numeric");
 for(const auto& r:cat.records()){auto* n=updated.byId(r.id);ck(n&&n->path==r.path&&n->signature==r.signature&&n->folderId==r.folderId&&n->filename==r.filename,"identity intact");}
 auto old=prepareCodeEdit(c,f,ids,"VHTSAB"),fresh=prepareCodeEdit(c,f,ids,"VHTSEG");ck(commitCodeEdit(*fresh,c,f,err),"new commit");ck(!commitCodeEdit(*old,c,f,err),"reject stale");ck(updated.load(c,err)&&updated.byCode("VHTSEG").size()==12,"no stale overwrite");
 auto invalid=prepareCodeEdit(c,f,ids,"C087");ck(!invalid->error.empty(),"reject commercial");ck(!commitCodeEdit(*invalid,c,f,err),"reject invalid commit");auto reserved=prepareCodeEdit(c,f,ids,"VHTESP");ck(!reserved->error.empty(),"reserved folder");auto partial=prepareCodeEdit(c,f,{ids.front(),"UNKNOWN"},"VHTTER");ck(!partial->error.empty(),"unknown id");ck(!commitCodeEdit(*partial,c,f,err),"no partial commit");ck(updated.load(c,err)&&updated.byCode("VHTSEG").size()==12,"original remains");
 auto voice=root/"hora";fs::create_directories(voice);std::ofstream(voice/"H13.mp3")<<"hour";std::ofstream(voice/"M57.mp3")<<"minute";ck(reg.add("HORACC","HORA_CERTA",voice,err),"custom bank");auto index=catarina::hora_certa::indexBanks(reg);auto seq=catarina::hora_certa::resolveIndexed(reg,index,"HORACC",13,57,"","");ck(seq.ok&&seq.clips.size()==2,"cached clock");
 fs::remove_all(root);std::cout<<"RELEASE103_OK "<<checks<<" verificacoes\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<"\n";fs::remove_all(root);return 1;}
}
