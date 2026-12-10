#include "marker_timing.hpp"
#include "timeline.hpp"
#include <iostream>
#include <stdexcept>
#include <unordered_map>
using namespace catarina;
using namespace catarina::mix;
void check(bool ok,const char* reason){if(!ok)throw std::runtime_error(reason);}
int main(){try{
    std::string err;
    auto raw=playbackWindow(std::nullopt,180000,err);
    check(raw&&raw->beginMs==0&&raw->durationMs==180000,"Sem marcas mexeu no audio");
    AudioMarkers m;m.recordId="CAT-01";m.usefulStartMs=1200;m.usefulEndMs=158900;m.mixPointMs=156800;
    auto w=playbackWindow(m,180000,err);
    check(w&&w->beginMs==1200&&w->endMs==158900&&w->durationMs==157700,"Janela incorreta");
    check(estimatedUsefulSeconds(m,180000).value_or(0)==158,"ETA util invalida");
    Profile music{Style::Crossfade,2000,0,2000,2000};
    auto transition=traditionalIncomingProfile(ItemType::Music,ItemType::Music,*w,music);
    check(transition.style==Style::Crossfade&&transition.overlapMs==2100,"MIX musical ignorado");
    Profile bridge{Style::Bridge,4000,0,0,0};
    auto vinheta=traditionalIncomingProfile(ItemType::Music,ItemType::Vinheta,*w,bridge);
    check(vinheta.style==Style::Sequential&&vinheta.overlapMs==0,"Ponte nao bloqueada");
    check(traditionalIncomingProfile(ItemType::Music,ItemType::Commercial,*w,music).style==Style::Sequential,"Comercial com crossfade");
    check(traditionalIncomingProfile(ItemType::Vinheta,ItemType::Music,*w,music).style==Style::Sequential,"Vinheta sobrepoe musica");
    m.usefulEndMs.reset();m.mixPointMs.reset();
    check(playbackWindow(m,180000,err)->endMs==180000,"Sem final util cortou audio");
    check(!estimatedUsefulSeconds(m,std::nullopt),"Tempo desconhecido inventado");
    m.usefulEndMs=181000;check(!playbackWindow(m,180000,err),"Aceitou final fora do arquivo");
    m.usefulEndMs=158900;m.mixPointMs=159000;
    check(!playbackWindow(m,180000,err),"Aceitou mix depois do final");
    Timeline t;Block b;b.id="G";b.date="2026-11-18";b.minuteOfDay=60;
    Item a;a.id="A";a.path="/a.mp3";a.type=ItemType::Music;a.durationSeconds=180;
    Item v=a;v.id="V";v.type=ItemType::Vinheta;v.durationSeconds=7;
    Item c=a;c.id="C";c.durationSeconds=220;
    Item p;p.id="P";p.type=ItemType::Pause;
    Item d=a;d.id="D";
    b.items={a,v,c,p,d};check(t.addBlock(b)&&t.startFromBeginning(),"GRADE nao abriu");
    const auto rev=t.revision();
    const auto eta=t.estimateUpcoming(30,{{"V",5},{"C",158}});
    check(eta.size()==4&&eta[0].secondsFromNow==30&&eta[1].secondsFromNow==35&&eta[2].secondsFromNow==193,"ETA incorreta");
    check(!eta[3].secondsFromNow,"PAUSA deveria barrar ETA");
    check(t.current()->id=="A"&&t.revision()==rev,"ETA mudou a grade operacional");
    std::cout<<"V0.16.2: janela util, MIX, vinheta, MAPA, PAUSA e ETA OK\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
