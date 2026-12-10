#include "fixed_indicator.hpp"
#include "fixed_schedule.hpp"
#include <cstdlib>
#include <iostream>
#include <string>
using namespace catarina;
static int checks=0;
static void check(bool ok,const char* msg) {
    ++checks;
    if(!ok) {std::cerr<<"ERRO INDICADOR FIXO: "<<msg<<'\n';std::exit(1);}
}
static Block block(const std::string& id,const std::string& date,int minute,
                   BlockType type,bool hard,int items=1) {
    Block b; b.id=id;b.date=date;b.minuteOfDay=minute;b.type=type;b.hardStart=hard;
    for(int i=0;i<items;++i) { Item a; a.id=id+"#"+std::to_string(i);
        a.path="/teste/arquivo.mp3";b.items.push_back(a); }
    return b;
}
int main() {
    Timeline t;
    check(t.addBlock(block("b0800","2026-11-16",480,BlockType::Musical,false)),"inserir 0800");
    check(t.addBlock(block("b0900","2026-11-16",540,BlockType::Musical,false)),"inserir 0900");
    check(t.addBlock(block("mapa0930","2026-11-16",570,BlockType::Commercial,true)),"inserir mapa");
    check(t.addBlock(block("grade0930","2026-11-16",570,BlockType::Musical,true)),"inserir grade");
    check(t.addBlock(block("vazio0940","2026-11-16",580,BlockType::Musical,true,0)),"inserir vazio");
    check(t.addBlock(block("outro1000","2026-11-16",600,BlockType::Musical,false)),"inserir 10");
    check(t.addBlock(block("amanha","2026-11-17",30,BlockType::Musical,true)),"inserir dia seguinte");
    constexpr std::int64_t at9=9LL*3600000;
    auto stopped=nextFixedForIndicator(t,"2026-11-16",at9,"",false);
    check(stopped && stopped->blockId=="mapa0930","AR parado: proximo fixo valido");
    check(stopped->millisecondsUntil==30LL*60000,"AR parado: contagem correta");
    check(!nextFixedTarget(t,"2026-11-16",at9),"indicador nao aciona motor parado");
    check(t.startFromBeginning(),"iniciar");
    auto next=nextFixedForIndicator(t,"2026-11-16",at9,"",false);
    check(next && next->blockId=="mapa0930","MAPA precede GRADE mesmo horario");
    check(next->type==BlockType::Commercial,"tipo no indicador");
    check(next->millisecondsUntil==30LL*60000,"relatorio de minutos corretos");
    check(t.jumpToFixedBlock("mapa0930"),"salto fixo teste");
    auto after=nextFixedForIndicator(t,"2026-11-16",570LL*60000,
                                     "2026-11-16|570",false);
    check(after && after->blockId=="amanha","mesmo minuto nao reaparece");
    check(after->millisecondsUntil==15LL*3600000,"dia seguinte sem reset");
    auto wait=nextFixedForIndicator(t,"2026-11-16",569LL*60000,"",true);
    check(wait && wait->blockId=="mapa0930" && wait->isCurrentWaitingBlock,
          "FIXO corrente em espera aparece no indicador");
    check(wait->millisecondsUntil==60000,"tempo do fixo corrente");
    auto overdue=nextFixedForIndicator(t,"2026-11-17",20LL*60000,"",false);
    check(overdue && overdue->blockId=="grade0930" && overdue->millisecondsUntil<0,
          "FIXO vencido ainda na fila vira aviso, nao silencio");
    check(!nextFixedForIndicator(t,"2026-11-16",86400000LL,"",false),"clock invalido");
    auto futureStopped=Timeline{};
    check(futureStopped.addBlock(block("passado","2026-11-16",480,BlockType::Musical,true)),"fixo passado");
    check(futureStopped.addBlock(block("amanha","2026-11-17",480,BlockType::Musical,true)),"fixo futuro");
    auto onlyFuture=nextFixedForIndicator(futureStopped,"2026-11-16",at9,"",false);
    check(onlyFuture && onlyFuture->blockId=="amanha","parado nao mostra bloco vencido");
    check(!nextFixedForIndicator(futureStopped,"2026-11-32",at9,"",false),"data invalida");
    std::cout<<"INDICADOR FIXO V0.9.8: "<<checks<<" verificacoes OK\n";
}
