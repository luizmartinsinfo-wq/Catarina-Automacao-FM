#include "daily_contract.hpp"
#include <cstdlib>
#include <iostream>
#include <set>
#include <string>
#include <vector>
using namespace catarina;
static void require(bool ok,const char* what){
    if(!ok){std::cerr<<"V095 FAIL: "<<what<<'\n';std::abort();}
}
static Block make(const std::string& date,int minute,BlockType type,const std::string& n) {
    Block b;b.id="B_"+n;b.date=date;b.minuteOfDay=minute;b.type=type;b.label=n;
    b.items.push_back({"I_"+n,n,n,"/fake/"+n,ItemType::Music,10});
    return b;
}
int main() {
    Timeline t;
    const std::string hoje="2026-11-16",amanha="2026-11-17",depois="2026-11-18";
    auto current=make(hoje,540,BlockType::Musical,"onair");
    auto future=make(hoje,570,BlockType::Musical,"future");
    auto map=make(amanha,540,BlockType::Commercial,"C001_A");
    auto grade=make(amanha,540,BlockType::Musical,"MUSIC_A");
    auto empty=make(depois,600,BlockType::Musical,"empty");empty.items.clear();
    for(const auto& b:{current,future,map,grade,empty})require(t.addBlock(b),"add");
    std::string err;
    auto daylist=daily::split(t,err);
    require(err.empty() && daylist.size()==3,"separa tres dias");
    require(daylist[1].blocks.size()==2 && daylist[2].blocks[0].items.empty(),"preserva grupo e vazio");
    require(t.startAt(hoje,540),"AR inicial");
    const auto onair=t.current()->id;
    require(t.deleteItem(future.items[0].id),"exclusao no bloco futuro hoje");
    auto days=daily::split(t,err);
    require(days[0].blocks[1].items.empty(),"exclusao salva como tombstone implicito");
    require(days[1].blocks[0].items.size()==1,"amanha continua independente");
    // Fonte antiga nao pode apagar bloco futuro editado manualmente.
    Timeline::SyncReport report;
    require(t.synchronizeSources({future},hoje,{future.id},report),"protecao do dia atual");
    require(daily::split(t,err)[0].blocks[1].items.empty(),"item nao reaparece");
    auto newG=make(amanha,540,BlockType::Musical,"VINHETA_NO_LUGAR_DE_MUSIC");
    auto newC=make(amanha,540,BlockType::Commercial,"C001_B");
    require(t.replaceFutureDay(amanha,hoje,{newC,newG},{},false,err),"regeneracao futura");
    require(t.current()->id==onair,"audio no ar inalterado");
    require(daily::split(t,err)[0].blocks[1].items.empty(),"hoje nao sofre regeneracao");
    require(daily::split(t,err)[1].blocks[0].items[0].code=="C001_B","amanha pode mudar");
    require(!t.replaceFutureDay(hoje,hoje,{newC,newG},{},true,err),"hoje imutavel por data");
    require(!t.replaceFutureDay(amanha,amanha,{newC,newG},{},true,err),"virada bloqueia dia atual");
    // Rodizio entre dois comerciais e independente das mudancas do dia atual.
    require(t.next(),"proximo apos bloco atual");
    require(t.current()->id==newC.items[0].id,"bloco vazio ignorado e executa mapa real");
    std::cout<<"Catarina V0.9.5: contrato dos dias/identidades/antifantasma aprovado\n";
}
