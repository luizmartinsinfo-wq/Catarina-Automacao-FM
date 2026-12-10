#include "timeline.hpp"
#include "playlist_rolling_view.hpp"
#include "centralizar.hpp"
#include <stdexcept>
#include <string>
#include <vector>
#include <iostream>
using namespace catarina;
#define CHECK(x) do { if(!(x)) throw std::runtime_error(std::string("R21L falhou na linha ")+std::to_string(__LINE__)+": " #x); } while(false)
int main(){
    Timeline timeline;
    Block block;
    block.id="GRADE-20-21";
    block.date="2026-11-20";
    block.minuteOfDay=21*60;
    block.type=BlockType::Musical;
    for(char c='a';c<='p';++c){
        Item item;
        item.id=std::string(1,c);
        item.title="Audio "+item.id;
        item.type=ItemType::Music;
        item.durationSeconds=180;
        block.items.push_back(item);
    }
    CHECK(timeline.addBlock(block));
    CHECK(timeline.startFromBeginning());
    for(int i=0;i<6;++i)CHECK(timeline.next());
    CHECK(timeline.current() && timeline.current()->id=="g");
    CHECK(timeline.upcoming() && timeline.upcoming()->id=="h");
    // A janela mostra EXATAMENTE seis itens anteriores ao AGORA.
    auto view=rollingPlaylistView(timeline.blocks(),"2026-11-20",21*60,
        "2026-11-21",21*60,"g","","",-1,6,3);
    CHECK(view.focus==6);
    CHECK(view.first==0);
    CHECK(view.last>view.focus);
    // Trocar a faixa PRÓXIMO com a seguinte sem mover o áudio em execução.
    CHECK(timeline.moveItem("h","GRADE-20-21","i",InsertSide::After));
    CHECK(timeline.current()->id=="g");
    CHECK(timeline.upcoming()->id=="i");
    CHECK(!timeline.moveItem("g","GRADE-20-21","j",InsertSide::After));
    CHECK(!timeline.deleteItem("f"));
    CHECK(!timeline.deleteItem("g"));
    CHECK(timeline.moveItem("h","GRADE-20-21","i",InsertSide::Before));
    CHECK(timeline.upcoming()->id=="h");
    // O algoritmo de centralização respeita a contagem, ignora cabeçalhos.
    std::vector<CentralizarRow> rows;
    rows.push_back({false,28}); // cabeçalho do bloco
    for(int i=0;i<16;++i)rows.push_back({true,i==6?92:(i==7?73:29)});
    const int top=centralizarScrollTop(rows,7,620,6);
    CHECK(top>=0);
    CHECK(top<7*29+28);
    std::cout<<"R21L: 6 anteriores, cartão na linha, próximo editável, agora protegido: OK\n";
}
