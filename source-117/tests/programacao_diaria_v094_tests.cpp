#include "timeline.hpp"
#include <cstdlib>
#include <iostream>
#include <set>
#include <string>
#include <vector>

using namespace catarina;
static void check(bool ok,const char* description){
    if(!ok){std::cerr<<"V094 FALHOU: "<<description<<'\n';std::abort();}
}
static Block b(std::string date,int minute,BlockType type,std::string title){
    const std::string name=(type==BlockType::Commercial?"MAPA":"GRADE");
    Block block;
    block.date=std::move(date);block.minuteOfDay=minute;block.type=type;
    block.id=name+"|"+block.date+"|"+std::to_string(minute);
    block.label=name;
    Item item; item.id=block.id+"#0";item.code=title;item.title=title;
    item.path="/audios/"+title; item.type=type==BlockType::Commercial?ItemType::Commercial:ItemType::Music;
    block.items.push_back(item);
    return block;
}
static const Block* get(const Timeline& t,const std::string& id){
    for(const auto& x:t.blocks())if(x.id==id)return &x;
    return nullptr;
}
int main(){
    const std::string hoje="2026-11-16", amanha="2026-11-17", depois="2026-11-18";
    Timeline t;
    auto h=b(hoje,540,BlockType::Musical,"no_ar");
    auto h2=b(hoje,600,BlockType::Musical,"proximo");
    auto a=b(amanha,540,BlockType::Musical,"MUSIC_1");
    auto aMap=b(amanha,540,BlockType::Commercial,"C001_V1");
    auto d=b(depois,600,BlockType::Commercial,"C004");
    for(const auto& x:{h,h2,a,aMap,d})check(t.addBlock(x),"inicio");
    check(t.startAt(hoje,540),"inicio relogio apenas uma vez");
    const auto onAir=t.current()->id;
    const auto rev=t.revision();
    std::string err;
    auto replacement=b(amanha,540,BlockType::Musical,"VINHETA_NO_LUGAR_DE_MUSICA");
    auto newMap=b(amanha,540,BlockType::Commercial,"C001_V2");
    auto additional=b(amanha,720,BlockType::Musical,"CHAMADA");
    const auto tomorrowBlocks=std::vector<Block>{additional,replacement,newMap};
    check(!t.replaceFutureDay(hoje,hoje,tomorrowBlocks,{},true,err),"hoje nunca pode ser refeito");
    check(t.revision()==rev,"hoje rejeitado nao altera estado");
    check(t.replaceFutureDay(amanha,hoje,tomorrowBlocks,{},false,err),"amanha pode ser reorganizado");
    check(t.current()->id==onAir,"audio no ar preservado");
    check(get(t,h.id)&&get(t,h2.id)&&get(t,d.id),"outras datas preservadas");
    check(get(t,a.id)->items[0].code=="VINHETA_NO_LUGAR_DE_MUSICA", "tipo do audio pode mudar pela grade");
    check(t.blocks()[2].id==newMap.id,"MAPA antes da GRADE no mesmo horario");
    const auto after=t.revision();
    check(t.replaceFutureDay(amanha,hoje,tomorrowBlocks,{},false,err),"reler programa identico");
    check(t.revision()==after,"releitura sem mudancas nao gera revisao");
    check(!t.replaceFutureDay(amanha,hoje,{replacement,replacement}, {},true,err),"blocos duplicados rejeitados");
    check(!t.replaceFutureDay(amanha,hoje,{replacement}, {},true,err),"MAPA ausente rejeitado");
    check(!t.replaceFutureDay(amanha,hoje,{}, {},true,err),"data vazia rejeitada");
    check(t.revision()==after,"falhas nao mexem na playlist");
    check(t.deleteItem(additional.items[0].id),"operador exclui futuro");
    std::set<std::string> protectedIds={additional.id};
    const auto afterDelete=t.revision();
    check(!t.replaceFutureDay(amanha,hoje,tomorrowBlocks,protectedIds,false,err),"atualizacao automatica nao desfaz edicao");
    check(t.revision()==afterDelete,"sem item fantasma no modo automatico");
    check(get(t,additional.id)->items.empty(),"exclusao preservada");
    check(t.replaceFutureDay(amanha,hoje,tomorrowBlocks,protectedIds,true,err),"regeneracao explicita autorizada");
    check(get(t,additional.id)->items.size()==1,"regeneracao aprovada refaz data futura");
    // Ao virar a meia-noite, amanha vira hoje e nao pode ser refeito mais.
    check(!t.replaceFutureDay(amanha,amanha,tomorrowBlocks,{},true,err),"meia-noite fecha data");
    const auto old=t.blocks();
    // Regerar uma data futura nao remove outras datas nem troca o item no ar.
    auto dayAfterGrade=b(depois,240,BlockType::Musical,"MUSIC_18");
    auto dayAfterMap=b(depois,245,BlockType::Commercial,"C020");
    check(t.replaceFutureDay(depois,hoje,{dayAfterGrade,dayAfterMap},{},false,err),"48h/dias futuros");
    check(t.current()->id==onAir && get(t,h2.id),"execucao e proxima musica intactas");
    check(!get(t,d.id),"bloco antigo futuro removido na substituicao integral");
    check(get(t,dayAfterGrade.id)&&get(t,dayAfterMap.id),"novo dia gerado");
    check(t.next() && t.current()->code=="proximo","ordem real nao se reposiciona");
    std::cout<<"Catarina V0.9.4: programacao por data / hoje protegido / regeneracao futura OK\n";
}
