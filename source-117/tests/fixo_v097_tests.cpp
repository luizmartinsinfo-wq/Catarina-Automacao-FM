#include "fixed_schedule.hpp"
#include "timeline.hpp"
#include <cstdlib>
#include <iostream>
#include <set>
#include <string>
#include <vector>

using namespace catarina;
static int checks=0;
static void check(bool ok,const char* message) {
    ++checks;
    if(!ok) {std::cerr<<"ERRO FIXO: "<<message<<'\n';std::exit(1);}
}
static Block block(std::string id,std::string date,int at,BlockType type,
                   bool fixed,int n=1) {
    Block b; b.id=std::move(id);b.date=std::move(date);b.minuteOfDay=at;
    b.type=type;b.label=b.id;b.hardStart=fixed;
    for(int i=0;i<n;++i) {
        Item item;item.id=b.id+"#"+std::to_string(i);item.path="/teste/audio.mp3";
        item.type=ItemType::Music;item.code="MUSIC";
        b.items.push_back(std::move(item));
    }
    return b;
}
int main() {
    check(nextCivilDay("2026-12-11","2026-12-12"),"virada civil normal");
    check(nextCivilDay("2026-12-31","2027-01-01"),"virada de ano");
    check(!nextCivilDay("2026-12-11","2026-12-13"),"nao drenar reserva de dois dias atras");
    check(!nextCivilDay("2026-12-12","2026-12-11"),"relogio voltou: nao autoriza drenagem");
    check(!nextCivilDay("2026-12-11","2026-12-11"),"mesmo dia nao e virada");
    check(!nextCivilDay("2026-12-32","2027-01-01"),"data invalida");
    Timeline t;
    check(t.addBlock(block("GRADE|0800","2026-11-16",480,BlockType::Musical,false,3)),"bloco 08");
    check(t.addBlock(block("GRADE|0900","2026-11-16",540,BlockType::Musical,false,2)),"bloco 09");
    check(t.addBlock(block("MAPA|0930","2026-11-16",570,BlockType::Commercial,true,2)),"mapa fixo");
    check(t.addBlock(block("GRADE|0930","2026-11-16",570,BlockType::Musical,true,2)),"grade fixa simultanea");
    check(t.addBlock(block("MAPA|1000","2026-11-16",600,BlockType::Commercial,false,1)),"bloco comum");
    check(t.addBlock(block("GRADE|0000","2026-11-17",0,BlockType::Musical,true,1)),"fixo do proximo dia");
    check(t.addBlock(block("MAPA|0030","2026-11-17",30,BlockType::Commercial,true,0)),"fixo vazio");
    check(t.startFromBeginning(),"partida manual");
    check(t.current()->id=="GRADE|0800#0","inicio correto");
    check(t.blocks()[2].hardStart,"metadata de FIXO preservada");
    auto target=nextFixedTarget(t,"2026-11-16",9*3600000+29*60000+59500);
    check(target && target->blockId=="MAPA|0930","MAPA primeiro quando no mesmo minuto");
    check(target->millisecondsUntil==500,"clock na precisao de milissegundos");
    check(target->slotKey=="2026-11-16|570","slot unico de horario");
    check(t.jumpToFixedBlock("MAPA|0930"),"salto explicito para frente");
    check(t.current()->id=="MAPA|0930#0","FIXO iniciou no primeiro item");
    check(!t.jumpToFixedBlock("GRADE|0900"),"sem salto para tras");
    check(!t.jumpToFixedBlock("MAPA|1000"),"nao saltar para bloco normal");
    check(!t.jumpToFixedBlock("MAPA|0930"),"nao reiniciar FIXO corrente");
    check(t.next() && t.current()->id=="MAPA|0930#1","sequencia do FIXO nao muda");
    check(t.next() && t.current()->id=="GRADE|0930#0","seguinte no mesmo horario roda normalmente");
    auto future=nextFixedTarget(t,"2026-11-16",9*3600000+30*60000,
                                "2026-11-16|570");
    check(future && future->blockId=="GRADE|0000","fixos simultaneos nao geram segundo corte");
    check(future->millisecondsUntil==14*3600000LL+30*60000LL,
          "virada de dia sem consultar calendario de execucao");
    check(!t.deleteItem("GRADE|0800#0"),"historico nao pode ser excluido");
    check(t.blocks()[1].items.size()==2,"bloco passado nao modificado por disparo");
    check(t.currentBlockId()=="GRADE|0930","ID nao depende do indice da tela");
    check(!nextFixedTarget(Timeline{},"2026-11-16",0),"nao dispara com AR parado");
    check(!nextFixedTarget(t,"2026-11-16",86400000),"clock invalido");
    check(!millisecondsUntilBlock(t.blocks()[2],"2026-11-32",0),"data invalida");
    auto past=nextFixedTarget(t,"2026-11-17",60000,"2026-11-16|570");
    check(!past,"FIXO de ontem nao causa salto com atraso de 1 minuto");
    auto slight=nextFixedTarget(t,"2026-11-17",3000,"2026-11-16|570");
    check(slight && slight->blockId=="GRADE|0000" && slight->millisecondsUntil==-3000,
          "atraso de 3s tolerado apos acordar do sistema");
    check(!t.jumpToFixedBlock("MAPA|0030"),"bloco FIXO vazio nao provoca corte");

    // Partida direta no MAPA fixo: apos anotar o horario consumido,
    // o GRADE do mesmo minuto NAO pode interromper a insercao atual.
    Timeline directStart;
    for(const auto& b:t.blocks()) check(directStart.addBlock(b),"recriar plano direto");
    check(directStart.startAt("2026-11-16",570),"partida no horario fixo");
    check(directStart.currentBlockId()=="MAPA|0930","partida no MAPA fixo");
    auto same=nextFixedTarget(directStart,"2026-11-16",570*60000LL,
                              "2026-11-16|570");
    check(same && same->blockId=="GRADE|0000", "mesmo horario nao corta bloco inicial");

    Timeline sync;
    check(sync.addBlock(block("GRADE|0800","2026-11-16",480,BlockType::Musical,false)),"sync hoje");
    check(sync.addBlock(block("MAPA|0900","2026-11-17",540,BlockType::Commercial,false)),"sync amanha");
    auto changeToday=block("GRADE|0800","2026-11-16",480,BlockType::Musical,true);
    auto changeTomorrow=block("MAPA|0900","2026-11-17",540,BlockType::Commercial,true);
    Timeline::SyncReport report;
    check(sync.synchronizeSources({changeToday,changeTomorrow},"2026-11-16",{},report),
          "sync consistente com metadados");
    check(!sync.blocks()[0].hardStart,"hoje nao muda regra estrutural em nova leitura");
    check(sync.blocks()[1].hardStart,"amanha pode ajustar horario FIXO");
    std::cout<<"FIXO V0.9.7: "<<checks<<" verificacoes OK\n";
}
