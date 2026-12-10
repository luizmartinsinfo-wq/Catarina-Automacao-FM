#include "fixed_schedule.hpp"
#include "fixed_indicator.hpp"
#include "timeline.hpp"
#include <cstdlib>
#include <iostream>
#include <set>
#include <string>
using namespace catarina;
static int checks=0;
static void check(bool ok,const char* text) {
    ++checks;
    if(!ok) { std::cerr << "FIXO GUARD V099 ERRO: " << text << "\n";std::exit(1); }
}
static Block make(const std::string& id,const std::string& date,int minute,
                  BlockType type,bool hard=true) {
    Block b;b.id=id;b.date=date;b.minuteOfDay=minute;b.type=type;b.hardStart=hard;
    Item a;a.id=id+"-item";a.code="VHT";a.path="/dev/null";a.title=id;
    b.items={a};return b;
}
int main(){
    Timeline t;
    check(t.addBlock(make("a","2026-11-17",480,BlockType::Musical,false)),"bloco 8h");
    check(t.addBlock(make("m0930","2026-11-17",570,BlockType::Commercial)),"mapa 09:30");
    check(t.addBlock(make("g0930","2026-11-17",570,BlockType::Musical)),"grade 09:30");
    check(t.addBlock(make("m1000","2026-11-17",600,BlockType::Commercial)),"mapa 10");
    check(t.addBlock(make("g0000","2026-11-18",0,BlockType::Musical)),"fixo dia seguinte");
    check(t.startFromBeginning(),"inicia");
    const std::set<std::string> empty{};
    auto x=nextFixedTarget(t,"2026-11-17",569*60000,{},empty);
    check(x && x->blockId=="m0930","MAPA tem prioridade");
    check(x && x->millisecondsUntil==60000,"minuto restante");
    // Simula reconstruir a guarda em outro processo lendo um registro persistido.
    const std::set<std::string> restored{"2026-11-17|570"};
    x=nextFixedTarget(t,"2026-11-17",569*60000,{},restored);
    check(x && x->blockId=="m1000","nao dispara de novo MAPA nem GRADE mesmo minuto");
    auto indicator=nextFixedForIndicator(t,"2026-11-17",569*60000,{},false,restored);
    check(indicator && indicator->blockId=="m1000","indicador omite grupo consumido");
    check(t.jumpToFixedBlock("m1000"),"salto futuro real");
    const std::set<std::string> restored2{"2026-11-17|570","2026-11-17|600"};
    x=nextFixedTarget(t,"2026-11-17",601*60000,{},restored2);
    check(x && x->blockId=="g0000","virada de dia continua disponivel");
    check(x && x->millisecondsUntil==13LL*60*60000+59LL*60000,
          "virada de dia: horario correto");
    check(!nextFixedTarget(t,"2026-11-18",86400000LL,{},restored2),"relogio invalido nao dispara");
    check(!nextFixedForIndicator(t,"2026-11-18",86400000LL,{},false,restored2),
          "indicador nao exibe horario invalido");
    std::cout << "FIXO GUARD V0.9.9: " << checks << " verificacoes OK\n";
}
