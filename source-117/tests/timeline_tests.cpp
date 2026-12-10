#include "timeline.hpp"
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace catarina;

static int checks = 0;
static void check(bool ok, const char* what) {
    ++checks;
    if (!ok) throw std::runtime_error(std::string("FALHOU: ") + what);
}
static Item item(const std::string& id, int seconds = 180) {
    return Item{id, "M123", "Audio " + id, "", ItemType::Music, seconds};
}
static Block block(const std::string& id, const std::string& date, int minute,
                   std::initializer_list<const char*> ids = {}) {
    Block b{id, date, minute, BlockType::Musical, "Grade " + id, {}};
    for (const auto* idItem : ids) b.items.push_back(item(idItem));
    return b;
}

int main() {
try {
    Timeline t;
    check(t.addBlock(block("b1", "2026-11-15", 480, {"a","b"})),"grade inicial");
    check(t.addBlock(block("empty", "2026-11-15", 540)),"bloco vazio no meio");
    check(t.addBlock(block("b2", "2026-11-15", 600, {"c","d"})),"grade posterior");
    check(!t.addBlock(block("b1", "2026-11-15", 620)),"bloqueia bloco duplicado");
    check(!t.addBlock(block("duplicado", "2026-11-15", 620, {"c"})),"bloqueia item duplicado");
    check(t.startAt("2026-11-15",477),"posicionamento inicial");
    check(t.current()->id=="a","primeiro audio");
    check(t.next() && t.current()->id=="b","segundo audio");
    check(t.next() && t.current()->id=="c","salta bloco vazio sem parar");
    check(!t.deleteItem("c"),"nao exclui no ar");
    check(!t.deleteItem("a"),"nao exclui historico");
    check(!t.clearBlock("b1"),"nao esvazia historico");
    check(t.insertItem("b2",item("x"),"d",InsertSide::Before),"inserir na frente do proximo");
    check(t.upcoming()->id=="x","insercao entra na fila imediatamente");
    check(!t.insertItem("b2",item("invalid"),"c",InsertSide::Before),"proteger antes do audio atual");
    check(t.deleteItem("x"),"excluir audio futuro");
    check(t.upcoming()->id=="d","excluido nao volta na fila");
    check(t.next() && t.current()->id=="d","avancar apos remocao");
    check(!t.next(),"fim de grade encerra");
    check(t.exhausted() && !t.current(),"marcador de fim de grade");
    check(!t.next(),"proibido reinicio automatico no fim");
    check(t.clearBlock("b2"),"esvaziar bloco depois de encerrar");
    check(t.blocks().at(2).id=="b2" && t.blocks().at(2).items.empty(),"preservar cabecalho e identidade");
    check(t.blocks().at(1).id=="empty" && t.blocks().at(1).items.empty(),"bloco vazio original preservado");
    check(t.insertItem("empty",item("txt")),"preencher bloco vazio");
    check(t.startAt("2026-11-15",540) && t.current()->id=="txt","comecar pelo bloco preenchido");
    check(!t.next(),"ignorar bloco final vazio");
    check(t.blocks().size()==3,"blocos estaveis apos edicao");
    check(!t.addBlock(block("bad", "15/11/2026", 100)),"formato de data");
    check(!t.addBlock(block("bad", "2026-11-15", 1500)),"horario fora do dia");
    check(!t.addBlock(block("feb", "2026-02-29", 400)),"29 fevereiro nao bissexto");
    check(!t.addBlock(block("feb", "2026-02-30", 400)),"30 fevereiro invalido");
    check(t.addBlock(block("leap", "2028-02-29", 400)),"data bissexta valida");
    check(!t.insertItem("empty",item("txt")),"bloquear item ID repetido");
    check(t.startAt("2026-11-15",481) && t.current()->id=="txt","preferir proximo bloco futuro");
    check(t.updateItemDuration("txt",133),"preencher duracao pelo player");
    check(t.current()->durationSeconds==133,"duracao validada");
    check(!t.updateItemDuration("inexistente",123),"sem alterar item inexistente");
    check(!t.updateItemDuration("txt",-1),"sem duracao negativa");
    t.stop();
    check(!t.next(),"stop nao deixa avancar automaticamente");
    check(!t.hasStarted() && !t.exhausted(),"stop limpa estado");
    check(t.startFromBeginning() && t.current()->id=="a","reiniciar somente sob comando explicito");

    Timeline selection;
    check(selection.addBlock(block("sel1","2026-11-15",480,{"air","one","two"})),"selecao inicial");
    check(selection.addBlock(block("sel-empty","2026-11-15",490)),"selecao pula bloco vazio");
    auto mapBlock=block("sel-map","2026-11-15",500,{"three","four"});
    mapBlock.type=BlockType::Commercial;
    check(selection.addBlock(mapBlock),"selecao inclui mapa");
    check(selection.startFromBeginning(),"selecao com AR ativo");
    check(selection.deletionSuccessor("air").empty()&&!selection.deleteItem("air"),"nao seleciona sucessor do AR protegido");
    check(selection.deletionSuccessor("unknown").empty(),"id inexistente");
    for(const auto& ids:std::vector<std::pair<std::string,std::string>>{{"one","two"},{"two","three"},{"three","four"},{"four",""}}){
        check(selection.deletionSuccessor(ids.first)==ids.second,"sucessor por ocorrencia, inclusive outro bloco");
        check(selection.deleteItem(ids.first),"exclusao consecutiva");
        check(selection.current()->id=="air","preserva NO AR");
    }
    Timeline multi;
    check(multi.addBlock(block("day1", "2026-11-15", 1435, {"z"})),"ultimo bloco do dia");
    check(multi.addBlock(block("day2", "2026-11-16", 5, {"zz"})),"dia seguinte");
    check(multi.startAt("2026-11-15",1430),"posicionamento na virada");
    check(multi.next() && multi.current()->id=="zz","continuidade 24h pela virada");
    check(!multi.next() && !multi.next(),"sem looping automatico 48h");

    // REV6.11 B3.2: lacuna do dia 28 entre 27 e 29, como no relato do estúdio.
    Timeline gap;
    check(gap.addBlock(block("yesterday","2026-11-27",1425,{"old"})),"ontem");
    check(gap.addBlock(block("tomorrow","2026-11-29",0,{"wrong"})),"amanha");
    check(!gap.startAt("2026-11-28",502),"PLAY bloqueia lacuna civil");
    check(!gap.current() && !gap.hasStarted(),"nenhum audio de outro dia");
    const auto savedToday=block("today","2026-11-28",495,{"right"});
    const auto nextToday=block("today-next","2026-11-28",510,{"right-next"});
    Timeline::SyncReport report;
    check(gap.synchronizeSources({savedToday,nextToday},"2026-11-28",{},report),"sync comum");
    check(gap.blocks().size()==2,"politica comum ainda protege estrutura");
    std::map<std::string,std::set<std::size_t>> pending{{"today",{0}}};
    check(!gap.synchronizeSources({savedToday,nextToday},"2026-11-28",{},report,nullptr,nullptr,false,&pending,false,true),"fonte incompleta bloqueada");
    check(!gap.synchronizeSources({savedToday,nextToday},"2026-11-28",{"today"},report,nullptr,nullptr,false,nullptr,false,true),"historico protegido");
    check(gap.blocks().size()==2,"nenhuma recuperacao parcial");
    check(gap.synchronizeSources({savedToday,nextToday},"2026-11-28",{},report,nullptr,nullptr,false,nullptr,false,true),"recupera hoje ausente");
    check(report.updatedBlocks==2 && gap.blocks().size()==4,"ontem e amanha preservados");
    check(gap.startBlockForTime("2026-11-28",495)==std::optional<std::string>("today"),"consulta horario anterior");
    check(!gap.hasStarted(),"consulta nao inicia");
    check(!gap.startBlockForTime("2026-11-30",502),"consulta sem data nao pula dia");
    check(gap.startAt("2026-11-28",495) && gap.current()->id=="right","iniciar daqui 08h15");
    check(!gap.startAt("2026-11-28",510),"nao reposicionar com AR em andamento");
    check(gap.next() && gap.current()->id=="right-next","continuidade normal do ponto manual");
    gap.stop();
    check(gap.startAt("2026-11-28",502) && gap.current()->id=="right-next","08h22 inicia 08h30 do dia correto");
    gap.stop();
    check(gap.startAt("2026-11-28",1439) && gap.current()->id=="right-next","sem proximo hoje usa ultimo bloco de hoje");
    gap.stop();
    check(!gap.startAt("2026-11-30",502),"sem fallback para ontem");
    check(gap.synchronizeSources({block("extra","2026-11-28",720,{"extra-item"})},"2026-11-28",{},report,nullptr,nullptr,false,nullptr,false,true),"dia existente nao recriado");
    check(gap.blocks().size()==4,"estrutura existente preservada");

    // B3.3: a ocorrencia das 19h45 nao pode impedir a programacao da manha.
    Timeline partial;
    check(partial.addBlock(block("old-day","2026-11-27",1425,{"old-audio"})),"dia anterior");
    check(partial.addBlock(block("next-day","2026-11-29",0,{"next-audio"})),"dia seguinte");
    const auto morning=block("GRADE|2026-11-28|08:30","2026-11-28",510,{"morning-audio"});
    auto evening=block("MAPA|2026-11-28|19:45","2026-11-28",1185,{"missing-audio","valid-ad"});
    evening.type=BlockType::Commercial;
    evening.items[0]={"missing-audio","C001","ITEM PENDENTE - NAO EXECUTAR","",ItemType::Other,0};
    std::map<std::string,std::set<std::size_t>> eveningPending{{evening.id,{0}}};
    check(!partial.synchronizeSources({evening},"2026-11-28",{evening.id},report,nullptr,nullptr,false,&eveningPending,false,true),"historico protegido nao recriado");
    auto invalid=evening;invalid.items[0].path="unsafe.mp3";
    check(!partial.synchronizeSources({morning,invalid},"2026-11-28",{},report,nullptr,nullptr,false,&eveningPending,false,true),"marcador com caminho recusado");
    auto allPending=evening;allPending.items.resize(1);
    check(!partial.synchronizeSources({allPending},"2026-11-28",{},report,nullptr,nullptr,false,&eveningPending,false,true),"dia sem nenhum item resolvido recusado");
    check(partial.blocks().size()==2,"falhas preservam original");
    check(partial.synchronizeSources({morning,evening},"2026-11-28",{},report,nullptr,nullptr,false,&eveningPending,false,true),"recupera hoje mesmo com pendencia distante");
    check(report.updatedBlocks==2 && report.recoveredPendingItems==1,"contagem recuperacao parcial");
    check(partial.blocks().size()==4 && partial.blocks()[2].items[0].path.empty(),"marcador sem caminho e demais datas preservadas");
    check(partial.startAt("2026-11-28",515) && partial.current()->id=="missing-audio","proximo bloco de hoje sem pular data");
    partial.stop();
    check(partial.startAt("2026-11-28",505) && partial.current()->id=="morning-audio","partida matinal correta");
    partial.stop();
    auto resolvedEvening=evening;resolvedEvening.items[0]={"missing-audio","C001","Comercial","ad.mp3",ItemType::Commercial,30};
    check(partial.synchronizeSources({morning,resolvedEvening},"2026-11-28",{},report),"pendencia corrigida pela sincronizacao normal");
    check(partial.blocks()[2].items[0].path=="ad.mp3","arquivo resolvido substitui marcador");

    Timeline large;
    for (int h=0; h<48; ++h) {
        auto b = block("hour-" + std::to_string(h), h<24 ? "2026-11-15" : "2026-11-16", (h%24)*60);
        for (int n=0;n<100;++n) b.items.push_back(item("track-"+std::to_string(h)+"-"+std::to_string(n)));
        check(large.addBlock(std::move(b)),"incluir bloco em 48 horas");
    }
    check(large.startFromBeginning(),"grade grande inicia");
    int advanced=1;
    while (large.next()) ++advanced;
    check(advanced==4800,"4800 itens processados sem pular/reiniciar");
    check(!large.next(),"fim de 48 horas nao reinicia");

    std::cout << "OK: " << checks << " verificacoes C++ (motor de grade; sem Qt e sem audio real)\n";
    return EXIT_SUCCESS;
} catch(const std::exception& e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
}
}
