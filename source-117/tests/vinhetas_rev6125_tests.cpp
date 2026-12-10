#include "audio_catalog.hpp"
#include "plan_staging.hpp"
#include "operational_window.hpp"
#include <fstream>
#include <iostream>
#include <filesystem>
#include <stdexcept>
using namespace catarina; using namespace catarina::catalog;
#define CHECK(x) do {if(!(x)) throw std::runtime_error(std::to_string(__LINE__)+": " #x);}while(false)
int main(){namespace fs=std::filesystem; auto root=fs::temp_directory_path()/"cat_vht_test_6125";fs::remove_all(root);
try{
for(auto n:{"vinhetas","empty","others","music","geral","com"})fs::create_directories(root/n);
for(auto n:{"vinhetas/ponte.mp3","others/outra.mp3","music/musica.mp3","geral/antiga.mp3","com/C001 - spot.mp3"})std::ofstream(root/n)<<n;
FolderRegistry f;Catalog c;std::string e;SelectionJournal j;
CHECK(f.add("VHT","VINHETA",root/"vinhetas",e));auto old=*f.byCode("VHT");CHECK(c.scanRegistered(old,&f).newRecords==1);auto original=c.records().front();
CHECK(f.add("OUTRAS","VINHETA",root/"others",e));CHECK(c.scanRegistered(*f.byCode("OUTRAS"),&f).newRecords==1);
CHECK(f.add("MUSIC","MUSICA",root/"music",e));CHECK(c.scanRegistered(*f.byCode("MUSIC"),&f).newRecords==1);
CHECK(f.add("COMERCIAIS","COMERCIAL",root/"com",e));CHECK(c.scanRegistered(*f.byCode("COMERCIAIS"),&f).newRecords==1);
txt::PlannedBlock b{"GRADE|2026-11-30|08:00","2026-11-30",480,"GRADE","MUSIC,VHT,MUSIC,"+original.code,"","SEGUNDA.txt",false};
CHECK(resolve(b,c,j,nullptr,&f).pending==0);CHECK(f.changePath(old.id,root/"empty",e));CHECK(f.add("PONTES","VINHETA",root/"vinhetas",e));CHECK(c.scanRegistered(*f.byCode("PONTES"),&f,true).transferred==1);
CHECK(j.save(root/"journal.txt",e));SelectionJournal reopened;CHECK(reopened.load(root/"journal.txt",e));auto z=resolve(b,c,reopened,nullptr,&f);CHECK(z.pending==0);CHECK(z.tokens[1].recordId==original.id);CHECK(z.tokens[3].code==original.code);CHECK(!reopened.changed());
auto fresh=b;fresh.id="GRADE|2026-11-30|09:00";CHECK(resolve(fresh,c,reopened,nullptr,&f).tokens[1].recordId==original.id);CHECK(f.remove(old.id,e));CHECK(resolve(b,c,reopened,nullptr,&f).pending==0);fresh.id="GRADE|2026-11-30|10:00";CHECK(resolve(fresh,c,reopened,nullptr,&f).tokens[1].recordId==original.id);
CHECK(f.add("GERAL","GERAL",root/"geral",e));auto geral=*f.byCode("GERAL");CHECK(c.scanRegistered(geral,&f).newRecords==1);auto g=b;g.codes="GERAL";auto oldG=resolve(g,c,reopened,nullptr,&f);CHECK(oldG.pending==0);CHECK(f.remove(geral.id,e));CHECK(f.add("NOVAS","VINHETA",root/"geral",e));CHECK(c.scanRegistered(*f.byCode("NOVAS"),&f,true).transferred==1);CHECK(resolve(g,c,reopened,nullptr,&f).tokens[0].recordId==oldG.tokens[0].recordId);
txt::ReadResult plan;plan.blocks.push_back(b);auto prepared=staging::prepare(plan,c,reopened,&f,true);CHECK(prepared.errors.empty());CHECK(prepared.unresolvedSlots.empty());auto ready=prepared.timeline.blocks().front();CHECK(ready.items[1].type==ItemType::Vinheta);Timeline t;auto stale=ready;stale.items[1].path.clear();stale.items[1].code="VHT";stale.items[1].title="AUDIO AUSENTE - VHT";CHECK(t.addBlock(stale));CHECK(t.startFromBeginning());auto current=t.current()->id;Timeline::SyncReport report;CHECK(t.synchronizeSources({ready},b.date,{},report));CHECK(t.current()->id==current);CHECK(t.upcoming()->path==original.path);auto w=mix::operationalWindow(t,current,3,true);CHECK(w.items.size()==3);CHECK(w.items[1].code==original.code);
std::ofstream(root/"vinhetas"/"ponte.mp3",std::ios::app)<<"changed";CHECK(staging::prepare(plan,c,reopened,&f,true).unresolvedSlots.at(b.id).contains(1));fs::remove(root/"vinhetas"/"ponte.mp3");auto missing=resolve(b,c,reopened,nullptr,&f);CHECK(!missing.tokens[1].ok());CHECK(!missing.tokens[3].ok());auto unknown=b;unknown.codes="DESCONHECIDA";CHECK(resolve(unknown,c,reopened,nullptr,&f).pending==1);auto commercial=b;commercial.source="MAPA";commercial.codes="C001";CHECK(resolve(commercial,c,reopened,nullptr,&f).pending==0);
fs::remove_all(root);std::cout<<"REV6.12.5: journal, legado, transferencias, staging, sync, pre-carga e protecoes OK\n";return 0;}catch(const std::exception& e){std::cerr<<e.what()<<'\n';fs::remove_all(root);return 1;}}
