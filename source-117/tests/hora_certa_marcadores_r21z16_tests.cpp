#include "audio_markers.hpp"
#include "marker_timing.hpp"
#include "playlist_mix_lab.hpp"
#include <cstdlib>
#include <iostream>
#include <vector>
#include <string>
using namespace catarina;
using namespace catarina::mix;
static void check(bool ok, const char* why){
    if(!ok){std::cerr << "HORA CERTA MARCADORES: " << why << '\n';std::exit(1);}
}
int main(){
    // FR_TARDE grava "Confira a hora certa", logo toca o sinal da hora.
    // O MIX SAIDA em 3,5 s dispara HORA_15 sobre o final da vinheta, sem
    // adicionar um silencio de decoder entre a vinheta e a voz.
    AudioMarkers phrase;phrase.recordId="fr";
    phrase.usefulStartMs=100;phrase.usefulEndMs=5100;phrase.mixPointMs=3500;
    AudioMarkers hour;hour.recordId="h15";
    hour.usefulStartMs=150;hour.usefulEndMs=2150;hour.mixPointMs=1900;
    AudioMarkers minute;minute.recordId="m03";
    minute.usefulStartMs=80;minute.usefulEndMs=1680;
    std::string error;
    auto a=playbackWindow(phrase,6000,error);
    auto b=playbackWindow(hour,2600,error);
    auto c=playbackWindow(minute,2000,error);
    check(a&&b&&c,"janela util rejeitada");
    auto ab=operationalOutgoingProfile(ItemType::Other,ItemType::Other,*a,*b,
        Profile{Style::DryOverlap,0,0,0,0});
    auto bc=operationalOutgoingProfile(ItemType::Other,ItemType::Other,*b,*c,
        Profile{Style::DryOverlap,0,0,0,0});
    check(ab.style==Style::DryOverlap&&ab.overlapMs==1600,"marcador MIX da vinheta ignorado");
    check(bc.overlapMs==250,"marcador MIX da hora ignorado");
    std::vector<LabItem> planItems{
        {"HCSEG|operacional|0",ItemType::Other,a->durationMs,{Style::DryOverlap,0,0,0,0}},
        {"HCSEG|operacional|1",ItemType::Other,b->durationMs,ab},
        {"HCSEG|operacional|2",ItemType::Other,c->durationMs,bc}
    };
    const auto plan=planPlaylistMix(planItems,false,error);
    check(plan.has_value(),"plano nao gerado");
    check(plan->cues.size()==3,"numero de trechos incorreto");
    check(plan->cues[1].startMs==3400,"a voz nao entrou no ponto do sinal");
    check(plan->cues[2].startMs==5150,"a entrada do minuto deve respeitar mix da hora");
    check(plan->peakActive<=2,"decks simultaneos excessivos");
    // Quando o acervo nao tiver marcador, nao inventar cortes. Ao menos a
    // pre-carga cria um plano valido e a sequencia continua deterministica.
    auto natural=playbackWindow(std::nullopt,1000,error);
    check(natural && natural->beginMs==0&&natural->durationMs==1000,"fallback sem marcas invalido");
    auto straight=operationalOutgoingProfile(ItemType::Other,ItemType::Other,*natural,*natural,
        Profile{Style::DryOverlap,0,0,0,0});
    check(straight.overlapMs==0,"sem marcador nao deve criar sobreposicao arbitraria");
    AudioMarkers invalid=phrase;invalid.mixPointMs=5200;
    check(!playbackWindow(invalid,6000,error),"marca MIX fora do final util deveria ser rejeitada");
    std::cout << "HORA CERTA COM MARCADORES R21Z16 OK\n";
}
