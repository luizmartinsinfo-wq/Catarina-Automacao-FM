#include "timeline.hpp"
#include <cassert>
#include <iostream>
#include <set>
#include <vector>
using namespace catarina;

static Block block(int hour,const std::vector<std::string>& names){
    Block b;b.id="GRADE|2026-11-22|"+std::to_string(hour)+":00";
    b.date="2026-11-22";b.minuteOfDay=hour*60;b.type=BlockType::Musical;
    for(std::size_t i=0;i<names.size();++i){
        Item v;v.id=b.id+"#"+std::to_string(i);
        v.code=names[i];v.title=names[i];v.path="/acervo/"+names[i]+".mp3";
        v.type=ItemType::Music;v.durationSeconds=120;
        b.items.push_back(v);
    }
    return b;
}
static std::vector<std::string> signatures(const Block& b){
    std::vector<std::string> out;
    for(const auto& i:b.items)out.push_back(Timeline::sourceSignature(i));
    return out;
}
static std::vector<std::string> names(const Timeline& t,int hour){
    for(const auto& b:t.blocks())if(b.minuteOfDay==hour*60){
        std::vector<std::string> out;for(const auto& i:b.items)out.push_back(i.code);return out;
    }
    return {};
}
static void manualReplace(Timeline& t,const Block& old,std::size_t i,const std::string& fresh){
    assert(t.deleteItem(old.items[i].id));
    Item v=old.items[i];v.id="MANUAL|"+fresh;v.code=fresh;v.title=fresh;v.path="/acervo/"+fresh+".mp3";
    if(i+1<old.items.size())assert(t.insertItem(old.id,v,old.items[i+1].id));
    else assert(t.insertItem(old.id,v));
}
static void run(){
    const auto onAir=block(9,{"NO_AR"});
    const auto original=block(10,{"VHT","ANA_CASTELA","DROP","EDSON_HUDSON"});
    const auto changed=block(10,{"VHT","MUSICA_NOVA","DROP","EDSON_HUDSON"});
    Timeline::SourceBaselines baseline{{original.id,signatures(original)}};
    const std::set<std::string> legacyMarked{original.id};
    // CASO RELATADO: o operador nao tocou na Playlist, mas o velho JSON
    // marcou o bloco como manual. A TROCA NO TXT substitui; NUNCA duplica.
    {
        Timeline t;assert(t.addBlock(onAir)&&t.addBlock(original));
        assert(t.startAt("2026-11-22",9*60));
        const auto playing=t.current()->id;
        Timeline::SyncReport rep;
        assert(t.synchronizeSources({changed},"2026-11-22",legacyMarked,rep,
                                    &baseline,&legacyMarked));
        assert((names(t,10)==std::vector<std::string>{"VHT","MUSICA_NOVA","DROP","EDSON_HUDSON"}));
        assert(rep.mergedTxtItems==0 && rep.updatedBlocks==1);
        assert(t.current()->id==playing);
    }
    // Manual em OUTRA posicao: deve permanecer; TXT muda Ana sem acumular Ana.
    {
        Timeline t;assert(t.addBlock(onAir)&&t.addBlock(original));
        assert(t.startAt("2026-11-22",9*60));
        manualReplace(t,original,3,"OPERADOR_EDSON");
        Timeline::SyncReport rep;
        assert(t.synchronizeSources({changed},"2026-11-22",legacyMarked,rep,
                                    &baseline,&legacyMarked));
        assert((names(t,10)==std::vector<std::string>{"VHT","MUSICA_NOVA","DROP","OPERADOR_EDSON"}));
        assert(rep.mergedTxtItems==0 && rep.updatedBlocks==1);
    }
    // Manual e TXT alteraram Ana na MESMA posicao: manter ambas.
    {
        Timeline t;assert(t.addBlock(onAir)&&t.addBlock(original));
        assert(t.startAt("2026-11-22",9*60));
        manualReplace(t,original,1,"OPERADOR_ANA");
        Timeline::SyncReport rep;
        assert(t.synchronizeSources({changed},"2026-11-22",legacyMarked,rep,
                                    &baseline,&legacyMarked));
        assert((names(t,10)==std::vector<std::string>{"VHT","OPERADOR_ANA","MUSICA_NOVA","DROP","EDSON_HUDSON"}));
        assert(rep.mergedTxtItems==1);
    }
    // Um titulo NAO RESOLVIDO em outra posicao nao bloqueia a troca valida.
    {
        Timeline t;assert(t.addBlock(onAir)&&t.addBlock(original));
        assert(t.startAt("2026-11-22",9*60));
        Block partial=changed;
        partial.items[2].code="__PENDENTE_TXT__";
        partial.items[2].type=ItemType::Other;
        partial.items[2].title="PENDENTE";
        partial.items[2].path.clear();
        std::map<std::string,std::set<std::size_t>> pending{{original.id,{2}}};
        Timeline::SyncReport rep;
        assert(t.synchronizeSources({partial},"2026-11-22",legacyMarked,rep,
                                    &baseline,&legacyMarked,false,&pending));
        assert((names(t,10)==std::vector<std::string>{"VHT","MUSICA_NOVA","DROP","EDSON_HUDSON"}));
    }
    // Formato legado SEM baseline. Nao adivinhar: so substituir depois da
    // escolha explicita "USE APENAS TXT". Mesclagem permanece opt-in.
    {
        Timeline t;assert(t.addBlock(onAir)&&t.addBlock(original));
        assert(t.startAt("2026-11-22",9*60));
        Timeline::SourceBaselines noBaseline;
        Timeline::SyncReport rep;
        assert(t.synchronizeSources({changed},"2026-11-22",legacyMarked,rep,
                                    &noBaseline,&legacyMarked));
        assert(rep.untrackedManualBlocks==1 && names(t,10)[1]=="ANA_CASTELA");
        assert(t.synchronizeSources({changed},"2026-11-22",legacyMarked,rep,
                                    &noBaseline,&legacyMarked,false,nullptr,true));
        assert(names(t,10).size()==4 && names(t,10)[1]=="MUSICA_NOVA");
    }
    // Repeticao intencional no TXT permanece: nao deduplicar titulos.
    {
        Timeline t;assert(t.addBlock(onAir)&&t.addBlock(original));
        assert(t.startAt("2026-11-22",9*60));
        auto repeat=block(10,{"VHT","MUSICA_NOVA","MUSICA_NOVA","EDSON_HUDSON"});
        Timeline::SyncReport rep;
        assert(t.synchronizeSources({repeat},"2026-11-22",legacyMarked,rep,
                                    &baseline,&legacyMarked));
        assert(names(t,10)[1]=="MUSICA_NOVA" && names(t,10)[2]=="MUSICA_NOVA");
    }
    // Proxima leitura igual NAO duplica nem muda a revisao.
    {
        Timeline t;assert(t.addBlock(onAir)&&t.addBlock(original));
        assert(t.startAt("2026-11-22",9*60));
        Timeline::SyncReport rep;
        assert(t.synchronizeSources({changed},"2026-11-22",legacyMarked,rep,&baseline,&legacyMarked));
        const auto revision=t.revision();
        Timeline::SourceBaselines current{{original.id,signatures(changed)}};
        assert(t.synchronizeSources({changed},"2026-11-22",legacyMarked,rep,&current,&legacyMarked));
        assert(t.revision()==revision);
    }
}
int main(){run();std::cout<<"R21Z10 OK: TXT substitui; conflito real mescla; legado exige escolha\n";}
