#include "playlist_rolling_view.hpp"
#include "centralizar.hpp"
#include <iostream>
#include <stdexcept>
#define CHECK(x) do {if(!(x))throw std::runtime_error("ERRO LINHA " + std::to_string(__LINE__) + ": " #x);}while(false)
using namespace catarina;
int main(){
    std::vector<Block> blocks;
    // 72 horas na memoria, a tela abre as proximas 3h, atravessando meia-noite.
    for(int day=17;day<=20;++day){
        for(int hour=0;hour<24;++hour){
            Block b;b.id=std::to_string(day)+"-"+std::to_string(hour);
            b.date="2026-11-"+std::to_string(day);b.minuteOfDay=hour*60;
            for(int i=0;i<20;++i){Item it;it.id=b.id+"-"+std::to_string(i);it.type=ItemType::Music;it.durationSeconds=180;b.items.push_back(it);}
            blocks.push_back(std::move(b));
        }
    }
    const auto base=rollingPlaylistView(blocks,"2026-11-18",21*60+15,
        "2026-11-19",21*60+15,"18-21-5","","",-1,25,3);
    CHECK(base.focus==((24+21)*20+5));
    CHECK(base.first==base.focus-25);
    CHECK(base.last==base.focus+60); // 60*3min=3h, atravessa a virada
    CHECK(blocks[base.last-1==0?0:0].items.size()==20); // nao modificou nada
    // Janela normal: tres itens anteriores, sem reduzir o futuro ou apagar o historico.
    const auto compact=rollingPlaylistView(blocks,"2026-11-18",21*60+15,
        "2026-11-19",21*60+15,"18-21-5","","",-1,kDefaultPlaylistHistoryItems,3);
    CHECK(compact.first==base.focus-3 && compact.focus==base.focus);
    CHECK(compact.last==base.last && compact.total==base.total);
    const auto consulted=rollingPlaylistView(blocks,"2026-11-18",21*60+15,
        "2026-11-19",21*60+15,"18-21-5","","",-1,kDefaultPlaylistHistoryItems+25,3);
    CHECK(consulted.first==base.focus-28 && consulted.total==base.total);
    const auto extended=rollingPlaylistView(blocks,"2026-11-18",21*60+15,
        "2026-11-19",21*60+15,"18-21-5","","",-1,50,5);
    CHECK(extended.first==base.first-25);
    CHECK(extended.last==base.focus+100);
    // During editing keep the original occurrence as the rolling window anchor,
    // even if the real playback advances across a block boundary.
    const auto liveAdvanced=rollingPlaylistView(blocks,"2026-11-18",22*60,
        "2026-11-19",22*60,"18-22-0","","",-1,25,3);
    const auto held=rollingPlaylistView(blocks,"2026-11-18",22*60,
        "2026-11-19",22*60,"18-21-5","","",-1,25,3);
    CHECK(held.focus==base.focus && held.first==base.first && held.last==base.last);
    CHECK(liveAdvanced.focus>held.focus && liveAdvanced.first>held.first);
    // Consulta manual 04:00 do dia seguinte, independente de NO AR.
    const auto manual=rollingPlaylistView(blocks,"2026-11-18",21*60+15,
        "2026-11-19",21*60+15,"18-21-5","","2026-11-19",4*60,25,3);
    CHECK(manual.focus==((2*24+4)*20));
    CHECK(manual.first==manual.focus-25);
    CHECK(manual.last==manual.focus+60);
    // A partir de 20:30 de amanha, nada depois de 21:15 entra (horizonte +24h).
    const auto nearEnd=rollingPlaylistView(blocks,"2026-11-18",21*60+15,
        "2026-11-19",21*60+15,"","","2026-11-19",20*60,25,5);
    CHECK(nearEnd.focus==(2*24+20)*20);
    CHECK(nearEnd.last==(2*24+22)*20); // bloco 21:00 ainda entra, 22:00 nao
    // Sem NO AR: ponto inicial proximo do relogio, sem exibir dia anterior inteiro.
    const auto stopped=rollingPlaylistView(blocks,"2026-11-18",8*60+15,
        "2026-11-19",8*60+15,"","","",-1,25,3);
    CHECK(stopped.focus==(24+9)*20);
    // Duração útil substitui a original no cálculo da janela visual.
    std::unordered_map<std::string,int> util{{"18-21-5",600}};
    const auto marked=rollingPlaylistView(blocks,"2026-11-18",21*60+15,
        "2026-11-19",21*60+15,"18-21-5","","",-1,25,3,util);
    CHECK(marked.last==base.last-2); // +7min no primeiro = menos musicas
    // Lista muito grande: a janela nao materializa 1000 linhas no QTableWidget.
    CHECK(base.last-base.first<=110);
    std::cout<<"R4: rolling 24h, 25 historicos, 3h, expansao e virada: OK\n";
}
