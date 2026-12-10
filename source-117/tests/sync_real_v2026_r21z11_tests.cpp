#include "timeline.hpp"
#include <cstdlib>
#include <iostream>
#include <string>
#include <set>
#include <vector>
using namespace catarina;
static void check(bool yes,const std::string& msg){if(!yes){std::cerr<<"FALHOU: "<<msg<<"\n";std::exit(1);}}
static Block make(int hour,std::vector<std::string> names){
    Block b;b.date="2026-11-22";b.id="GRADE|2026-11-22|"+std::to_string(hour)+":00";
    b.minuteOfDay=hour*60;b.type=BlockType::Musical;
    for(std::size_t i=0;i<names.size();++i){
        Item x;x.id=b.id+"#"+std::to_string(i);x.code=names[i];
        x.path="/CATARINA/"+names[i]+".mp3";x.title=names[i];x.type=ItemType::Music;x.durationSeconds=90;
        b.items.push_back(x);
    }
    return b;
}
static std::vector<std::string> codes(const Timeline& t,int hour){
    for(const auto& b:t.blocks()) if(b.minuteOfDay==hour*60){
        std::vector<std::string> out;for(const auto& i:b.items)out.push_back(i.code);return out;
    }
    return {};
}
static std::vector<std::string> baseline(const Block& b){
    std::vector<std::string> sig;for(const auto& i:b.items)sig.push_back(Timeline::sourceSignature(i));return sig;
}
int main(){
    const auto active=make(9,{"NO_AR"});
    const auto base=make(10,{"VHT","ANA CASTELA - meu erro","VHT","RADIO SPOT","VHT","BRUNO & MARRONE"});
    const auto changed=make(10,{"VHT","NOVA MUSICA - do TXT","VHT","RADIO SPOT","VHT","BRUNO & MARRONE"});
    Timeline t;
    check(t.addBlock(active)&&t.addBlock(base),"setup");
    check(t.startAt("2026-11-22",9*60),"inicio");
    const auto playing=t.current()->id;
    Timeline::SourceBaselines origin{{base.id,baseline(base)}};
    std::set<std::string> manual{base.id};
    Timeline::SyncReport r;
    check(t.synchronizeSources({changed},"2026-11-22",manual,r,&origin,&manual),"sincronizacao");
    check((codes(t,10)==std::vector<std::string>{"VHT","NOVA MUSICA - do TXT","VHT","RADIO SPOT","VHT","BRUNO & MARRONE"}),"TXT sozinho deve SUBSTITUIR e nao duplicar quando ha VHTs repetidas");
    check(r.updatedBlocks==1 && r.verifiedConcurrentBlocks==0,"relatorio nao deve indicar conflito falso");
    check(t.current()->id==playing,"NO AR intacto");
    // Edicao comprovada do operador na MESMA posicao: manter ambas.
    Timeline manualT;check(manualT.addBlock(active)&&manualT.addBlock(base),"setup manual");
    check(manualT.startAt("2026-11-22",9*60),"inicio manual");
    check(manualT.deleteItem(base.items[1].id),"apagar Ana manualmente");
    Item local=base.items[1];local.id="OPERADOR|A";local.code="AUDIO DO OPERADOR";
    local.title=local.code;local.path="/CATARINA/operador.mp3";
    check(manualT.insertItem(base.id,local,base.items[2].id),"operador substituiu");
    check(manualT.synchronizeSources({changed},"2026-11-22",manual,r,&origin,&manual),"mescla verdadeira");
    check((codes(manualT,10)==std::vector<std::string>{"VHT","AUDIO DO OPERADOR","NOVA MUSICA - do TXT","VHT","RADIO SPOT","VHT","BRUNO & MARRONE"}),"conflito mesmo slot conserva ambos");
    // Nome ambiguo em OUTRA posicao nao pode impedir troca confirmada do TXT.
    Timeline pendingT;check(pendingT.addBlock(active)&&pendingT.addBlock(base),"setup pendente");
    check(pendingT.startAt("2026-11-22",9*60),"inicio pendente");
    auto remote=changed;remote.items[3].code="__PENDENTE_TXT__";remote.items[3].path.clear();remote.items[3].title="PENDENTE";remote.items[3].type=ItemType::Other;
    std::map<std::string,std::set<std::size_t>> unresolved{{base.id,{3}}};
    check(pendingT.synchronizeSources({remote},"2026-11-22",manual,r,&origin,&manual,false,&unresolved),"sync parcial");
    check((codes(pendingT,10)==std::vector<std::string>{"VHT","NOVA MUSICA - do TXT","VHT","RADIO SPOT","VHT","BRUNO & MARRONE"}),"pendencia em outro slot nao bloqueia");
    // Legado sem baseline: permissao EXPLICITA de usar TXT deve substituir.
    Timeline oldT;check(oldT.addBlock(active)&&oldT.addBlock(base),"setup legado");
    check(oldT.startAt("2026-11-22",9*60),"inicio legado");
    Timeline::SourceBaselines empty;
    check(oldT.synchronizeSources({remote},"2026-11-22",manual,r,&empty,&manual,false,&unresolved,true),"confirmacao fonte legado");
    check((codes(oldT,10)==std::vector<std::string>{"VHT","NOVA MUSICA - do TXT","VHT","RADIO SPOT","VHT","BRUNO & MARRONE"}),"confirmacao explicita mesmo com pendentes");
    std::cout<<"OK: 4 casos reais de substituicao por TXT, VHT repetida, concorrencia e ambiguidades\n";
}
