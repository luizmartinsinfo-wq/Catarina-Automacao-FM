#include "audio_catalog.hpp"
#include "hora_certa.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <chrono>
#include <set>
namespace fs=std::filesystem;
using namespace catarina;
static int checks=0;
static void ck(bool ok,const char* why){++checks;if(!ok)throw std::runtime_error(why);}
static void write(const fs::path& f,const std::string& text){fs::create_directories(f.parent_path());std::ofstream o(f,std::ios::binary);o<<text;}
int main(){auto root=fs::temp_directory_path()/("catarina102_"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
 try{
  catalog::FolderRegistry reg;catalog::Catalog cat;std::string err;
  for(int i=0;i<5;++i)write(root/"especiais"/("v"+std::to_string(i)+".wav"),"clip"+std::to_string(i));
  ck(reg.add("VHTESP","VINHETA",root/"especiais",err),"pasta especiais");
  ck(cat.scanRegistered(*reg.byCode("VHTESP"),&reg).newRecords==5,"5 arquivos");
  std::set<std::string> dom,sab;
  int i=0;for(const auto& r:cat.records()){auto code=i++<3?"VHTDOM":"VHTSAB";ck(cat.changeCode(r.id,code,err),"codigo compartilhado");(std::string(code)=="VHTDOM"?dom:sab).insert(r.id);}
  ck(cat.save(root/"catalog.txt",err),"salvar");catalog::Catalog loaded;ck(loaded.load(root/"catalog.txt",err),"reabrir grupo");
  ck(loaded.byCode("VHTDOM").size()==3&&loaded.byCode("VHTSAB").size()==2,"subgrupos intactos");
  catalog::SelectionJournal journal;std::string prev;std::vector<std::string> chosen;
  for(int j=0;j<30;++j){txt::PlannedBlock b;b.id="B"+std::to_string(j);b.source="GRADE";b.codes="VHTDOM VHTSAB VHTESP";
   auto r=catalog::resolve(b,loaded,journal,nullptr,&reg);ck(r.pending==0&&r.tokens.size()==3,"resolver grupos e pasta");
   ck(dom.count(r.tokens[0].recordId)&&sab.count(r.tokens[1].recordId),"sorteio restrito");ck(prev!=r.tokens[0].recordId,"sem repeticao consecutiva");prev=r.tokens[0].recordId;chosen.push_back(prev);}
  ck(journal.save(root/"pins.txt",err),"salvar sorteio");catalog::SelectionJournal again;ck(again.load(root/"pins.txt",err),"reabrir sorteio");
  for(int j=0;j<30;++j){txt::PlannedBlock b;b.id="B"+std::to_string(j);b.source="GRADE";b.codes="VHTDOM VHTSAB VHTESP";auto r=catalog::resolve(b,loaded,again,nullptr,&reg);ck(r.pending==0&&r.tokens[0].recordId==chosen[j],"fixacao preservada");}
  ck(loaded.changeCode(*dom.begin(),"1",err),"codigo de um digito");ck(loaded.changeCode(*std::next(dom.begin()),"1",err),"grupo numerico");ck(catalog::Catalog::validCode("9DAD","MUSICA")&&catalog::Catalog::validCode("87","VINHETA"),"codigo iniciado com numero");
  ck(!catalog::Catalog::validCode("C087","VINHETA"),"reserva comercial preservada");
  ck(loaded.save(root/"catalog.txt",err),"salvar numerico");catalog::Catalog num;ck(num.load(root/"catalog.txt",err)&&num.byCode("1").size()==2,"recarregar numerico");
  txt::PlannedBlock b;b.id="NUM";b.source="GRADE";b.codes="1 1";auto r=catalog::resolve(b,num,again,nullptr,&reg);ck(r.pending==0&&r.tokens[0].recordId!=r.tokens[1].recordId,"sorteio numerico");
  write(root/"hora"/"h14.wav","hour");write(root/"hora"/"m35.mp3","minute");write(root/"hora"/"H00.wav","midnight");write(root/"hora"/"M00.wav","point");
  ck(reg.add("87","HORA_CERTA",root/"hora",err),"comando numerico personalizado");
  ck(hora_certa::isCommand("87",reg),"categoria define comando");auto h=hora_certa::resolve(reg,"87",14,35,"","");ck(h.ok&&h.clips.size()==2&&h.clips[0].stem()=="h14","hora abreviada");
  ck(hora_certa::resolve(reg,"87",0,0,"","").ok,"H00 M00");
  auto candidates=hora_certa::forecastCandidates(reg,"87",14,35);ck(candidates.size()==1&&candidates[0].clips==h.clips,"previsao coincide");
  write(root/"hora"/"HORA_14.mp3","old hour");h=hora_certa::resolve(reg,"87",14,35,"","");ck(h.ok&&h.clips[0].stem()=="HORA_14"&&h.clips[1].stem()=="m35","padrao antigo prioritario misto");
  ck(!hora_certa::resolve(reg,"87",14,36,"","").ok,"minuto ausente nao anuncia errado");
  b.id="HC";b.codes="87";r=catalog::resolve(b,num,again,nullptr,&reg);ck(r.tokens[0].status=="COMANDO_HORA_CERTA","comando na grade");b.source="MAPA";ck(catalog::resolve(b,num,again,nullptr,&reg).tokens[0].status=="COMANDO_HORA_CERTA","comando no mapa");
  fs::remove_all(root);std::cout<<"RELEASE102_OK "<<checks<<" verificacoes\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<"\n";fs::remove_all(root);return 1;}}
