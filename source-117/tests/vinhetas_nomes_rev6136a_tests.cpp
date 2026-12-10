#include "audio_catalog.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace catarina;using namespace catarina::catalog;
#define CHECK(x) do {if(!(x))throw std::runtime_error(std::to_string(__LINE__)+": " #x);}while(false)
int main(){namespace fs=std::filesystem;const auto root=fs::temp_directory_path()/("cat_6136a_"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
try{
for(auto n:{"geral","pontes","music","other"})fs::create_directories(root/n);
const auto name="CA_TA_RI_NA_FM.mp3";
std::ofstream(root/"geral"/name,std::ios::binary)<<std::string(400000,'a');
fs::copy_file(root/"geral"/name,root/"pontes"/name);
std::ofstream(root/"music"/"Mesmo.mp3")<<"music";
std::ofstream(root/"other"/"Mesmo.mp3")<<"music";
FolderRegistry f; Catalog c; SelectionJournal j;std::string e;
CHECK(f.add("VHT","VINHETA",root/"geral",e));CHECK(f.add("VP","VINHETA",root/"pontes",e));
CHECK(f.add("MUSIC","MUSICA",root/"music",e));CHECK(f.add("OTHER","MUSICA",root/"other",e));
for(const auto& folder:f.folders())c.scanRegistered(folder,&f);
const auto* v=c.byFolder(f.byCode("VHT")->id).front();const auto* p=c.byFolder(f.byCode("VP")->id).front();
txt::PlannedBlock b{"GRADE|2026-12-01|20:00","2026-12-01",1200,"GRADE","CA_TA_RI_NA_FM [CA_TA_RI_NA_FM] "+p->code+" Mesmo","","01-12-2026.txt",false};
auto result=resolve(b,c,j,nullptr,&f);CHECK(result.tokens.size()==4);CHECK(result.tokens[0].recordId==v->id);CHECK(result.tokens[1].recordId==v->id);CHECK(result.tokens[2].recordId==p->id);CHECK(result.tokens[3].status=="AMBIGUO");
// Mudanca fora das amostras: assinatura antiga igual, mas bytes diferentes.
{std::fstream change(root/"pontes"/name,std::ios::binary|std::ios::in|std::ios::out);change.seekp(100000);change.put('b');}
CHECK(Catalog::signatureMatches(*p));result=resolve(b,c,j,nullptr,&f);CHECK(result.tokens[0].status=="AMBIGUO");CHECK(result.tokens[1].status=="AMBIGUO");CHECK(result.tokens[2].recordId==p->id);
fs::remove(root/"pontes"/name);result=resolve(b,c,j,nullptr,&f);CHECK(result.tokens[0].recordId==v->id);CHECK(result.tokens[1].recordId==v->id);CHECK(!result.tokens[2].ok());
fs::remove_all(root);std::cout<<"Vinhetas nomes: com/sem colchetes, codigo explicito, musica ambigua, copias alteradas e ausencia OK\n";return 0;
}catch(const std::exception& x){std::cerr<<x.what()<<'\n';fs::remove_all(root);return 1;}}
