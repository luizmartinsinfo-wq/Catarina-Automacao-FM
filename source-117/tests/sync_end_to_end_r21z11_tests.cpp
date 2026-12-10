#include "direct_txt_plan.hpp"
#include "registered_folders.hpp"
#include "timeline.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <chrono>
#include <cstdlib>
#include <set>
#include <algorithm>
namespace fs=std::filesystem;
using namespace catarina;
static void require(bool b,const std::string& why){if(!b){std::cerr<<"R21Z11 END TO END FAILED: "<<why<<"\n";std::exit(1);}}
static void write(const fs::path& p,const std::string& data){fs::create_directories(p.parent_path());std::ofstream f(p,std::ios::binary|std::ios::trunc);f<<data;require(bool(f),"write "+p.string());}
int main(){
 const fs::path root=fs::temp_directory_path()/("catarina_2026_real_end2end_"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
 try {
  write(root/"audios/music/ANA CASTELA - meu erro.mp3","Ana fake");
  write(root/"audios/music/MUSICA NOVA - do TXT.mp3","Nova fake");
  write(root/"audios/music/EDSON E HUDSON - love of my life.mp3","Edson fake");
  write(root/"audios/vht/VHT RADIO.mp3","vinheta repetida");
  write(root/"audios/ads/C001 comercial.mp3","comercial");
  write(root/"GRADE/22-11-2026.txt","10:00 VHT RADIO, ANA CASTELA - meu erro, VHT RADIO, EDSON E HUDSON - love of my life\n");
  write(root/"MAPA/DOMINGO.txt","10:40 C001\n");
  catalog::Catalog catalog; catalog::FolderRegistry registry;std::string err;
  require(registry.add("M","MUSICA",root/"audios/music",err),"folder music");
  require(registry.add("V","VINHETA",root/"audios/vht",err),"folder vht");
  require(registry.add("COMERCIAIS","COMERCIAL",root/"audios/ads",err),"folder ads");
  for(const auto& f:registry.folders())catalog.scanRegistered(f,&registry);
  require(catalog.save(root/"data/cat.txt",err),"save cat");
  require(registry.save(root/"data/folder.txt",err),"save folders");
  direct::Request req{root/"GRADE",root/"MAPA",root/"data/cat.txt",root/"data/folder.txt",root/"data/pins.txt","2026-11-22",1};
  const auto initial=direct::prepare(req);require(initial.ready(),"initial request ready");
  Timeline timeline=initial.prepared.timeline;
  Timeline::SourceBaselines baseline;
  for(const auto& b:timeline.blocks()){
    auto& sig=baseline[b.id];for(const auto& i:b.items)sig.push_back(Timeline::sourceSignature(i));
  }
  const auto original=std::find_if(timeline.blocks().begin(),timeline.blocks().end(),[](const Block& b){return b.type==BlockType::Musical;});
  require(original!=timeline.blocks().end()&&original->items.size()==4,"original items");
  const auto origId=original->id;
  // A posteriori entrou outra pasta com mesmo titulo: VHT se torna AMBIGUO.
  write(root/"audios/vht_outra/VHT RADIO.mp3","vinheta duplicada em outra pasta");
  require(registry.add("VB","VINHETA",root/"audios/vht_outra",err),"2nd vht");
  for(const auto& f:registry.folders())catalog.scanRegistered(f,&registry);
  require(catalog.save(req.catalogFile,err)&&registry.save(req.foldersFile,err),"save duplicate");
  write(root/"GRADE/22-11-2026.txt","10:00 VHT RADIO, MUSICA NOVA - do TXT, VHT RADIO, EDSON E HUDSON - love of my life\n");
  req.allowPartialForSync=true;
  const auto changed=direct::prepare(req);
  require(changed.ready(),"changed ready with unresolved");
  require(changed.prepared.unresolvedSlots.contains(origId),"VHT ambiguous");
  const auto remote=std::find_if(changed.prepared.timeline.blocks().begin(),changed.prepared.timeline.blocks().end(),[&](const Block& b){return b.id==origId;});
  require(remote!=changed.prepared.timeline.blocks().end(),"remote found");
  const std::set<std::string> legacyFlags{origId};
  Timeline::SyncReport report;
  require(timeline.synchronizeSources({*remote},"2026-11-22",legacyFlags,report,&baseline,&legacyFlags,false,&changed.prepared.unresolvedSlots),"sync core");
  const auto now=std::find_if(timeline.blocks().begin(),timeline.blocks().end(),[&](const Block& b){return b.id==origId;});
  require(now!=timeline.blocks().end()&&now->items.size()==4,"item count preserved");
  require(now->items[1].title=="MUSICA NOVA - do TXT.mp3","new song must actually replace Ana");
  require(std::none_of(now->items.begin(),now->items.end(),[](const Item& i){return i.title=="ANA CASTELA - meu erro.mp3";}),"Ana must be gone");
  require(report.updatedBlocks==1,"one block genuinely changed");
  // Versoes anteriores deixaram extras com UID ~txt- no bloco. Somente
  // com autorizacao EXPLICITA, reconstruir bloco pela fonte do TXT sem
  // sacrificar a vinheta ambigua, mantendo o NO AR em outro bloco.
  Item incorrect=original->items[1];
  incorrect.id=origId+"#1~txt-exemplo";
  require(timeline.insertItem(origId,incorrect,now->items[2].id),"prepare historic duplicate");
  require(timeline.synchronizeSources({*remote},"2026-11-22",{},report,nullptr,nullptr,
                                      false,&changed.prepared.unresolvedSlots),"explicit repair old merge");
  const auto repaired=std::find_if(timeline.blocks().begin(),timeline.blocks().end(),
      [&](const Block& b){return b.id==origId;});
  require(repaired!=timeline.blocks().end()&&repaired->items.size()==4,"duplicate removed only after approval");
  require(repaired->items[1].title=="MUSICA NOVA - do TXT.mp3","source truly governs repaired slot");
  fs::remove_all(root);
  std::cout<<"R21Z11 END TO END: TXT diario -> nome exato -> dois VHTs ambiguos -> substituicao aplicada. OK\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<"\n";fs::remove_all(root);return 1;}
}
