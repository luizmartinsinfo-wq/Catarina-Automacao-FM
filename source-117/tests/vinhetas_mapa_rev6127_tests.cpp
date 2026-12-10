#include "audio_catalog.hpp"
#include "plan_staging.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace catarina;
using namespace catarina::catalog;
#define CHECK(x) do { if(!(x)) throw std::runtime_error(std::to_string(__LINE__)+": " #x); } while(false)
int main(){
 namespace fs=std::filesystem;
 const auto root=fs::temp_directory_path()/"cat_rev6127_mapa";
 fs::remove_all(root);
 try {
  for(auto n:{"old","geral","pontes","com"})fs::create_directories(root/n);
  for(auto n:{"abertura.mp3","saida.mp3"}){
   std::ofstream(root/"old"/n)<<n;
   fs::copy_file(root/"old"/n,root/"geral"/n);
   fs::copy_file(root/"old"/n,root/"pontes"/n);
  }
  std::ofstream(root/"com"/"C001 - spot.mp3")<<"spot original";
  FolderRegistry f; Catalog c; SelectionJournal j; std::string e;
  CHECK(f.add("VHT","VINHETA",root/"old",e));
  const auto oldFolder=*f.byCode("VHT"); CHECK(c.scanRegistered(oldFolder,&f).newRecords==2);
  CHECK(f.add("COMERCIAIS","COMERCIAL",root/"com",e));
  CHECK(c.scanRegistered(*f.byCode("COMERCIAIS"),&f).newRecords==1);
  txt::PlannedBlock m{"MAPA|2026-11-30|12:25","2026-11-30",745,"MAPA","VHT C001 VHT","","MAPA.txt",false};
  auto before=resolve(m,c,j,nullptr,&f); CHECK(before.pending==0);
  CHECK(before.tokens[0].recordId!=before.tokens[2].recordId);
  txt::ReadResult plan;plan.blocks.push_back(m);
  auto original=staging::prepare(plan,c,j,&f,true);CHECK(original.ready());
  const auto oldBlock=original.timeline.blocks().front();
  CHECK(f.remove(oldFolder.id,e)); CHECK(f.add("VHT","VINHETA",root/"geral",e));
  CHECK(f.add("VP","VINHETA",root/"pontes",e));
  CHECK(c.scanRegistered(*f.byCode("VHT"),&f).newRecords==2);
  CHECK(c.scanRegistered(*f.byCode("VP"),&f).newRecords==2);
  fs::remove_all(root/"old");
  CHECK(j.save(root/"journal.txt",e)); SelectionJournal reopened;CHECK(reopened.load(root/"journal.txt",e));
  auto after=resolve(m,c,reopened,nullptr,&f); CHECK(after.pending==0); CHECK(!reopened.changed());
  for(auto i:{0,2}){
   CHECK(after.tokens[i].filename==before.tokens[i].filename);
   CHECK(c.byId(after.tokens[i].recordId)->folderId==f.byCode("VHT")->id);
   CHECK(after.tokens[i].recordId!=before.tokens[i].recordId);
  }
  CHECK(after.tokens[1].recordId==before.tokens[1].recordId);
  CHECK(after.tokens[1].path==before.tokens[1].path);
  auto direct=m;direct.codes=before.tokens[0].code;
  CHECK(resolve(direct,c,reopened,nullptr,&f).tokens[0].recordId==after.tokens[0].recordId);
  auto ready=staging::prepare(plan,c,reopened,&f,true);CHECK(ready.ready());CHECK(ready.unresolvedSlots.empty());
  const auto fixedBlock=ready.timeline.blocks().front();
  CHECK(fixedBlock.items[0].type==ItemType::Vinheta);CHECK(fixedBlock.items[1].type==ItemType::Commercial);
  CHECK(fixedBlock.items[2].type==ItemType::Vinheta);
  // Existing saved MAPA with old paths: replace only the verified jingles.
  Timeline t;CHECK(t.addBlock(oldBlock));Timeline::SourceBaselines baselines;
  for(const auto& i:oldBlock.items)baselines[oldBlock.id].push_back(Timeline::sourceSignature(i));
  auto aliases=staging::verifiedVinhetaAliases(c,f);CHECK(aliases.size()==2);
  CHECK(t.repairStoppedVinhetas(aliases,m.date,700,{oldBlock.id},baselines)==0);
  CHECK(t.repairStoppedVinhetas(aliases,m.date,700,{},baselines)==2);
  CHECK(t.blocks().front().items[0].path==fixedBlock.items[0].path);
  CHECK(t.blocks().front().items[2].path==fixedBlock.items[2].path);
  CHECK(t.blocks().front().items[1].path==oldBlock.items[1].path);
  CHECK(t.blocks().front().items[0].id==oldBlock.items[0].id);
  CHECK(baselines[oldBlock.id][0]==Timeline::sourceSignature(t.blocks().front().items[0]));
  // Existing pending placeholders: re-resolve via standard TXT synchronization.
  Timeline pending;auto placeholder=oldBlock;
  for(auto i:{0,2}){auto& item=placeholder.items[i];item.code="VHT";item.title="ITEM PENDENTE - NAO EXECUTAR";item.path.clear();item.type=ItemType::Other;item.durationSeconds=0;}
  CHECK(pending.addBlock(placeholder)); Timeline::SyncReport report;
  CHECK(pending.synchronizeSources({fixedBlock},m.date,{},report));
  CHECK(pending.blocks().front().items[0].path==fixedBlock.items[0].path);
  CHECK(pending.blocks().front().items[2].path==fixedBlock.items[2].path);
  CHECK(pending.blocks().front().items[1].path==oldBlock.items[1].path);
  // A different or missing file in VHT must not be replaced by a copy in VP.
  fs::remove(root/"geral"/before.tokens[0].filename);
  CHECK(!resolve(m,c,reopened,nullptr,&f).tokens[0].ok());
  std::ofstream(root/"geral"/before.tokens[0].filename)<<"wrong audio";
  CHECK(staging::prepare(plan,c,reopened,&f,true).unresolvedSlots.at(m.id).contains(0));
  fs::remove_all(root);std::cout<<"REV6.12.7: MAPA VHT abertura/saida, codigo antigo, rodizio, reparo persistido, pendentes, VP e assinatura OK\n";return 0;
 }catch(const std::exception& x){std::cerr<<x.what()<<'\n';fs::remove_all(root);return 1;}
}
