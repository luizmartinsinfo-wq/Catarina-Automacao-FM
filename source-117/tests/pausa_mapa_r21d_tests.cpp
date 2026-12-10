#include "timeline.hpp"
#include "drop_position.hpp"
#include "operational_window.hpp"
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>
using namespace catarina;
using namespace catarina::mix;
static int checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) { std::cerr << "FALHOU " << __LINE__ << ": " << #x << "\n"; return EXIT_FAILURE; } } while(0)
static Item audio(std::string id, ItemType type = ItemType::Commercial){
    return Item{id, "", id, id+".mp3", type, 30};
}
static Item pause(std::string id){return Item{id,"","PAUSA PROGRAMADA","",ItemType::Pause,0};}
static Block block(std::string id, int minute, BlockType type, std::vector<Item> items){
    return Block{id, "2026-11-20", minute, type, id, std::move(items)};
}
int main(){
    Timeline t;
    CHECK(t.addBlock(block("G",600,BlockType::Musical,{audio("m",ItemType::Music)})));
    CHECK(t.addBlock(block("MAPA",630,BlockType::Commercial,{audio("c1"),audio("c2"),audio("c3")})));
    CHECK(t.addBlock(block("G2",660,BlockType::Musical,{audio("m2",ItemType::Music)})));
    CHECK(t.startFromBeginning() && t.current()->id=="m");
    // Vinha de uma das linhas do mapa: parte superior de COMERCIAL 2.
    std::vector<DropRow> rows={
        {DropRowKind::BlockHeader,"G",""},{DropRowKind::Item,"G","m"},
        {DropRowKind::BlockHeader,"MAPA",""},
        {DropRowKind::Item,"MAPA","c1"},
        {DropRowKind::Item,"MAPA","c2"},
        {DropRowKind::Item,"MAPA","c3"},
        {DropRowKind::BlockHeader,"G2",""},{DropRowKind::Item,"G2","m2"}
    };
    auto dst=resolveDropPosition(rows,4,false);
    CHECK(dst && dst->blockId=="MAPA" && dst->anchorId=="c2" && dst->side==InsertSide::Before);
    CHECK(t.insertItem(dst->blockId,pause("p1"),dst->anchorId,dst->side));
    CHECK(t.blocks()[1].items.size()==4 && t.blocks()[1].items[0].id=="c1");
    CHECK(t.blocks()[1].items[1].id=="p1" && t.blocks()[1].items[2].id=="c2");
    // Mixer pode tocar musica -> spot 1, mas NAO deve pre-carregar o spot 2.
    const auto first=operationalWindow(t,"m",16,true);
    CHECK(first.items.size()==2 && first.items.back().id=="c1");
    CHECK(first.stopReason.find("PAUSA")!=std::string::npos);
    CHECK(t.next() && t.current()->id=="c1");
    CHECK(t.next() && t.current()->type==ItemType::Pause);
    CHECK(t.upcoming() && t.upcoming()->id=="c2");
    CHECK(!t.deleteItem("p1")); // PAUSA NO AR: historico protegido.
    CHECK(t.next() && t.current()->id=="c2");
    // Em uma outra simulacao, soltar na METADE INFERIOR do ultimo comercial.
    Timeline edit;
    CHECK(edit.addBlock(block("M",700,BlockType::Commercial,{audio("a"),audio("b")})));
    auto row2=resolveDropPosition({{DropRowKind::BlockHeader,"M",""},
        {DropRowKind::Item,"M","a"},{DropRowKind::Item,"M","b"}},2,true);
    CHECK(row2 && row2->anchorId=="b" && row2->side==InsertSide::After);
    CHECK(edit.insertItem(row2->blockId,pause("pause-tail"),row2->anchorId,row2->side));
    CHECK(edit.blocks()[0].items.back().id=="pause-tail");
    CHECK(edit.startFromBeginning());
    auto window=operationalWindow(edit,"a",10,true);
    CHECK(window.items.size()==2 && window.items.back().id=="b");
    CHECK(edit.next() && edit.current()->id=="b");
    CHECK(edit.next() && edit.current()->type==ItemType::Pause);
    // Cabecalho do MAPA: inserir antes do primeiro spot.
    Timeline header;
    CHECK(header.addBlock(block("M2",710,BlockType::Commercial,{audio("x"),audio("y")})));
    auto top=resolveDropPosition({{DropRowKind::BlockHeader,"M2",""},
                                  {DropRowKind::Item,"M2","x"},{DropRowKind::Item,"M2","y"}},0,false);
    CHECK(top && top->blockId=="M2" && top->anchorId=="x");
    CHECK(header.insertItem(top->blockId,pause("p-head"),top->anchorId,top->side));
    CHECK(header.startFromBeginning() && header.current()->type==ItemType::Pause);
    CHECK(operationalWindow(header,"p-head",5,true).items.empty());
    // MAPA vazio: arrastar e persistir no final do bloco, sem depender de itens.
    Timeline empty;
    CHECK(empty.addBlock(block("E",720,BlockType::Commercial,{})));
    const auto where=resolveDropPosition({{DropRowKind::BlockHeader,"E",""},
        {DropRowKind::EmptyBlock,"E",""}},1,true);
    CHECK(where && where->blockId=="E" && where->anchorId.empty());
    CHECK(empty.insertItem(where->blockId,pause("p-empty"),where->anchorId,where->side));
    CHECK(empty.blocks()[0].items.size()==1 && empty.blocks()[0].items[0].type==ItemType::Pause);
    // Colocar uma PAUSA existente em outra posicao da propria linha comercial.
    edit.stop(); // interrompe playback antes de mover a PAUSA
    CHECK(edit.moveItem("pause-tail","M","b",InsertSide::Before));
    CHECK(edit.blocks()[0].items[1].type==ItemType::Pause);
    std::cout<<"PASSOU: "<<checks<<" validacoes PAUSA em MAPA, drop posicional, barreira e protecao do AR\n";
    return EXIT_SUCCESS;
}
