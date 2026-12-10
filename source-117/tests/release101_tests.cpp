#include "default_layout.hpp"
#include "direct_txt_plan.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <algorithm>
namespace fs=std::filesystem;
using namespace catarina;
static int checks=0;
static void check(bool b,const char* m){++checks;if(!b)throw std::runtime_error(m);}
static void write(const fs::path& p,const std::string& s){fs::create_directories(p.parent_path());std::ofstream f(p,std::ios::binary);f<<s;if(!f)throw std::runtime_error("write");}
int main(int argc,char** argv){
 const auto root=fs::temp_directory_path()/("catarina_release101_"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
 try{
  check(defaults::createDirectories(root),"cria pastas padrao");
  for(const auto& f:defaults::audioFolders)check(fs::is_directory(root/defaults::fromUtf8(f.name)),"audio dir exists");
  for(const auto* name:defaults::otherFolders)check(fs::is_directory(root/defaults::fromUtf8(name)),"other dir exists");
  write(root/"GRADES/DOM.txt","08:00 MUSIC, 9DAD, , AUSENTE,\n08:20 MUSIC\n");
  write(root/"MAPAS/Mapa06-12-2026.txt","08:00 C088-A, C087, C088,\n08:10 , ,\n08:30 C088-A\n");
  auto input=txt::readWindow(root/"GRADES",root/"MAPAS","2026-12-06",1);
  check(input.errors.empty()&&input.blocks.size()==5,"DOM abre; MapaData reconhecido; horarios vazios preservados");
  write(root/"GRADES/06-12-2026.txt","08:00 MUSIC, 9DAD, , AUSENTE,\n08:20 , ,\n08:30 MUSIC\n");
  input=txt::readWindow(root/"GRADES",root/"MAPAS","2026-12-06",1);
  check(input.errors.empty()&&input.blocks.size()==6,"TXT diario com virgulas extras nao rejeitado");
  check(std::any_of(input.blocks.begin(),input.blocks.end(),[](const auto& b){return b.source=="GRADE"&&b.minuteOfDay==500&&b.codes.empty();}),"bloco diario vazio mantido");
  fs::remove(root/"GRADES/06-12-2026.txt");
  catalog::FolderRegistry registry;catalog::Catalog catalog;std::string error;
  write(root/"custom-music"/"musica.mp3","musica valida");
  check(registry.add("MUSIC","MUSICA",root/"custom-music",error),"preserva cadastro personalizado");
  auto musicID=registry.byCode("MUSIC")->id;
  check(defaults::seedRegistry(root,registry,catalog),"seed de pastas ausentes");
  check(registry.byCode("MUSIC")->id==musicID,"cadastro personalizado nao substituido");
  check(registry.folders().size()==defaults::audioFolders.size(),"todos os codigos validos e sem duplicacao");
  check(!defaults::seedRegistry(root,registry,catalog),"reaplicar nao duplica");
  check(defaults::createDirectories(root)&&fs::exists(root/"GRADES/DOM.txt"),"reinstalar preserva TXT");
  write(root/"anos90"/"musica.mp3","audio 9DAD");
  check(registry.add("9DAD","MUSICA",root/"anos90",error),"codigo numerico");
  write(root/"COMERCIAIS/C088 - A.mp3","peca A");write(root/"COMERCIAIS/C088 - B.mp3","peca B");
  for(const auto& f:registry.folders())catalog.scanRegistered(f,&registry);
  check(catalog.byCode("C088").size()==2,"duas variantes comerciais");
  check(catalog.save(root/"db/catalog.txt",error)&&registry.save(root/"db/folders.txt",error),"salva cadastros");
  direct::Request req{root/"GRADES",root/"MAPAS",root/"db/catalog.txt",root/"db/folders.txt",root/"db/pins.txt","2026-12-06",1};
  auto ready=direct::prepare(req);
  check(ready.ready(),"carga inicial com codigo ausente");
  check(ready.prepared.missingCount==2,"C087 e AUSENTE sinalizados");
  const auto& b=ready.prepared.timeline.blocks();
  check(b[0].items.size()==3&&b[0].items[0].code=="C088"&&b[0].items[1].path.empty()&&b[0].items[2].code=="C088","alias + ausente preservados");
  check(b[0].items[0].path!=b[0].items[2].path,"alias e codigo base compartilham rodizio");
  check(b[2].items.empty(),"horario comercial sem audio preservado");
  req.allowPartialForSync=true;
  auto future=direct::prepare(req);
  check(future.ready()&&future.prepared.missingCount==2&&future.prepared.unresolvedSlots.empty(),"ausencias comuns nao bloqueiam blocos futuros");
  const auto fresh=root/"COMERCIAIS/C087 - Novo.mp3";write(fresh,"novo comercial");
  fs::last_write_time(fresh,fs::file_time_type::clock::now()-std::chrono::seconds(10));
  auto scan=catalog.scanRegistered(*registry.byCode("COMERCIAIS"),&registry,false,true);
  check(scan.newRecords==1,"indexacao incremental de novo audio");
  check(catalog.save(req.catalogFile,error),"persiste indexacao");
  const auto resolved=direct::prepare(req);
  check(resolved.ready()&&resolved.prepared.missingCount==1&&!resolved.prepared.timeline.blocks()[0].items[1].path.empty(),"novo C087 reconhecido sem editar TXT");
  write(root/"GRADES/06-12-2026.txt","08:00 \"titulo sem fim, VHT\n");
  input=txt::readWindow(root/"GRADES",root/"MAPAS","2026-12-06",1);
  check(input.errors.size()==1&&input.errors[0].find("linha 1, 08:00")!=std::string::npos,"erro real informa arquivo linha e horario");
  check(!direct::prepare(req).ready(),"erro real nao publica programacao insegura");
  if(argc==3){
   fs::copy_file(argv[1],root/"GRADES/06-12-2026.txt",fs::copy_options::overwrite_existing);
   fs::copy_file(argv[2],root/"MAPAS/06-12-2026.txt",fs::copy_options::overwrite_existing);
   auto real=txt::readWindow(root/"GRADES",root/"MAPAS","2026-12-06",1);
   check(real.errors.empty(),"TXT reais sem rejeicao de virgulas");
   const auto grade=std::count_if(real.blocks.begin(),real.blocks.end(),[](const auto& b){return b.source=="GRADE";});
   check(grade==65&&real.blocks.size()-grade==53,"TXT reais 65 GRADE / 53 MAPA");
   std::cout<<"TXT reais: "<<grade<<" GRADE + "<<real.blocks.size()-grade<<" MAPA\n";
  }
  fs::remove_all(root);std::cout<<"RELEASE_1_0_1_OK "<<checks<<" verificacoes\n";return 0;
 }catch(const std::exception& e){std::cerr<<"RELEASE_1_0_1_FAIL "<<e.what()<<"\n";fs::remove_all(root);return 1;}
}
