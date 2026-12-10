#include "registered_folders.hpp"
#include "audio_catalog.hpp"
#include "plan_staging.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
namespace fs=std::filesystem;
using namespace catarina::catalog;
int main(){
 const auto root=fs::temp_directory_path()/"catarina_geral_rev691";
 fs::remove_all(root);
 auto check=[](bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);};
 try{
 fs::create_directories(root/"geral");std::ofstream(root/"geral"/"aviso.mp3",std::ios::binary)<<"teste";
 FolderRegistry folders;Catalog catalog;std::string error;
 check(folders.add("GERAL","GERAL",root/"geral",error),"cadastro GERAL");
 catalog.scanRegistered(*folders.byCode("GERAL"),&folders);
 check(catalog.records().size()==1&&catalog.records().front().category=="GERAL","audio GERAL classificado");
 check(folders.save(root/"pastas.txt",error)&&catalog.save(root/"acervo.txt",error),"persistencia GERAL");
 FolderRegistry restored;Catalog reread;
 check(restored.load(root/"pastas.txt",error)&&reread.load(root/"acervo.txt",error),"reabre GERAL");
 check(restored.byCode("GERAL")&&restored.byCode("GERAL")->category=="GERAL","categoria preservada");
 catarina::txt::PlannedBlock block{"GRADE|2026-11-24|08:00","2026-11-24",480,"GRADE","GERAL","","TERCA.txt",false};
 SelectionJournal journal;auto result=resolve(block,reread,journal,nullptr,&restored);
 check(result.pending==0&&result.tokens.size()==1&&result.tokens.front().status=="RESOLVIDO","resolve codigo GERAL na GRADE");
 fs::remove_all(root);std::cout<<"GERAL: cadastro, acervo, persistencia e resolucao OK\n";return 0;
 }catch(const std::exception& e){fs::remove_all(root);std::cerr<<e.what()<<'\n';return 1;}
}
