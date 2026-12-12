#include "direct_txt_plan.hpp"
#include "registered_folders.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace fs=std::filesystem;
using namespace catarina;
static int checks=0;
static void check(bool ok,const char* label){++checks;if(!ok)throw std::runtime_error(label);}
static void write(const fs::path& p,const std::string& content){
    fs::create_directories(p.parent_path());
    std::ofstream f(p,std::ios::binary|std::ios::trunc);f<<content;
    if(!f)throw std::runtime_error("falha ao criar arquivo de teste");
}
int main(){
 const fs::path root=fs::temp_directory_path()/(
   "catarina_direct_v09_"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
 try {
   write(root/"audios/musicas/a.mp3","audio MUSICA v09");
   write(root/"audios/vinhetas/abertura.mp3","audio VINHETA v09");
   write(root/"audios/vinhetas_b/curta.mp3","audio V curta v09");
   write(root/"audios/comerciais/C001 - anunciante.mp3","audio C001 v09");
   write(root/"grade/SEGUNDA.txt","08:00 VHT MUSIC V\n");
   write(root/"mapa/SEGUNDA.txt","08:00 C001\n");
   write(root/"grade/TERCA.txt","00:00 MUSIC\n");
   write(root/"mapa/TERCA.txt","00:00 C001\n");
   catalog::FolderRegistry folders;
   catalog::Catalog catalog;
   std::string error;
   check(folders.add("MUSIC","MUSICA",root/"audios/musicas",error),"pasta MUSIC");
   check(folders.add("VHT","VINHETA",root/"audios/vinhetas",error),"pasta VHT");
   check(folders.add("V","VINHETA",root/"audios/vinhetas_b",error),"pasta V");
   check(folders.add("COMERCIAIS","COMERCIAL",root/"audios/comerciais",error),"pasta COMERCIAIS");
   for(const auto& f:folders.folders()) catalog.scanRegistered(f,&folders);
   {
       const catalog::ResolutionIndex index(catalog);
       for(const auto& record:catalog.records()){
           check(index.byId(record.id)==catalog.byId(record.id),"indice conserva ID exato");
           check(index.byCode(record.code)==catalog.byCode(record.code),"indice conserva ordem de codigos");
       }
       check(index.byName("ABERTURA").size()==1,"nome sem extensao e caixa");
       check(index.byName("abertura.mp3").size()==1,"nome com extensao");
       check(index.byName("AUSENTE").empty(),"nome ausente permanece ausente");
       const auto planned=txt::readWindow(root/"grade",root/"mapa","2026-11-16",2);
       catalog::SelectionJournal baseline,indexed;
       catalog::PoolCache oldPool,newPool;
       for(const auto& block:planned.blocks){
           const auto slow=catalog::resolve(block,catalog,baseline,&oldPool,&folders);
           const auto fast=catalog::resolve(block,catalog,indexed,&newPool,&folders,nullptr,&index);
           check(slow.tokens.size()==fast.tokens.size(),"mesma quantidade de comandos");
           for(std::size_t i=0;i<slow.tokens.size();++i){
               const auto& a=slow.tokens[i];const auto& b=fast.tokens[i];
               check(a.recordId==b.recordId&&a.status==b.status&&a.path==b.path&&a.code==b.code,"mesma resolucao e rodizio");
           }
       }
   }
   check(folders.save(root/"database/folders.txt",error),"salvar pastas");
   check(catalog.save(root/"database/catalog.txt",error),"salvar acervo");
   direct::Request request{root/"grade",root/"mapa",root/"database/catalog.txt",
                           root/"database/folders.txt",root/"database/fixed.txt","2026-11-16",2};
   const auto first=direct::prepare(request);
   check(first.ready(),"carga direta valida 48h completas");
   check(first.prepared.blockCount==4 && first.prepared.itemCount==6,"4 blocos e 6 audios");
   check(first.prepared.timeline.blocks().at(0).type==BlockType::Commercial,"MAPA precede GRADE");
   check(first.prepared.timeline.blocks().at(1).items.at(0).type==ItemType::Vinheta,"VHT resolvido por pasta");
   check(first.prepared.timeline.blocks().at(1).items.at(2).type==ItemType::Vinheta,"V resolvido por pasta");
   check(first.prepared.timeline.blocks().at(2).date=="2026-11-17","vira meia-noite corretamente");
   check(first.selections.changed(),"sorteio preparado sem gravar");
   check(!fs::exists(request.selectionsFile),"build nao persiste selecoes automaticamente");
   check(first.selections.save(request.selectionsFile,error),"grava selecoes apos aprovacao simulada");
   const auto again=direct::prepare(request);
   check(again.ready(),"segunda montagem valida");
   check(again.prepared.timeline.blocks()[1].items[0].path==first.prepared.timeline.blocks()[1].items[0].path,"sorteio fixo apos reabrir");
   check(!again.selections.changed(),"nao sorteia novamente");
   check(!fs::exists(root/"database/playlist_operacional.json"),"preparo nao cria playlist nem altera AR");
   auto original=request;
   original.gradeFolder=root/"grade_inexistente";
   check(!direct::prepare(original).ready(),"GRADE ausente bloqueia carga parcial");
   original=request;original.mapaFolder.clear();
   check(!direct::prepare(original).ready(),"MAPA obrigatorio");
   original=request;original.catalogFile=root/"database/missing.txt";
   check(!direct::prepare(original).ready(),"catalogo ausente bloqueia");
   original=request;original.foldersFile=root/"database/missing.txt";
   check(!direct::prepare(original).ready(),"pastas ausentes bloqueia");
   original=request;original.days=8;
   check(!direct::prepare(original).ready(),"periodo invalido bloqueia");
   original=request;original.mapaFolder=root/"mapa_sem_blocos";
   fs::create_directories(original.mapaFolder);
   check(!direct::prepare(original).ready(),"MAPA sem blocos bloqueia carga inicial");
   original.allowPartialForSync=true;
   const auto gradeOnly=direct::prepare(original);
   check(gradeOnly.ready() && gradeOnly.prepared.blockCount==2,"sincronizar GRADE sem MAPA");
   write(root/"mapa/SEGUNDA.txt","08:00 C999\n");
   const auto absent=direct::prepare(request);
   check(absent.ready() && absent.prepared.missingCount==1,
       "comercial inexistente aparece como audio ausente em vez de abortar a playlist");
   check(absent.prepared.timeline.blocks()[0].items[0].code=="C999" &&
         absent.prepared.timeline.blocks()[0].items[0].path.empty(),
       "codigo C999 permanece na posicao e nao toca arquivo aleatorio");
   write(root/"mapa/SEGUNDA.txt","!08:00 C001\n");
   const auto hardPlan=direct::prepare(request);
   check(hardPlan.ready() && hardPlan.prepared.timeline.blocks()[0].hardStart,
         "horario rigido do MAPA foi interpretado e preservado");
   write(root/"mapa/SEGUNDA.txt","08:00 C001\n");
   write(root/"grade/SEGUNDA.txt","08:00 +HC MUSIC\n");
   check(!direct::prepare(request).ready(),"comando dinamico nao suportado bloqueia");
   write(root/"grade/SEGUNDA.txt","08:00 VHT MUSIC V\n");
   write(root/"audios/comerciais/C001 - anunciante.mp3","conteudo substituido depois do cadastro");
   check(!direct::prepare(request).ready(),"comercial alterado nao entra silenciosamente");
   fs::remove_all(root);
   std::cout<<"DIRECT_TXT_V09_OK "<<checks<<" verificacoes\n";
 }catch(const std::exception& e){
   std::cerr<<"DIRECT_TXT_V09_FAIL "<<e.what()<<'\n';fs::remove_all(root);return 1;
 }
}
