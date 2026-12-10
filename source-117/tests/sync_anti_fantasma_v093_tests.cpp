#include "timeline.hpp"
#include <cassert>
#include <iostream>
#include <set>
#include <vector>

using namespace catarina;

static Block block(const std::string& date, int minute, BlockType type,
                   std::initializer_list<std::string> codes) {
    Block b;
    b.date=date;b.minuteOfDay=minute;b.type=type;
    b.id=(type==BlockType::Commercial?"MAPA|":"GRADE|")+date+"|"+
          (minute/60<10?"0":"")+std::to_string(minute/60)+":"+
          (minute%60<10?"0":"")+std::to_string(minute%60);
    b.label=type==BlockType::Commercial?"MAPA":"GRADE";
    int i=0;
    for(const auto& code:codes) {
        Item item;
        item.id=b.id+"#"+std::to_string(i++);item.code=code;
        item.title=code+".mp3";item.path="/teste/"+code+".mp3";
        item.type=type==BlockType::Commercial?ItemType::Commercial:ItemType::Music;
        b.items.push_back(item);
    }
    return b;
}
static const Block* find(const Timeline& t,const std::string& id){
    for(const auto& b:t.blocks()) if(b.id==id) return &b;
    return nullptr;
}
static void check(bool yes, const char* msg) {
    if(!yes){std::cerr<<"FAIL: "<<msg<<'\n';std::abort();}
}
int main(){
    Timeline t;
    const std::string day="2026-11-16", tomorrow="2026-11-17";
    const auto past=block(day,9*60,BlockType::Musical,{"OLD"});
    const auto onAir=block(day,10*60,BlockType::Commercial,{"C001"});
    const auto manuallyEdited=block(day,11*60,BlockType::Musical,{"A","B"});
    const auto future=block(day,12*60,BlockType::Commercial,{"C002"});
    const auto futureDay=block(tomorrow,0,BlockType::Musical,{"NEXT"});
    for(const auto& b:{past,onAir,manuallyEdited,future,futureDay})check(t.addBlock(b),"init");
    check(t.startAt(day,10*60),"start at block");
    const auto playing=t.current()->id;
    // Operador exclui um item de bloco futuro: tombstone via bloqueio do bloco.
    check(t.deleteItem(manuallyEdited.items[0].id),"operator removal");
    std::set<std::string> locked={manuallyEdited.id};
    auto modifiedPast=past;modifiedPast.items[0].code="GHOST-PAST";
    auto modifiedAir=onAir;modifiedAir.items[0].code="GHOST-AIR";
    auto modifiedManual=manuallyEdited;modifiedManual.items[0].code="GHOST-DELETE";
    auto modifiedFuture=future;modifiedFuture.items[0].code="C025";
    modifiedFuture.items[0].title="C025.mp3"; modifiedFuture.items[0].path="/teste/C025.mp3";
    auto newlyAddedToday=block(day,13*60,BlockType::Musical,{"NO-TODAY"});
    auto newlyAddedTomorrow=block(tomorrow,2*60,BlockType::Commercial,{"C010"});
    Timeline::SyncReport report;
    check(t.synchronizeSources({modifiedPast,modifiedAir,modifiedManual,modifiedFuture,
               newlyAddedToday,futureDay,newlyAddedTomorrow},day,locked,report),"sync valid");
    check(report.updatedBlocks==1 && report.addedFutureBlocks==1,"only expected modifications");
    check(report.newBlocksIgnoredToday==1,"new today forbidden");
    check(t.current()->id==playing && t.current()->code=="C001","on air unaffected");
    check(find(t,past.id)->items[0].code=="OLD","history preserved");
    check(find(t,manuallyEdited.id)->items.size()==1 &&
          find(t,manuallyEdited.id)->items[0].code=="B","manual delete never resurrects");
    check(find(t,future.id)->items[0].code=="C025","next block updated");
    check(!find(t,newlyAddedToday.id) && find(t,newlyAddedTomorrow.id),"structure day frozen");
    // Inalterado em segunda leitura, revisao nao avanca (evita piscar/reordenar).
    const auto rev=t.revision();
    Timeline::SyncReport again;
    check(t.synchronizeSources({modifiedPast,modifiedAir,modifiedManual,modifiedFuture,
             newlyAddedToday,futureDay,newlyAddedTomorrow},day,locked,again),"rescan");
    check(t.revision()==rev,"idempotent no-op");
    // TXT desaparece ou fonte grava arquivo parcialmente: sem desaparicao de bloco.
    Timeline::SyncReport fewer;
    check(t.synchronizeSources({modifiedPast,modifiedAir,modifiedManual},day,locked,fewer),"missing block list");
    check(find(t,future.id) && find(t,newlyAddedTomorrow.id) &&
          fewer.missingSourceBlocksPreserved>=1,"missing source cannot delete existing blocks");
    // Arquivo invalido/codigo duplicado nunca produz atualizacao parcial.
    const auto before=t.revision();
    auto invalid=modifiedFuture;
    invalid.items.push_back(invalid.items[0]);
    Timeline::SyncReport rejected;
    check(!t.synchronizeSources({modifiedPast,invalid},day,locked,rejected),"invalid snapshot rejected");
    check(t.revision()==before && find(t,future.id)->items[0].code=="C025","atomic rollback");
    // Bloco esvaziado manualmente continua vazio mesmo quando TXT ainda contem itens.
    check(t.clearBlock(futureDay.id),"manual clear tomorrow");
    locked.insert(futureDay.id);
    Timeline::SyncReport empty;
    check(t.synchronizeSources({futureDay},day,locked,empty),"resync empty");
    check(find(t,futureDay.id)->items.empty(),"empty block preserved");
    // Com sequencia em execucao, nenhuma atualizacao externa a reposiciona.
    check(t.next(),"advance from 10:00");
    check(t.current() && t.current()->code=="B","sequential after source update");
    // Depois de restart, 'locked' persistido pela UI deve proteger o mesmo bloco.
    Timeline restored;
    for(const auto& b:t.blocks()) check(restored.addBlock(b),"restore blocks");
    Timeline::SyncReport postRestart;
    check(restored.synchronizeSources({modifiedManual,modifiedFuture,futureDay},day,locked,postRestart),"restart sync");
    check(find(restored,manuallyEdited.id)->items.size()==1,"no ghost after restart");
    check(find(restored,futureDay.id)->items.empty(),"no empty repopulation after restart");
    // Regressao decisiva: inserir novo bloco ANTES de um bloco existente nao
    // pode deslocar a substituicao para o bloco errado.
    Timeline reorder;
    const auto early=block(day,8*60,BlockType::Musical,{"OLD8"});
    const auto late=block(tomorrow,8*60,BlockType::Musical,{"OLD-TOMORROW"});
    check(reorder.addBlock(early) && reorder.addBlock(late),"setup shifted indices");
    const auto beforeLate=block(tomorrow,7*60,BlockType::Commercial,{"C044"});
    auto newLate=late;
    newLate.items[0].code="REPLACED-TOMORROW";
    Timeline::SyncReport shifted;
    check(reorder.synchronizeSources({early,beforeLate,newLate},day,{},shifted),"future insertion before replacement");
    check(find(reorder,beforeLate.id)->items[0].code=="C044","new block not overwritten by index shift");
    check(find(reorder,late.id)->items[0].code=="REPLACED-TOMORROW","right block replaced after shift");
    std::cout<<"Catarina V0.9.3: anti-fantasma / ordem / bloqueio checks OK\n";
}
