#include "timeline.hpp"
#include <cstdlib>
#include <iostream>
#include <map>
#include <set>
#include <vector>
#include <string>
using namespace catarina;
static void check(bool ok,const char* what){if(!ok){std::cerr<<"FALHA R21Z12: "<<what<<'\n';std::exit(1);}}
static Block bloco(int hora,std::initializer_list<const char*> names){
    Block b;b.id="GRADE|2026-11-22|"+std::to_string(hora)+":00";
    b.date="2026-11-22";b.minuteOfDay=hora*60;b.type=BlockType::Musical;
    std::size_t i=0;
    for(const char* n:names){
        Item x;x.id=b.id+"#"+std::to_string(i++);x.code=n;x.title=std::string(n)+".mp3";
        x.path="/Catarina/"+std::string(n)+".mp3";x.type=ItemType::Music;x.durationSeconds=132;
        b.items.push_back(std::move(x));
    }
    return b;
}
static std::vector<std::string> nomes(const Timeline& t){
    const auto& bs=t.blocks();auto& items=bs.back().items;
    std::vector<std::string> out;for(const auto& a:items)out.push_back(a.code);return out;
}
static std::vector<std::string> sigs(const Block& b){
    std::vector<std::string> out;for(const auto& a:b.items)out.push_back(Timeline::sourceSignature(a));return out;
}
int main(){
    const auto ar=bloco(9,{"NO_AR"});
    const auto base=bloco(12,{"VHT-A","ANA-ORIGINAL","VHT-REMOVIDA","MARILIA","CLEBER","DINO","VICTOR","FERREIRO"});
    const auto txt=bloco(12,{"VHT-A","ANA-TXT-NOVA","MARILIA","CLEBER","DINO","VICTOR","FERREIRO"});
    const std::set<std::string> legacy{base.id};
    Timeline::SourceBaselines origins{{base.id,sigs(base)}};
    const auto expected=std::vector<std::string>{"VHT-A","ANA-TXT-NOVA","MARILIA","CLEBER","DINO","VICTOR","FERREIRO"};
    // TXT faz TROCA e EXCLUSAO, playlist nao recebeu edicao do operador.
    {
        Timeline t;check(t.addBlock(ar)&&t.addBlock(base),"setup");check(t.startAt("2026-11-22",540),"NO AR");
        Timeline::SyncReport report;
        check(t.synchronizeSources({txt},"2026-11-22",legacy,report,&origins,&legacy),"sync source only");
        check(nomes(t)==expected,"deve remover vinheta e substituir Ana SEM DUPLICAR restante");
        const auto rev=t.revision();
        Timeline::SourceBaselines newOrigin{{base.id,sigs(txt)}};
        check(t.synchronizeSources({txt},"2026-11-22",legacy,report,&newOrigin,&legacy),"sync same file");
        check(t.revision()==rev && nomes(t)==expected,"releitura identica sem duplicacao");
        check(t.current()->code=="NO_AR","AR intacto");
    }
    // Manual modifica OUTRA musica: remoto troca Ana e exclui a VHT,
    // mantendo somente a musica realmente alterada pelo operador.
    {
        Timeline t;check(t.addBlock(ar)&&t.addBlock(base),"manual setup");check(t.startAt("2026-11-22",540),"AR manual");
        check(t.deleteItem(base.items[5].id),"remover Dino manual");
        Item op=base.items[5];op.id="OPERADOR|DINO";op.code="DINO-OPERADOR";
        op.title="DINO-OPERADOR.mp3";op.path="/Catarina/DINO-OPERADOR.mp3";
        check(t.insertItem(base.id,op,base.items[6].id),"inserir Dino manual");
        Timeline::SyncReport report;
        check(t.synchronizeSources({txt},"2026-11-22",legacy,report,&origins,&legacy),"sync com edicao distinta");
        const std::vector<std::string> wanted{"VHT-A","ANA-TXT-NOVA","MARILIA","CLEBER","DINO-OPERADOR","VICTOR","FERREIRO"};
        if(nomes(t)!=wanted){for(const auto& n:nomes(t))std::cerr<<n<<" | ";std::cerr<<"\n";}
        check(nomes(t)==wanted,"manual em outra posicao sem duplicacao");
    }
    // Conflito real: Ana alterada pelos DOIS lados, apenas Ana vira duas.
    {
        Timeline t;check(t.addBlock(ar)&&t.addBlock(base),"conflict setup");check(t.startAt("2026-11-22",540),"AR conflict");
        check(t.deleteItem(base.items[1].id),"apagar Ana manual");
        Item op=base.items[1];op.id="OPERADOR|ANA";op.code="ANA-OPERADOR";
        op.title="ANA-OPERADOR.mp3";op.path="/Catarina/ANA-OPERADOR.mp3";
        check(t.insertItem(base.id,op,base.items[2].id),"inserir Ana operador");
        Timeline::SyncReport report;
        check(t.synchronizeSources({txt},"2026-11-22",legacy,report,&origins,&legacy),"sync conflito real");
        const std::vector<std::string> wanted{"VHT-A","ANA-OPERADOR","ANA-TXT-NOVA","MARILIA","CLEBER","DINO","VICTOR","FERREIRO"};
        if(nomes(t)!=wanted){for(const auto& n:nomes(t))std::cerr<<n<<" | ";std::cerr<<"\n";}
        check(nomes(t)==wanted,"somente a alteracao simultanea da Ana deve duplicar");
    }
    // Uma vinheta torna-se ambigua no Acervo, mas o TXT apagou outra.
    // A vinheta restante deve continuar no lugar sem copiar o proximo item.
    {
        Timeline t;check(t.addBlock(ar)&&t.addBlock(base),"partial setup");check(t.startAt("2026-11-22",540),"AR partial");
        auto pending=txt;
        pending.items[0].code="VHT-A";
        pending.items[0].title="ITEM PENDENTE - NAO EXECUTAR";
        pending.items[0].path.clear();pending.items[0].type=ItemType::Other;
        std::map<std::string,std::set<std::size_t>> unresolved{{base.id,{0}}};
        Timeline::SyncReport report;
        check(t.synchronizeSources({pending},"2026-11-22",legacy,report,&origins,&legacy,false,&unresolved),"sync com vinheta pendente");
        check(nomes(t)==expected,"vinheta ambigua preservada apos deslocamento de indices");
    }
    // 1.0.16: a missing source reference cannot resurrect a locally
    // deleted occurrence next to its replacement or reorder the block.
    {
        Timeline t;check(t.addBlock(ar)&&t.addBlock(base),"phantom setup");
        check(t.startAt("2026-11-22",540),"phantom AR");
        check(t.deleteItem(base.items[1].id),"delete old item");
        Item op=base.items[1];op.id="OPERADOR|SUBSTITUTO";
        op.code="SUBSTITUTO";op.title="SUBSTITUTO.mp3";op.path="/Catarina/SUBSTITUTO.mp3";
        check(t.insertItem(base.id,op,base.items[2].id),"insert replacement");
        check(t.moveItem(base.items[6].id,base.id,base.items[4].id,InsertSide::Before),
              "manual move");
        const auto wanted=nomes(t);
        auto pending=base;
        pending.items[1].title="ITEM PENDENTE - NAO EXECUTAR";
        pending.items[1].path.clear();pending.items[1].type=ItemType::Other;
        std::map<std::string,std::set<std::size_t>> unresolved{{base.id,{1}}};
        Timeline::SyncReport report;
        for(int attempt=0;attempt<3;++attempt){
            check(t.synchronizeSources({pending},"2026-11-22",legacy,report,&origins,&legacy,false,&unresolved),
                  "partial sync accepted without overwriting manual edit");
            check(report.skippedSourceBlockIds.contains(base.id),"baseline must remain unchanged");
            check(nomes(t)==wanted,"deleted item stays deleted and manual order survives");
            check(t.current()->code=="NO_AR","AR stays unchanged");
        }
        check(t.synchronizeSources({base},"2026-11-22",legacy,report,&origins,&legacy),
              "complete unchanged source recovers");
        check(nomes(t)==wanted,"old source does not resurrect deleted item on recovery");
    }
    // A legacy missing reference deleted from today's TXT cannot survive
    // an unrelated unresolved slot and manual protection.
    {
        Timeline t;auto old=bloco(12,{"KEEP","PREV_APOIO","OTHER"});
        old.items[1].path.clear();old.items[1].title="AUDIO AUSENTE - PREV_APOIO";
        auto incoming=bloco(12,{"KEEP","OTHER","NEW_PENDING"});
        incoming.items[2].path.clear();incoming.items[2].title="ITEM PENDENTE - NAO EXECUTAR";
        incoming.items[2].type=ItemType::Other;
        check(t.addBlock(ar)&&t.addBlock(old),"stale placeholder setup");
        check(t.startAt("2026-11-22",540),"stale placeholder AR");
        const std::set<std::string> manual{old.id};
        const std::map<std::string,std::set<std::size_t>> unresolved{{old.id,{2}}};
        Timeline::SyncReport report;
        check(t.synchronizeSources({incoming},"2026-11-22",manual,report,nullptr,&manual,false,&unresolved,false,false,540),"partial stale cleanup");
        check(nomes(t)==std::vector<std::string>{"KEEP","OTHER"},"obsolete missing reference removed, other audio preserved");
        check(t.current()->code=="NO_AR","stale cleanup preserves AR");
    }
    // Explicit dated publication replaces conflicting legacy JSON only
    // in unstarted future GRADE blocks; it can add a new time today.
    {
        Timeline t;auto past=bloco(8,{"HISTORICO"});auto old=bloco(12,{"JSON_ANTIGO"});
        auto now=bloco(9,{"NO_AR"});auto sealed=bloco(13,{"LACRADO"});
        auto fresh=bloco(12,{"TXT_NOVO"});auto newHour=bloco(14,{"NOVO_BLOCO"});
        auto oldPast=bloco(8,{"NAO_TROCAR"});auto oldNow=bloco(9,{"NAO_TROCAR"});
        auto oldSealed=bloco(13,{"NAO_TROCAR"});
        check(t.addBlock(past)&&t.addBlock(now)&&t.addBlock(old)&&t.addBlock(sealed),"daily source setup");
        check(t.startAt("2026-11-22",540),"daily source AR");
        std::set<std::string> manual{old.id};
        std::set<std::string> protectedIds{old.id,sealed.id};
        std::set<std::string> authoritative{past.id,now.id,old.id,sealed.id,newHour.id};
        Timeline::SyncReport report;
        check(t.synchronizeSources({oldPast,oldNow,fresh,oldSealed,newHour},"2026-11-22",
              protectedIds,report,nullptr,&manual,false,nullptr,false,false,540,&authoritative),"daily source authority");
        check(t.blocks().size()==5,"new future time added today");
        check(t.blocks()[0].items[0].code=="HISTORICO","past protected");
        check(t.current()->code=="NO_AR","AR protected");
        check(t.blocks()[2].items[0].code=="TXT_NOVO","dated TXT wins old manual JSON");
        check(t.blocks()[3].items[0].code=="LACRADO","sealed protected");
        check(t.blocks()[4].items[0].code=="NOVO_BLOCO","new future block");
        check(report.authoritativeGradeApplied.contains(old.id)&&report.authoritativeGradeApplied.contains(newHour.id),"authority reported");
        check(!report.authoritativeGradeApplied.contains(now.id)&&!report.authoritativeGradeApplied.contains(sealed.id),"protected not reported as applied");
    }
    std::cout<<"R21Z12 PASS: apagar VHT + trocar musica + outras intactas\n";
}
