#include "timeline.hpp"
#include "audio_catalog.hpp"
#include "registered_folders.hpp"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <set>
#include <string>
#include <vector>

using namespace catarina;
namespace fs=std::filesystem;
static void expect(bool condition,const std::string& what) {
    if(!condition)throw std::runtime_error(what);
}
static Block bloco() {
    Block b;
    b.id="GRADE|2026-11-22|10:00";
    b.date="2026-11-22";b.minuteOfDay=600;
    b.type=BlockType::Musical;
    b.items={
        {b.id+"#0","VHT-A","VHT-A.mp3","/acervo/VHT-A.mp3",ItemType::Vinheta,6},
        {b.id+"#1","ANA-ORIGINAL","ANA-ORIGINAL.mp3","/acervo/ANA-ORIGINAL.mp3",ItemType::Music,200},
        {b.id+"#2","VHT-B","VHT-B.mp3","/acervo/VHT-B.mp3",ItemType::Vinheta,10}
    };
    return b;
}
static bool has(const Block& block,const std::string& code){
    return std::any_of(block.items.begin(),block.items.end(),[&](const Item& a){return a.code==code;});
}
static std::vector<std::string> signature(const Block& block){
    std::vector<std::string> out;
    for(const auto& item:block.items)out.push_back(Timeline::sourceSignature(item));
    return out;
}
static void futureBlockWithAmbiguousNeighbors(){
    // Reproducao em 09:00; o bloco 10:00 ainda esta DISTANTE.
    Timeline t;
    Block onAir;
    onAir.id="GRADE|2026-11-22|09:00";
    onAir.date="2026-11-22";onAir.minuteOfDay=540;onAir.type=BlockType::Musical;
    onAir.items={{onAir.id+"#0","AR-09","AR-09.mp3","/acervo/AR-09.mp3",ItemType::Music,180}};
    const auto original=bloco();
    expect(t.addBlock(onAir)&&t.addBlock(original),"bloco futuro preparado");
    expect(t.startAt("2026-11-22",540),"09:00 iniciou");
    auto source=original;
    source.items[1].code="ANA-TXT-NOVA";
    source.items[1].title="ANA-TXT-NOVA.mp3";
    source.items[1].path="/acervo/ANA-TXT-NOVA.mp3";
    for(const int i:{0,2}){
        source.items[i].code="__PENDENTE_TXT__";
        source.items[i].title="VINHETA AMBIGUA";
        source.items[i].path.clear();
        source.items[i].type=ItemType::Other;
    }
    const std::map<std::string,std::set<std::size_t>> pending{{original.id,{0,2}}};
    Timeline::SyncReport report;
    expect(t.synchronizeSources({source},"2026-11-22",{},report,nullptr,nullptr,false,&pending),
           "troca de musica no bloco futuro apesar das vinhetas ambiguas");
    expect(report.updatedBlocks==1 && report.preservedPendingItems==2,
           "substituir somente posicao resolvida");
    expect(has(t.blocks()[1],"ANA-TXT-NOVA")&&!has(t.blocks()[1],"ANA-ORIGINAL"),
           "Ana substituida enquanto 10:00 ainda e futuro");
    expect(has(t.blocks()[1],"VHT-A")&&has(t.blocks()[1],"VHT-B"),
           "pendencias nao removeram vinhetas existentes");
    expect(t.current()->code=="AR-09","reproducao da 09:00 permanece");
    // O operador inclui um audio ANTES da vinheta ambigua. O UID da vinheta
    // nao muda, portanto nao se pode bloquear o bloco por indices diferentes.
    Timeline withManual;
    expect(withManual.addBlock(onAir)&&withManual.addBlock(original),"manual setup");
    expect(withManual.startAt("2026-11-22",540),"manual start");
    Item local{"man-1","OPERADOR-B","OPERADOR-B.mp3","/acervo/OPERADOR-B.mp3",ItemType::Music,180};
    expect(withManual.insertItem(original.id,local,original.items[0].id,InsertSide::Before),
           "insercao local antes de vinheta");
    Timeline::SourceBaselines base{{original.id,signature(original)}};
    const std::set<std::string> manual{original.id};
    Timeline::SyncReport mixed;
    expect(withManual.synchronizeSources({source},"2026-11-22",manual,mixed,
        &base,&manual,false,&pending),"mesclagem com indice de pendencia deslocado");
    expect(mixed.mergedTxtItems==1 && has(withManual.blocks()[1],"OPERADOR-B") &&
           has(withManual.blocks()[1],"ANA-TXT-NOVA"),
           "manter audio local e importar Ana nova apesar dos vizinhos ambiguos");
}
static void partialAlreadyPlaying(){
    Timeline t;
    auto original=bloco();
    expect(t.addBlock(original),"inserir bloco 10:00");
    expect(t.startAt("2026-11-22",600),"vinheta NO AR");
    auto newSource=bloco();
    newSource.items[1].code="ANA-NOVA";
    newSource.items[1].title="ANA-NOVA.mp3";
    newSource.items[1].path="/acervo/ANA-NOVA.mp3";
    for(const int n:{0,2}){
        newSource.items[n].code="__PENDENTE_TXT__";
        newSource.items[n].title="NOME AMBIGUO";
        newSource.items[n].path.clear();
        newSource.items[n].type=ItemType::Other;
    }
    const std::map<std::string,std::set<std::size_t>> pending{{original.id,{0,2}}};
    Timeline::SyncReport report;
    expect(t.synchronizeSources({newSource},"2026-11-22",{},report,nullptr,nullptr,false,&pending),
           "sincronizar bloco NO AR com nomes ambiguos");
    expect(report.updatedBlocks==1,"deve atualizar a musica proxima");
    expect(report.preservedPendingItems==2,"deve manter os dois nomes ambiguos antigos");
    expect(t.current()->code=="VHT-A","nao alterar vinheta NO AR");
    expect(has(t.blocks().front(),"ANA-NOVA")&&!has(t.blocks().front(),"ANA-ORIGINAL"),
           "troca futura dentro do bloco 10:00");
    expect(has(t.blocks().front(),"VHT-B"),"vinheta ambigua preservada");
    const auto revision=t.revision();
    Timeline::SyncReport again;
    expect(t.synchronizeSources({newSource},"2026-11-22",{},again,nullptr,nullptr,false,&pending),
           "reconferencia");
    expect(t.revision()==revision,"sem revisao/duplicacao ao reler mesmo TXT");

    auto bad=newSource;
    bad.items[0].id="OUTRO-UID";
    Timeline::SyncReport blocked;
    expect(t.synchronizeSources({bad},"2026-11-22",{},blocked,nullptr,nullptr,false,&pending),
           "deve recusar bloco com ancora NO AR deslocada sem quebrar playlist");
    expect(t.revision()==revision,"nao mover audio NO AR se identidade mudou");
}
static void manualPlusTxtSamePlayingBlock(){
    auto original=bloco();
    Timeline t;
    expect(t.addBlock(original),"setup manual");
    expect(t.startAt("2026-11-22",600),"start manual");
    Timeline::SourceBaselines baselines{{original.id,signature(original)}};
    expect(t.deleteItem(original.items[1].id),"operador troca Ana");
    expect(t.insertItem(original.id,Item{"manual-ana","OPERADOR-B","OPERADOR-B.mp3",
          "/acervo/OPERADOR-B.mp3",ItemType::Music,210},original.items[2].id,
          InsertSide::Before),"operador adiciona B");
    auto remote=original;
    remote.items[1].code="TXT-C";remote.items[1].title="TXT-C.mp3";
    remote.items[1].path="/acervo/TXT-C.mp3";
    const std::set<std::string> manual{original.id};
    Timeline::SyncReport report;
    expect(t.synchronizeSources({remote},"2026-11-22",manual,report,&baselines,&manual),
           "mesclar no bloco que esta tocando");
    expect(report.mergedTxtItems==1,"nova C importada");
    expect(has(t.blocks().front(),"OPERADOR-B")&&has(t.blocks().front(),"TXT-C"),
           "as duas permanecem, mesmo bloco");
    expect(t.current()->code=="VHT-A","no ar intacto");
    baselines[original.id]=signature(remote);
    Timeline::SyncReport repeat;
    expect(t.synchronizeSources({remote},"2026-11-22",manual,repeat,&baselines,&manual),
           "reler nao duplica");
    expect(t.blocks().front().items.size()==4,"releitura sem duplicacao");
    const auto it=std::find_if(t.blocks().front().items.begin(),t.blocks().front().items.end(),
        [](const Item& item){return item.code=="TXT-C";});
    expect(it!=t.blocks().front().items.end(),"C existe");
    expect(t.deleteItem(it->id),"operador apaga C");
    Timeline::SyncReport deleted;
    expect(t.synchronizeSources({remote},"2026-11-22",manual,deleted,&baselines,&manual),
           "reler depois de apagar");
    expect(!has(t.blocks().front(),"TXT-C"),"C nao reaparece");
}
static void exactNamePreference(){
    const auto tmp=fs::temp_directory_path() / ("catarina_r21z8_"+
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try{
        fs::create_directories(tmp/"a");fs::create_directories(tmp/"b");
        for(const auto& p:{tmp/"a/Ana Castela - Meu erro.mp3",tmp/"b/ANA CASTELA - MEU ERRO.mp3",
                           tmp/"a/VHT duplicada.mp3",tmp/"b/VHT duplicada.mp3"}){
            std::ofstream(p,std::ios::binary)<<"test audio";
        }
        catalog::FolderRegistry registry;std::string error;
        expect(registry.add("A","MUSICA",tmp/"a",error),"pasta A");
        expect(registry.add("B","MUSICA",tmp/"b",error),"pasta B");
        catalog::Catalog catalog;
        for(const auto& folder:registry.folders())catalog.scanRegistered(folder,&registry);
        catalog::SelectionJournal journal;
        txt::PlannedBlock block;
        block.id="GRADE|2026-11-22|10:00";block.source="GRADE";
        block.date="2026-11-22";block.minuteOfDay=600;
        block.codes="[Ana Castela - Meu erro] [VHT duplicada]";
        const auto results=catalog::resolve(block,catalog,journal,nullptr,&registry);
        expect(results.tokens.size()==2,"dois nomes");
        expect(results.tokens[0].status=="RESOLVIDO","prioriza nome rigorosamente exato");
        expect(results.tokens[0].filename=="Ana Castela - Meu erro.mp3","escolha original exata");
        expect(results.tokens[1].status=="AMBIGUO","duas vias diferentes mantem ambiguidade real");
        fs::remove_all(tmp);
    }catch(...){fs::remove_all(tmp);throw;}
}
int main(){
    try{futureBlockWithAmbiguousNeighbors();partialAlreadyPlaying();manualPlusTxtSamePlayingBlock();exactNamePreference();
        std::cout<<"R21Z8: sincronizacao do proximo no MESMO bloco NO AR; nomes ambiguos, "
                    "nomes exatos, mesclagem e exclusao OK\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<"R21Z8: "<<e.what()<<'\n';return 1;}
}
