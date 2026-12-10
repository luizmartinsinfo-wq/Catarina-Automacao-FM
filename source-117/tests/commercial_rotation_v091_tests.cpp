#include "audio_catalog.hpp"
#include "plan_staging.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs=std::filesystem;
using namespace catarina;
using namespace catarina::catalog;

static void write(const fs::path& p,const std::string& bytes){
    fs::create_directories(p.parent_path());
    std::ofstream out(p,std::ios::binary|std::ios::trunc);out<<bytes;
    if(!out)throw std::runtime_error("falha ao criar audio de teste");
}
static txt::PlannedBlock at(int index,const std::string& code="C001"){
    txt::PlannedBlock b;
    b.source="MAPA";
    b.date=(index<6)?"2026-11-16":"2026-11-17";
    b.minuteOfDay=(index<6 ? 0 : 30)+(index%6)*15;
    b.id="MAPA|"+b.date+"|"+std::to_string(b.minuteOfDay);
    b.codes=code;
    return b;
}
int main(){
    int checks=0;
    const auto ok=[&](bool value,const std::string& message){
        ++checks;if(!value)throw std::runtime_error("RODIZIO_V091: "+message);
    };
    const auto dir=fs::temp_directory_path()/"catarina_rodizio_v091_tests";
    fs::remove_all(dir);
    try{
        const auto folder=dir/"COMERCIAIS";
        write(folder/"C001 - spot 01.mp3","c001 audio A");
        write(folder/"C001 - spot 02.mp3","c001 audio B");
        write(folder/"C001 - spot 03.mp3","c001 audio C");
        write(folder/"C002 - unico.mp3","c002 audio unico");
        write(folder/"C003 - versao 1.mp3","c003 A");
        write(folder/"C003 - versao 2.mp3","c003 B");
        write(folder/"AUDIO SEM CODIGO.mp3","nao cadastra");
        FolderRegistry folders;
        Catalog catalog;
        std::string err;
        ok(folders.add("COMERCIAIS","COMERCIAL",folder,err),"cadastrar pasta comercial explicitamente");
        const auto scan=catalog.scanRegistered(folders.folders().front(),&folders);
        ok(scan.newRecords==7&&scan.uncatalogued==0,"sete audios, inclusive sem prefixo");
        ok(catalog.byCode("C001").size()==3,"C001 aceita tres arquivos distintos");
        ok(catalog.byCode("C002").size()==1,"C002 aceita apenas um arquivo");
        ok(catalog.byCode("C003").size()==2,"C003 aceita dois arquivos");
        ok(catalog.save(dir/"catalog.txt",err),"salva cadastro com codigos repetidos");
        Catalog restored;
        ok(restored.load(dir/"catalog.txt",err),"le cadastro com C001 repetido e nomes diferentes");
        ok(restored.byCode("C001").size()==3,"3 comerciais no grupo apos reabrir");
        const auto repeat=restored.scanRegistered(folders.folders().front(),&folders);
        ok(repeat.newRecords==0&&restored.byCode("C001").size()==3,"reindexar nao duplica comerciais");
        SelectionJournal journal;
        std::vector<std::string> choices;
        for(int i=0;i<6;++i){
            const auto result=resolve(at(i),restored,journal,nullptr,&folders);
            ok(result.pending==0&&result.tokens.size()==1,"ocorrencia comercial resolvida");
            choices.push_back(result.tokens.front().recordId);
            ok(result.tokens.front().code=="C001","item real do grupo correto");
        }
        ok(std::set<std::string>(choices.begin(),choices.begin()+3).size()==3,
           "primeira rodada usa os tres antes de repetir");
        ok(std::set<std::string>(choices.begin()+3,choices.end()).size()==3,
           "segunda rodada usa os tres antes de repetir");
        ok(choices[0]==choices[3]&&choices[1]==choices[4]&&choices[2]==choices[5],
           "ordem constante em rodadas completas");
        const auto isolated1=resolve(at(10,"C002"),restored,journal,nullptr,&folders);
        const auto isolated2=resolve(at(11,"C002"),restored,journal,nullptr,&folders);
        ok(isolated1.pending==0&&isolated1.tokens[0].recordId==isolated2.tokens[0].recordId,
           "um comercial unico toca sempre ele");
        const auto separate1=resolve(at(12,"C003"),restored,journal,nullptr,&folders);
        const auto separate2=resolve(at(13,"C003"),restored,journal,nullptr,&folders);
        ok(separate1.pending==0&&separate2.pending==0&&separate1.tokens[0].recordId!=separate2.tokens[0].recordId,
           "rodizio C003 independente de C001 e C002");
        ok(journal.save(dir/"sorteios.txt",err),"persiste escolhas e cursor do rodizio");
        SelectionJournal reopened;
        ok(reopened.load(dir/"sorteios.txt",err),"reabre cursor do rodizio");
        for(int i=0;i<6;++i){
            const auto fixed=resolve(at(i),restored,reopened,nullptr,&folders);
            ok(fixed.pending==0 && fixed.tokens[0].recordId==choices[static_cast<std::size_t>(i)],
               "reconferencia nao troca audio ja fixado");
        }
        ok(!reopened.changed(),"conferencia de audio fixado nao muda registro");
        const auto afterRestart=resolve(at(6),restored,reopened,nullptr,&folders);
        ok(afterRestart.pending==0&&afterRestart.tokens[0].recordId==choices[0],
           "rodizio continua no dia seguinte e nova rodada");
        const auto secondAfter=resolve(at(7),restored,reopened,nullptr,&folders);
        ok(secondAfter.pending==0&&secondAfter.tokens[0].recordId==choices[1],
           "segunda ocorrencia apos reabrir segue a ordem correta");
        const auto oldPin=choices[0];
        const auto missing=restored.byId(oldPin);
        ok(missing!=nullptr,"localiza audio ja escolhido");
        const auto missingPath=missing->path;
        fs::remove(fs::path(std::u8string(reinterpret_cast<const char8_t*>(missingPath.data()),missingPath.size())));
        const auto pinned=resolve(at(0),restored,reopened,nullptr,&folders);
        ok(pinned.tokens[0].status=="FIXADO_AUSENTE", "audio escolhido que sumiu nao e substituido");
        ok(restored.byCode("C001").size()==3,"desaparecimento nao apaga cadastro");
        const auto newOccurrence=resolve(at(8),restored,reopened,nullptr,&folders);
        ok(newOccurrence.pending==0,"outros audios ainda podem ser escolhidos para novas insercoes");
        // Comando comercial jamais e disparado como musica fora do MAPA.
        auto wrongSource=at(15);wrongSource.source="GRADE";
        ok(resolve(wrongSource,restored,reopened,nullptr,&folders).tokens[0].status=="FONTE_INCOMPATIVEL",
           "C001 so toca em MAPA");
        // Staging faz carga real de um grupo grande sem bloquear por duplicata.
        write(fs::path(std::u8string(reinterpret_cast<const char8_t*>(missingPath.data()),missingPath.size())),"c001 audio A");
        txt::ReadResult plan;
        for(int i=0;i<6;++i)plan.blocks.push_back(at(i));
        SelectionJournal fresh;
        const auto prepared=staging::prepare(plan,restored,fresh,&folders);
        ok(prepared.ready()&&prepared.itemCount==6&&prepared.blockCount==6,
           "MAPA com seis ocorrencias de C001 monta a playlist inteira");
        std::set<std::string> physical;
        for(int i=0;i<3;++i)physical.insert(prepared.timeline.blocks()[i].items[0].path);
        ok(physical.size()==3,"playlist real contem as tres versoes distintas");
        // Novo comercial pode entrar no grupo depois sem renumerar os antigos.
        write(folder/"C001 - spot 04.mp3","c001 audio D");
        const auto updated=restored.scanRegistered(folders.folders().front(),&folders);
        ok(updated.newRecords==1&&restored.byCode("C001").size()==4,"novo audio entra no rodizio existente");
        const auto previouslyChosenPath=prepared.timeline.blocks()[0].items[0].path;
        const auto stillFixed=resolve(at(0),restored,fresh,nullptr,&folders);
        ok(stillFixed.tokens[0].path==previouslyChosenPath,
           "novo audio nao troca ocorrencias ja fixadas");
        std::cout<<"RODIZIO V0.9.1 OK: "<<checks<<" verificacoes.\n";
        fs::remove_all(dir);return 0;
    }catch(const std::exception& e){
        std::cerr<<e.what()<<'\n';fs::remove_all(dir);return 1;
    }
}
