#include "timeline.hpp"
#include "playlist_forecast.hpp"
#include "legacy_txt_plan.hpp"
#include "audio_catalog.hpp"
#include <filesystem>
#include <fstream>
#include <cstdlib>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <vector>
using namespace catarina;
static void chk(bool ok, const char* what) {if(!ok){std::cerr<<"R21Z15 FALHOU: "<<what<<"\n";std::exit(1);}}
static Block block(const char* id, int minute, const std::vector<std::string>& names) {
 Block b;b.id=id;b.date="2026-11-22";b.minuteOfDay=minute;b.type=BlockType::Musical;
 for(size_t i=0;i<names.size();++i){
  Item item;item.id=b.id+"#"+std::to_string(i);item.code=names[i];item.title=names[i]+".mp3";
  item.path="C:/AUDIOS/"+names[i]+".mp3";item.type=ItemType::Music;item.durationSeconds=100;
  b.items.push_back(std::move(item));
 }
 return b;
}
static void markPending(Item& i, const std::string& token){i.code=token;i.title="ITEM PENDENTE - NAO EXECUTAR";i.path.clear();i.type=ItemType::Other;i.durationSeconds=0;}
int main(){
 // Linha real das 12h25 do TXT de 22/11/2026, lida pelo parser oficial.
 // Um teste sintético que monta blocos diretamente não prova o parser.
 {
   namespace fs=std::filesystem;
   const auto dir=fs::temp_directory_path()/"catarina_sync_r21z15_grade_txt_exato";
   fs::create_directories(dir);
   {
     std::ofstream out(dir/"22-11-2026.txt",std::ios::binary);
     out << "12:25 CA_TA_RI_NA_FM, GUSTTAVO LIMA - retrovisor, DE TUDO UM POUCO - SOLTA O DOM, "
            "MARÍLIA MENDONÇA - supera (ao vivo), CA_TA_RI_NA_FM, MARÍLIA MENDONÇA - minha herança, "
            "CATARINA_FM_VOCE TA LIGADO, DIEGO E ARNALDO - vai ter rodeio normal (Part. Countrybeat), "
            "VOCE NESSA SINTONIA, CHITÃOZINHO E XORORÓ - apaixonado (Part. Sami Rico), "
            "SINTONIZE E VEM COM A GENTE\n";
   }
   const auto read=txt::readWindow(dir,{},"2026-11-22",1);
   chk(read.errors.empty() && read.blocks.size()==1,"TXT oficial lido sem alterar modelo");
   chk(read.blocks[0].minuteOfDay==745,"horario 12h25 exato");
   catalog::Catalog empty;catalog::SelectionJournal selections;
   const auto tokens=catalog::resolve(read.blocks[0],empty,selections);
   chk(tokens.tokens.size()==11,"11 tokens separados, incluindo as duas vinhetas");
   chk(tokens.tokens[0].token==tokens.tokens[4].token,"duas ocorrencias do mesmo nome");
   chk(tokens.tokens[3].token.find("supera")!=std::string::npos,"Supera na quarta posicao");
   fs::remove_all(dir);
 }
 const auto live=block("GRADE|2026-11-22|705",705,{"ITEM_NO_AR"});
 const std::string id="GRADE|2026-11-22|745";
 const auto old=block(id.c_str(),745,{
  "GUSTTAVO LIMA - retrovisor", "DE TUDO UM POUCO - SOLTA O DOM", "DANILO E DAVI - eu não sou terapia (ao vivo)",
  "CA_TA_RI_NA_FM", "MARÍLIA MENDONÇA - minha herança", "CATARINA_FM_VOCE TA LIGADO",
  "DIEGO E ARNALDO - vai ter rodeio normal (Part. Countrybeat)","VOCE NESSA SINTONIA",
  "CHITÃOZINHO E XORORÓ - apaixonado (Part. Sami Rico)","SINTONIZE E VEM COM A GENTE"});
 const auto source=block(id.c_str(),745,{
  "CA_TA_RI_NA_FM","GUSTTAVO LIMA - retrovisor", "DE TUDO UM POUCO - SOLTA O DOM",
  "MARÍLIA MENDONÇA - supera (ao vivo)","CA_TA_RI_NA_FM", "MARÍLIA MENDONÇA - minha herança",
  "CATARINA_FM_VOCE TA LIGADO", "DIEGO E ARNALDO - vai ter rodeio normal (Part. Countrybeat)",
  "VOCE NESSA SINTONIA", "CHITÃOZINHO E XORORÓ - apaixonado (Part. Sami Rico)","SINTONIZE E VEM COM A GENTE"});
 Timeline t;chk(t.addBlock(live)&&t.addBlock(old),"inicializar grade");chk(t.startFromBeginning(),"NO AR");
 auto unresolved=source;
 markPending(unresolved.items[0],"CA_TA_RI_NA_FM");markPending(unresolved.items[4],"CA_TA_RI_NA_FM");
 std::map<std::string,std::set<std::size_t>> pending{{id,{0,4}}};
 Timeline::SourceBaselines baselines;for(auto& i:old.items)baselines[id].push_back(Timeline::sourceSignature(i));
 std::set<std::string> manual{id};Timeline::SyncReport report;
 chk(t.synchronizeSources({unresolved},"2026-11-22",manual,report,&baselines,&manual,false,&pending),"conferir com VHT duplicada pendente");
 chk(report.updatedBlocks==1,"o bloco das 12h25 deveria atualizar");
 const auto& actual=t.blocks().at(1).items;
 chk(actual.size()==11,"TXT solicitou 11 itens");
 for(size_t i=0;i<actual.size();++i)chk(actual[i].title==source.items[i].title,"todos os 11 itens na ordem exata do TXT");
 chk(actual[0].id!=actual[4].id,"duas ocorrencias da vinheta com IDs diferentes");
 chk(actual[0].path==actual[4].path,"mesma vinheta de origem confiavel deve ser tocada duas vezes");
 chk(t.current()->code=="ITEM_NO_AR","nao alterar musica no AR");
 // Restauracao pelo TXT deve usar a MESMA conciliacao, nao deixar
 // ambas as vinhetas pendentes ou inserir um segundo conjunto de musicas.
 Timeline restore;chk(restore.addBlock(live)&&restore.addBlock(old),"setup restaurar");
 chk(restore.startFromBeginning(),"NO AR restaurar");
 const auto resolvedForRestore=restore.reconcileKnownPending(unresolved,pending.at(id));
 std::string restoreError;
 chk(restore.restoreUnstartedBlock(resolvedForRestore,"2026-11-22",restoreError),"restauracao pelo TXT em bloco futuro");
 chk(restore.blocks().at(1).items.size()==11,"restaura apenas 11 itens");
 for(size_t i=0;i<source.items.size();++i)
     chk(restore.blocks().at(1).items[i].title==source.items[i].title,"restauracao com ordem completa");
 chk(restore.current()->code=="ITEM_NO_AR","NO AR preservado na restauracao");
 chk(!restore.restoreUnstartedBlock(live,"2026-11-22",restoreError),"restaurar bloco no ar deve recusar");
 const auto revision=t.revision();
 Timeline::SourceBaselines nextBaseline;for(const auto& i:actual)nextBaseline[id].push_back(Timeline::sourceSignature(i));
 chk(t.synchronizeSources({unresolved},"2026-11-22",manual,report,&nextBaseline,&manual,false,&pending),"releitura apos atualizar");
 chk(t.revision()==revision,"releitura sem duplicar");
 // Caso 2: nome novo AMBIGUO/INEXISTENTE nao impede as demais edicoes.
 Timeline missing;chk(missing.addBlock(live)&&missing.addBlock(old),"criar caso 2");chk(missing.startFromBeginning(),"NO AR caso 2");
 auto unknown=unresolved;markPending(unknown.items[3],"MARÍLIA MENDONÇA - supera (ao vivo)");pending[id].insert(3);
 chk(missing.synchronizeSources({unknown},"2026-11-22",manual,report,&baselines,&manual,false,&pending),"TXT com musica nova ainda nao localizada");
 chk(missing.blocks().at(1).items.size()==11,"um nome desconhecido nao suspende as outras 10 posicoes");
 chk(missing.blocks().at(1).items[3].title=="ITEM PENDENTE - NAO EXECUTAR","sem escolher audio errado");
 const auto forecast=forecast::project(missing,10000,{});
 chk(forecast.size()==11,"previsao disponivel para 11 itens futuros");
 chk(forecast[4].millisecondsFromNow==forecast[3].millisecondsFromNow,"pendente conta zero segundos");
 std::cout<<"R21Z15: PASSOU 12h25, vinheta repetida, substituicao, PENDENTE 0 e NO AR preservado\n";
}
