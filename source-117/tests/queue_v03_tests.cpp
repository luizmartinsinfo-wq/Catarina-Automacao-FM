#include "timeline.hpp"
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>
using namespace catarina;
static int passed=0;
static void expect(bool ok,const char* name) {
    ++passed;
    if (!ok) throw std::runtime_error(std::string("Falha V0.3: ")+name);
}
static Item audio(const char* id,int duration=180,ItemType type=ItemType::Music) {
    return Item{id,"M123",id,"",type,duration};
}
static Block grade(const char* id,const char* date,int minute) {
    return Block{id,date,minute,BlockType::Musical,id,{}};
}
int main(){
    try {
        Timeline t;
        auto a=grade("grade", "2026-11-15", 8*60);
        a.items={audio("a"),audio("b"),audio("c")};
        expect(t.addBlock(a),"bloco inicial");
        expect(t.addBlock(grade("vazio", "2026-11-15", 9*60)),"bloco vazio");
        auto b=grade("seguinte", "2026-11-16", 0);
        b.items={audio("d")};
        expect(t.addBlock(b),"virada do dia");
        expect(t.startAt("2026-11-15",8*60),"inicio");
        expect(!t.moveItem("a","vazio"),"nao mover o audio no ar");
        expect(t.moveItem("c","grade","b",InsertSide::Before),"subir futuro");
        expect(t.upcoming()->id=="c","fila reflete reordenacao");
        auto rev=t.revision();
        expect(t.moveItem("c","grade","b",InsertSide::Before),"mesma ordem nao falha");
        expect(t.revision()==rev,"sem revisao em no-op");
        expect(t.moveItem("b","vazio"),"mover futuro para bloco vazio");
        expect(t.blocks().at(0).items.size()==2,"origem perde item movido");
        expect(t.blocks().at(1).items.size()==1 &&
               t.blocks().at(1).items.front().id=="b","bloco vazio recebe item");
        expect(!t.moveItem("a","vazio"),"origem no ar protegida");
        expect(!t.moveItem("d","nao-existe"),"destino inexistente");
        expect(!t.moveItem("d","grade","nao-existe"),"ancora inexistente");
        expect(!t.moveItem("b","vazio","b"),"nao ancorar item em si mesmo");
        expect(t.insertItem("vazio",audio("pausa",0,ItemType::Pause),"b",InsertSide::Before),"pausa futura");
        auto eta=t.estimateUpcoming(10);
        expect(eta.size()==4,"estimativas de 4 itens futuros");
        expect(eta.at(0).itemId=="c" && eta.at(0).secondsFromNow==10,"proximo em 10s");
        expect(eta.at(1).itemId=="pausa" && eta.at(1).secondsFromNow==190,"pausa prevista");
        expect(eta.at(2).itemId=="b" && !eta.at(2).secondsFromNow,"sem horario inventado apos pausa");
        expect(eta.at(3).itemId=="d" && !eta.at(3).secondsFromNow,"sem previsao apos pausa");
        expect(t.next() && t.current()->id=="c","musica reordenada tocada");
        expect(!t.moveItem("a","vazio"),"historia protegida");
        expect(t.next() && t.current()->id=="pausa","pausa executada em ordem");
        expect(t.next() && t.current()->id=="b","continua apos pausa");
        expect(t.next() && t.current()->id=="d","atravessa dia sem saltar");
        expect(!t.next() && t.exhausted(),"fim definitivo sem repetir");
        expect(t.blocks().at(0).items[0].id=="a","identidade original preservada");

        Timeline durations;
        auto first=grade("b1","2026-11-16",600);
        first.items={audio("one",120),audio("two",60),audio("unknown",0),audio("later",70)};
        expect(durations.addBlock(first),"duracoes conhecidas e desconhecidas");
        expect(durations.startFromBeginning(),"inicio duracoes");
        eta=durations.estimateUpcoming(30);
        expect(eta[0].secondsFromNow==30,"proximo em 30s");
        expect(eta[1].secondsFromNow==90,"soma duracoes de todos itens");
        expect(!eta[2].secondsFromNow,"apos audio com duracao desconhecida");
        expect(durations.estimateUpcoming(std::nullopt)[0].secondsFromNow==std::nullopt,
               "nao afirmar horario se duracao do no ar desconhecida");
        std::cout << "OK: " << passed << " verificacoes de fila e previsao V0.3\n";
        return EXIT_SUCCESS;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return EXIT_FAILURE;}
}
