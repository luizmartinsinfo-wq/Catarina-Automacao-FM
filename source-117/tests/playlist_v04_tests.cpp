#include "timeline.hpp"
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>
using namespace catarina;

static int assertions = 0;
static void check(bool result, const char* message) {
    ++assertions;
    if (!result) throw std::runtime_error(message);
}
static Item music(const std::string& id, int length=150) {
    return {id,"M111","Faixa "+id,"/test/"+id+".mp3",ItemType::Music,length};
}
static Block block(const std::string& id, const std::string& date, int minute) {
    return {id,date,minute,BlockType::Musical,"Horario " + id,{}};
}
int main() {
try {
    Timeline t;
    auto first = block("b0","2026-11-15",120);
    first.items={music("a"),music("b"),music("c")};
    check(t.addBlock(first),"adicionar bloco inicial");
    check(t.addBlock(block("empty","2026-11-15",180)),"bloco vazio");
    auto later=block("b2","2026-11-16",0);
    later.items={music("d"),music("e")};
    check(t.addBlock(later),"dia seguinte");
    check(t.startAt("2026-11-15",120),"partida pelo relogio");
    check(!t.startAt("2026-11-16",0),"nao realinhar uma programacao que ja executa");
    check(t.current()->id=="a","AR imutavel ante tentativa de realinhar");
    auto before = t.revision();
    check(!t.deleteItem("a"),"no AR protegido");
    check(!t.clearBlock("b0"),"bloco do AR protegido");
    check(!t.moveItem("a","empty"),"impossivel mover faixa em execucao");
    check(!t.insertItem("b0",music("x"),"a",InsertSide::Before),"insercao no historico proibida");
    check(t.revision()==before,"edicoes negadas nao mudam revisao");
    check(t.moveItem("c","empty"),"pode mover item futuro para bloco vazio");
    check(t.blocks()[1].items.size()==1 && t.blocks()[1].items[0].id=="c", "mover preserva UID");
    check(t.next() && t.current()->id=="b","avancar sem saltar");
    check(!t.deleteItem("a"),"historico protegido");
    check(!t.moveItem("b","b2"),"AR protegido apos avancar");
    check(t.next() && t.current()->id=="c","bloco futuro apos a reorganizacao");
    check(t.next() && t.current()->id=="d","atravessou virada do dia");
    check(t.deleteItem("e"),"excluir ultimo item futuro");
    check(!t.next() && t.exhausted(),"fim da grade nao reinicia");
    check(!t.next(),"proximo depois de fim permanece parado");
    check(t.blocks().size()==3,"cabecalhos preservados");
    check(t.clearBlock("empty"),"bloco pode ficar vazio quando AR encerra");
    check(t.blocks()[1].id=="empty" && t.blocks()[1].items.empty(),"bloco vazio persiste");
    check(t.startFromBeginning() && t.current()->id=="a", "operador pode iniciar novamente sob comando explicito");
    t.stop();

    Timeline pause;
    auto p=block("morning","2026-11-15",700);
    p.items={music("start",80), {"pause","","PAUSA","",ItemType::Pause,0}, music("after",100)};
    check(pause.addBlock(p),"bloco com pausa");
    check(pause.startFromBeginning(),"inicio bloco pausa");
    auto eta=pause.estimateUpcoming(23);
    check(eta.size()==2 && eta[0].secondsFromNow==23,"previsao ate pausa");
    check(!eta[1].secondsFromNow,"apos pausa nao prever hora sem retomada");
    check(pause.next() && pause.current()->type==ItemType::Pause,"pausa permanece na ordem operacional");
    check(pause.next() && pause.current()->id=="after","retomada manual atravessa pausa");

    Timeline edits;
    auto m=block("m","2026-11-15",0);
    m.items={music("one"),music("two"),music("three")};
    check(edits.addBlock(m),"montagem edicao");
    check(edits.startFromBeginning(),"inicio edicao");
    check(edits.moveItem("three","m","two",InsertSide::Before),"mover acima de outro futuro");
    check(edits.upcoming()->id=="three","proxima atualizada sem cache");
    check(edits.moveItem("two","m","three",InsertSide::Before),"inverter duas musicas futuras");
    check(edits.upcoming()->id=="two","proxima atualizada apos nova edicao");
    auto rev=edits.revision();
    check(edits.moveItem("two","m","three",InsertSide::Before),"movimento sem mudanca");
    check(edits.revision()==rev,"sem revisao nova no no-op");
    check(!edits.moveItem("two","m","one",InsertSide::Before),"nao sobrepor primeiro item");
    check(edits.revision()==rev,"falha nao modifica revisao nem ordem");
    check(edits.insertItem("m",music("new"),"three",InsertSide::After),"insercao futura");
    check(edits.deleteItem("new"),"remocao futura");
    check(edits.blocks()[0].items.size()==3,"excluido nao reaparece");
    check(!edits.addBlock(block("m","2026-11-15",5)),"id de bloco permanente");
    auto dup=block("duplicate","2026-11-17",5);
    dup.items.push_back(music("two"));
    check(!edits.addBlock(dup),"uid repetido proibido");
    check(edits.blocks()[0].items[0].code==edits.blocks()[0].items[1].code,"codigo de acervo pode repetir entre ocorrencias");

    Timeline clock;
    auto late=block("late","2026-11-15",1438);
    late.items={music("late1")};
    check(clock.addBlock(late),"23h58");
    check(clock.addBlock(block("empty-after","2026-11-16",0)),"00h vazio");
    auto nextDay=block("next-day","2026-11-16",1);
    nextDay.items={music("tomorrow")};
    check(clock.addBlock(nextDay),"00h01");
    check(clock.startAt("2026-11-15",1439) && clock.current()->id=="late1", "partida permanece na data civil");
    check(clock.next() && clock.current()->id=="tomorrow", "sequencia ja iniciada continua na virada");
    check(!clock.next() && clock.exhausted(),"sem volta para ontem no fim");

    std::cout << "OK: playlist V0.4 reconstruida - " << assertions << " verificacoes\n";
    return EXIT_SUCCESS;
} catch(const std::exception& e) {
    std::cerr << "FALHOU: " << e.what() << '\n';
    return EXIT_FAILURE;
}
}
