#include "timeline.hpp"
#include "operational_window.hpp"
#include "prefetch_guard.hpp"
#include <iostream>
#include <stdexcept>
#include <string>
using namespace catarina;
using namespace catarina::mix;
static void check(bool ok,const char* what){if(!ok)throw std::runtime_error(what);}
static Item item(std::string id,ItemType type=ItemType::Music){
    return {id,"",id,id+".mp3",type,180};
}
int main(){try{
    Timeline t;
    Block g{"g","2026-11-18",480,BlockType::Musical,"Grade",{item("noar"),item("proxima"),item("m3"),item("m4"),item("m5")},false};
    Block m{"mapa","2026-11-18",490,BlockType::Commercial,"Mapa",{item("c1",ItemType::Commercial),item("c2",ItemType::Commercial)},false};
    check(t.addBlock(g),"add grade");check(t.addBlock(m),"add mapa");
    check(t.startFromBeginning(),"start");
    auto initial=operationalWindow(t,"noar",2,true);
    check(initial.items.size()==2,"only on-air + next");
    check(t.protectQueuedIds({"noar","proxima"}),"protect current decks");
    check(t.moveItem("proxima","g","m4",InsertSide::After),"next queued can be moved");
    check(t.deleteItem("proxima"),"next queued can be erased");
    check(t.moveItem("m5","g","m3",InsertSide::Before),"far future reorder allowed");
    check(t.deleteItem("m4"),"far future erase allowed");
    check(t.insertItem("g",item("novo"),"m3",InsertSide::After),"future insert allowed");
    check(t.moveItem("c2","mapa","c1",InsertSide::Before),"future MAPA edit allowed");
    check(t.current()->id=="noar","noar preserved");
    check(t.upcoming()->id=="m5","next reprogrammed");
    check(shouldPrefetchDeck(0,2,100000)==false,"normal music does not reserve more");
    check(shouldPrefetchDeck(1,2,100000)==true,"next deck prefetch when it starts");
    check(shouldPrefetchDeck(0,2,6000)==true,"short incoming vinheta prefetch ahead");
    check(shouldPrefetchDeck(0,3,6000)==false,"vinheta guard capped at two futures");
    check(shouldPrefetchDeck(0,3,120000)==false,"long music guard capped at one future");
    check(t.next()&&t.current()->id=="m5","new next transition allowed");
    check(t.protectQueuedIds({"noar","m5","m3"}),"protect newly prepared next");
    check(!t.deleteItem("m5"),"now playing protected");
    check(t.deleteItem("m3"),"prepared next remains editable");
    check(t.insertItem("g",item("substituta"),"novo",InsertSide::Before),"insert replacing next");
    check(t.upcoming()->id=="substituta","replacement is next");
    std::cout<<"PASSOU: R8 edicao futura sem interromper ID no ar, janela de pre-carga e MAPA\n";
    return 0;
 }catch(const std::exception& ex){std::cerr<<ex.what()<<"\n";return 1;}}
