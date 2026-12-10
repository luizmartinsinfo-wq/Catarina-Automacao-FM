#include "radio_programs.hpp"
#include <cassert>
#include <iostream>
using namespace catarina;
using namespace catarina::radio;
static Block block(const std::string& date,int minute,const std::string& id){
    Block b;b.id=id;b.date=date;b.minuteOfDay=minute;b.type=BlockType::Musical;
    b.items={{"music-"+id,"001","Musica", "/tmp/musica.mp3",ItemType::Music,100}};
    return b;
}
static void check(bool x,const char* what){if(!x){std::cerr<<what<<'\n';std::abort();}}
int main(){
    auto a=parseScheduledFilename("22111500A.mp3");
    auto b=parseScheduledFilename("22111500b_Chamada da tarde.MP3");
    check(a&&b,"Formato A/B deve ser aceito");
    check(a->day==22&&a->month==11&&a->minuteOfDay==900&&a->position=='A',"A 15h");
    check(b->position=='B'&&b->minuteOfDay==900,"B 15h");
    check(!parseScheduledFilename("22111560A.mp3"),"minutos invalidos");
    check(!parseScheduledFilename("31111500A.mp3"),"dia invalido");
    check(!parseScheduledFilename("22111500C.mp3"),"posicao invalida");
    check(!parseScheduledFilename("22111500A.mp3.part"),"arquivo inacabado");
    Program ac;ac.code="AC";ac.name="Acorda Catarina";ac.startMinute=300;ac.endMinute=480;
    Program cm;cm.code="CM";cm.startMinute=840;cm.endMinute=1080;
    check(findProgram({ac,cm},"2026-11-22",360)->code=="AC","AC 6h");
    check(findProgram({ac,cm},"2026-11-22",900)->code=="CM","CM 15h");
    check(findProgram({ac,cm},"2026-11-22",480)==nullptr,"8h nao eh AC");
    check(!overlapsWeekly(ac,cm),"sem conflito");
    Program clash=cm;clash.startMinute=470;check(overlapsWeekly(ac,clash),"sobreposicao");
    Program night;night.code="N";night.startMinute=1320;night.endMinute=120;night.daysMask=1u<<0;
    check(covers(night,"2026-11-22",1380),"domingo 23h");
    check(covers(night,"2026-11-23",60),"segunda 1h no programa de domingo");
    check(!covers(night,"2026-11-24",60),"terça 1h nao deve tocar");
    Timeline t;
    check(t.addBlock(block("2026-11-22",880,"GRADE|14:40")),"bloco anterior");
    check(t.addBlock(block("2026-11-22",900,"GRADE|15:00")),"bloco 15h");
    check(t.addBlock(block("2026-11-22",920,"GRADE|15:20")),"bloco seguinte");
    const std::vector<VoiceFile> files={
       {"C:/LOC/22111500A.mp3","22111500A.mp3"},
       {"C:/LOC/22111500B.mp3","22111500B.mp3"}};
    auto r=insertScheduledVoices(t,files,"2026-11-22");
    check(r.inserted==2,"A e B entraram");
    const auto& at=t.blocks()[1].items;
    check(at.size()==3&&at[0].title=="22111500A.mp3"&&at[1].code=="001"&&at[2].title=="22111500B.mp3", "posicoes primeiro ultimo");
    r=insertScheduledVoices(t,files,"2026-11-22");
    check(r.inserted==0&&r.alreadyPresent==2,"segunda varredura idempotente");
    check(t.startAt("2026-11-22",880),"startAt");
    check(t.current() && t.current()->code=="001","NO AR sem alteracao");
    const auto before=t.blocks()[0].items.size();
    r=insertScheduledVoices(t,{{"C:/LOC/22111440A.mp3","22111440A.mp3"}},"2026-11-22");
    check(!r.inserted&&t.blocks()[0].items.size()==before,"Nao inserir no AR ou historico");
    check(t.current()->code=="001","NO AR preservado");
    const std::vector<VoiceFile> lateB={{"C:/LOC/22111440B.mp3","22111440B.mp3"}};
    const auto playingId=t.current()->id;
    r=insertScheduledVoices(t,lateB,"2026-11-22");
    check(r.inserted==1 && t.blocks()[0].items.back().title=="22111440B.mp3","B entra no bloco atual");
    check(t.current()->id==playingId,"B nao muda o NO AR");
    check(insertScheduledVoices(t,lateB,"2026-11-22").alreadyPresent==1,"B nao duplica");
    check(insertScheduledVoices(t,{{"C:/LOC/22111440B_Nova.mp3","22111440B_Nova.mp3"}},"2026-11-22").conflicts==1,"Nao duplica slot com outro nome");
    check(t.next(),"avanca para B");
    check(t.next(),"avanca para proximo bloco");
    check(!insertScheduledVoices(t,{{"C:/LOC/22111440A_Nova.mp3","22111440A_Nova.mp3"}},"2026-11-22").inserted,"historico intacto");
    // sem ano no arquivo: nao bloquear agenda do ano seguinte, por decisao do operador.
    Timeline future;
    check(future.addBlock(block("2027-11-22",900,"GRADE|2027-15:00")),"bloco ano novo");
    check(insertScheduledVoices(future,files,"2027-11-22").inserted==2,"sem bloqueio por ano");
    Timeline ambiguous;ambiguous.addBlock(block("2026-11-22",900,"B"));
    auto conflict=insertScheduledVoices(ambiguous,{
        {"C:/LOC/22111500A_X.mp3","22111500A_X.mp3"},
        {"C:/LOC/22111500A_Y.mp3","22111500A_Y.mp3"}},"2026-11-22");
    check(conflict.inserted==0&&conflict.conflicts==2,"recusar duas aberturas sem escolher ao acaso");
    std::cout<<"R21Z16: programas e locucoes A/B OK\n";
}
