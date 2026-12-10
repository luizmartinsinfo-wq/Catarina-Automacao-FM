#include "mix_policy.hpp"
#include "marker_timing.hpp"
#include <iostream>
#include <cassert>
using namespace catarina;
using namespace catarina::mix;
#define CHECK(expr) do{if(!(expr)){std::cerr<<"R21Z18B FAILED line "<<__LINE__<<": "<<#expr<<"\n";return 1;}}while(false)
int main(){
    Globals g;
    CHECK(g.locucao.style==Style::DryOverlap);
    CHECK(g.locucao.overlapMs==1800);
    CHECK(g.horaCerta.style==Style::DryOverlap);
    CHECK(g.horaCerta.overlapMs==2000);
    std::string reason;
    CHECK(validProfile(g.locucao,reason));
    CHECK(validProfile(g.horaCerta,reason));
    PlaybackWindow voice{0,6500,6500};
    PlaybackWindow music{0,180000,180000};
    auto automatic=operationalOutgoingProfile(ItemType::Tts,ItemType::Music,voice,music,g.locucao);
    CHECK(automatic.style==Style::DryOverlap && automatic.overlapMs==1800);
    auto final=operationalOutgoingProfile(ItemType::Other,ItemType::Music,voice,music,g.horaCerta);
    CHECK(final.overlapMs==2000);
    voice.mixAtMs=5900; // MIX SAIDA do ultimo MIN => apenas 0,6s, substitui 2s globais
    final=operationalOutgoingProfile(ItemType::Other,ItemType::Music,voice,music,g.horaCerta);
    CHECK(final.overlapMs==600);
    voice.mixAtMs.reset();music.mixInDurationMs=250;
    final=operationalOutgoingProfile(ItemType::Other,ItemType::Music,voice,music,g.horaCerta);
    CHECK(final.overlapMs==250);
    music.mixInDurationMs.reset();
    auto words=operationalOutgoingProfile(ItemType::Other,ItemType::Other,voice,voice,
                                        Profile{Style::DryOverlap,0,0,0,0});
    CHECK(words.overlapMs==0); // HORA_XX -> MIN_YY nao herda o global da HORA CERTA
    Block a;a.id="blockA";a.date="2026-11-22";a.type=BlockType::Musical;
    Block b=a;b.id="blockB";
    Item song;song.id="music-next";song.path="song.mp3";song.type=ItemType::Music;
    CHECK(horaCertaCanMixNext(a,a,song));
    CHECK(horaCertaCanMixNext(a,b,song)); // continuidade em outro bloco MUSICAL
    b.hardStart=true;CHECK(!horaCertaCanMixNext(a,b,song));b.hardStart=false;
    b.type=BlockType::Commercial;CHECK(!horaCertaCanMixNext(a,b,song));b.type=BlockType::Musical;
    b.date="2026-11-23";CHECK(!horaCertaCanMixNext(a,b,song));b.date=a.date;
    song.type=ItemType::Commercial;CHECK(!horaCertaCanMixNext(a,b,song));
    song.type=ItemType::Pause;CHECK(!horaCertaCanMixNext(a,b,song));
    song.type=ItemType::Vinheta;CHECK(horaCertaCanMixNext(a,b,song));
    song.path.clear();CHECK(!horaCertaCanMixNext(a,b,song));
    std::cout<<"R21Z18B: global voice/hour, marker precedence, safe block transitions OK\n";
    return 0;
}
