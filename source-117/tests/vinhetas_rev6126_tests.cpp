#include "audio_catalog.hpp"
#include "plan_staging.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace catarina; using namespace catarina::catalog;
#define CHECK(x) do {if(!(x)) throw std::runtime_error(std::to_string(__LINE__)+": " #x);}while(false)
int main(){namespace fs=std::filesystem;const auto root=fs::temp_directory_path()/"cat_rev6126_orphan";fs::remove_all(root);
try{
for(auto name:{"old","geral","pontes"})fs::create_directories(root/name);
std::ofstream(root/"old"/"vinheta.mp3")<<"same audio";
fs::copy_file(root/"old"/"vinheta.mp3",root/"geral"/"vinheta.mp3");
fs::copy_file(root/"old"/"vinheta.mp3",root/"pontes"/"vinheta.mp3");
FolderRegistry f; Catalog c; SelectionJournal j;std::string e;
CHECK(f.add("VHT","VINHETA",root/"old",e));const auto oldFolder=*f.byCode("VHT");
CHECK(c.scanRegistered(oldFolder,&f).newRecords==1);const auto old=c.records().front();
txt::PlannedBlock b{"GRADE|2026-11-30|11:30","2026-11-30",690,"GRADE","VHT,"+old.code,"","SEGUNDA.txt",false};
CHECK(resolve(b,c,j,nullptr,&f).pending==0);
CHECK(f.remove(oldFolder.id,e));CHECK(f.add("VHT","VINHETA",root/"geral",e));CHECK(f.add("VP","VINHETA",root/"pontes",e));
CHECK(c.scanRegistered(*f.byCode("VHT"),&f).newRecords==1);CHECK(c.scanRegistered(*f.byCode("VP"),&f).newRecords==1);
const auto dest=*c.byFolder(f.byCode("VHT")->id).front();CHECK(dest.id!=old.id && dest.code!=old.code);
fs::remove_all(root/"old");CHECK(j.save(root/"journal.txt",e));SelectionJournal reopened;CHECK(reopened.load(root/"journal.txt",e));
CHECK(c.save(root/"catalog.txt",e));CHECK(f.save(root/"folders.txt",e));Catalog loaded;FolderRegistry reg;CHECK(loaded.load(root/"catalog.txt",e));CHECK(reg.load(root/"folders.txt",e));
const auto repaired=resolve(b,loaded,reopened,nullptr,&reg);CHECK(repaired.pending==0);CHECK(repaired.tokens[0].recordId==dest.id);CHECK(repaired.tokens[1].recordId==dest.id);CHECK(!reopened.changed());
auto fresh=b;fresh.id="GRADE|2026-11-30|12:00";fresh.codes="VHT";CHECK(resolve(fresh,loaded,reopened,nullptr,&reg).tokens[0].recordId==dest.id);
txt::ReadResult plan;plan.blocks.push_back(b);auto staged=staging::prepare(plan,loaded,reopened,&reg,true);CHECK(staged.ready());CHECK(staged.unresolvedSlots.empty());CHECK(staged.timeline.blocks()[0].items[0].path==dest.path);
auto aliases=staging::verifiedVinhetaAliases(loaded,reg);CHECK(aliases.size()==1);
Timeline t;Block past{"GRADE|2026-11-30|08:00","2026-11-30",480,BlockType::Musical,"GRADE",{{"past",old.code,old.filename,old.path,ItemType::Vinheta,7}},false};
Block future=past;future.id=b.id;future.minuteOfDay=690;future.items[0].id="future";future.items.push_back({"manual","MUSIC123456","manual","manual.mp3",ItemType::Music,120});
Block sealed=future;sealed.id="GRADE|2026-11-30|12:00";sealed.minuteOfDay=720;sealed.items.resize(1);sealed.items[0].id="sealed";
CHECK(t.addBlock(past));CHECK(t.addBlock(future));CHECK(t.addBlock(sealed));Timeline::SourceBaselines base{{future.id,{Timeline::sourceSignature(future.items[0])}}};
CHECK(t.repairStoppedVinhetas(aliases,"2026-11-30",660,{sealed.id},base)==1);CHECK(t.blocks()[0].items[0].path==old.path);CHECK(t.blocks()[1].items[0].path==dest.path);CHECK(t.blocks()[1].items[0].id=="future");CHECK(t.blocks()[1].items[0].durationSeconds==7);CHECK(t.blocks()[1].items[1].id=="manual");CHECK(t.blocks()[2].items[0].path==old.path);CHECK(base.at(future.id)[0]==Timeline::sourceSignature(t.blocks()[1].items[0]));CHECK(t.repairStoppedVinhetas(aliases,"2026-11-30",660,{sealed.id},base)==0);CHECK(t.startAt("2026-11-30",660));CHECK(t.repairStoppedVinhetas(aliases,"2026-11-30",660,{},base)==0);
std::ofstream(root/"geral"/"vinheta.mp3",std::ios::app)<<"modified";CHECK(staging::verifiedVinhetaAliases(loaded,reg).empty());CHECK(staging::prepare(plan,loaded,reopened,&reg,true).unresolvedSlots.at(b.id).contains(0));
fs::remove(root/"geral"/"vinheta.mp3");CHECK(resolve(b,loaded,reopened,nullptr,&reg).pending==2);CHECK(staging::verifiedVinhetaAliases(loaded,reg).empty());
fs::remove_all(root);std::cout<<"REV6.12.6: novo ID VHT, codigo antigo, journal, staging, playlist persistida, historico, VP separado, assinatura alterada e destino ausente OK\n";return 0;
}catch(const std::exception& x){std::cerr<<x.what()<<'\n';fs::remove_all(root);return 1;}}
