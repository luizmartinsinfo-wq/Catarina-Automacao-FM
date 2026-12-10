#include "timeline.hpp"
#include "operational_window.hpp"
#include <cassert>
#include <iostream>
using namespace catarina;
int main(){
    Timeline t;
    Block b{"grade","2026-11-19",1150,BlockType::Musical,"GRADE",{
        {"m1","M1","MUSICA 1","m1.mp3",ItemType::Music,240},
        {"txt","TXT","BOLETIM","Boletim.txt",ItemType::Txt,0},
        {"m2","M2","MUSICA 2","m2.mp3",ItemType::Music,200}}};
    Block mapa{"mapa","2026-11-19",1160,BlockType::Commercial,"MAPA",{
        {"c1","C1","COMERCIAL","c1.mp3",ItemType::Commercial,35}}};
    assert(t.addBlock(b));assert(t.addBlock(mapa));assert(t.startFromBeginning());
    auto before=mix::operationalWindow(t,"m1",3,true);
    assert(before.items.size()==1 && before.items[0].id=="m1");
    assert(before.stopReason.find("TXT")!=std::string::npos ||
           before.stopReason.find("PAUSA")!=std::string::npos);
    assert(t.insertItem("grade",{"mx","MX","VINHETA","mx.mp3",ItemType::Vinheta,7},"txt",InsertSide::After));
    assert(t.next() && t.current()->type==ItemType::Txt);
    // A mini playlist e uma etapa manual: o nucleo nunca avanca pelo relogio.
    assert(t.current()->id=="txt");
    assert(mix::operationalWindow(t,"txt",2,true).items.empty());
    assert(t.next() && t.current()->id=="mx");
    const auto after=mix::operationalWindow(t,"mx",3,true);
    assert(after.items.size()==3 && after.items[0].id=="mx" &&
           after.items[1].id=="m2" && after.items[2].id=="c1");
    std::cout<<"LEITURA R18: TXT nao mistura no deck, nao pula sozinho, edicao futura preservada, retoma GRADE/MAPA.\n";
    return 0;
}
