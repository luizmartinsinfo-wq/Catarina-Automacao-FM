#include "audio_clock.hpp"
#include "marker_timing.hpp"
#include "playlist_mix_lab.hpp"
#include <iostream>
#include <cstdlib>
using namespace catarina;
using namespace catarina::mix;
#define CHECK(x) do{if(!(x)){std::cerr<<"Falhou: "<<#x<<" linha "<<__LINE__<<"\n";return EXIT_FAILURE;}}while(false)
int main(){
    // 1. Sem cue iniciado, tempo de parede dispara o primeiro audio.
    CHECK(audibleTimelineTime(0,13,false,{})==13);
    // 2. Decoder demora a iniciar: nao consumir 2 s de crossfade em silencio.
    CHECK(audibleTimelineTime(0,1500,true,{{0,0,10000,false,false}})==0);
    CHECK(audibleTimelineTime(0,1800,true,{{0,300,10000,true,false}})==300);
    // 3. Deck A progride, e B inicia quando faltam 2 s do AUDIO real.
    CHECK(audibleTimelineTime(7800,9000,true,{{0,8000,10000,true,false}})==8000);
    // 4. Dois decks tocando juntos: o tempo nao retrocede para o comeco de B.
    CHECK(audibleTimelineTime(8000,10000,true,{{0,8700,10000,true,false},
        {8000,300,11000,true,false}})==8700);
    // 5. Deck A acabou, B ainda em buffer: manter o tempo monotônico.
    CHECK(audibleTimelineTime(9900,11200,true,{{0,0,10000,false,true},
        {8000,0,11000,false,false}})==10000);
    CHECK(audibleTimelineTime(10000,11500,true,{{8000,2500,11000,true,false}})==10500);
    // 6. MIX de saida no final util nao desliga o perfil global de crossfade.
    std::string err;
    AudioMarkers end{"MUSICA_A",0,10000,10000,std::nullopt,std::nullopt};
    auto a=playbackWindow(end,12000,err);
    auto b=playbackWindow(std::nullopt,12000,err);
    CHECK(a&&b);
    auto global=Profile{Style::Crossfade,2000,0,2000,2000};
    auto rule=operationalIncomingProfile(ItemType::Music,ItemType::Music,
      "GRADE-1","GRADE-2",*a,*b,global);
    CHECK(rule.style==Style::Crossfade&&rule.overlapMs==2000);
    std::vector<LabItem> tracks{{"A",ItemType::Music,a->durationMs,global},
                                {"B",ItemType::Music,b->durationMs,rule}};
    auto plan=planPlaylistMix(tracks,false,err);
    CHECK(plan && plan->cues[1].startMs==8000 && plan->peakActive==2);
    // 7. MIX explicito anterior ao final segue prioritario ao perfil global.
    end.mixPointMs=7000;a=playbackWindow(end,12000,err);
    CHECK(a);
    rule=operationalIncomingProfile(ItemType::Music,ItemType::Music,
      "GRADE-1","GRADE-1",*a,*b,global);
    CHECK(rule.style==Style::Crossfade&&rule.overlapMs==3000);
    // 8. Vinheta continua seca.
    rule=operationalIncomingProfile(ItemType::Music,ItemType::Vinheta,
      "GRADE-1","GRADE-1",*a,*b,global);
    CHECK(rule.style==Style::Sequential && rule.overlapMs==0);
    std::cout<<"R9: relogio de audio, mix no final e vinheta seca: OK\n";
    return 0;
}
