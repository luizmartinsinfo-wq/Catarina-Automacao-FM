#include "timeline.hpp"
#include "playlist_forecast.hpp"
#include "forecast_timeline_adapter.hpp"
#include "playlist_rolling_view.hpp"
#include "block_duration.hpp"
#include <iostream>
#include <stdexcept>
using namespace catarina;
static int checks=0;
static void ck(bool value,const char* message){++checks;if(!value)throw std::runtime_error(message);}
int main(){try{
    Timeline t; Block b; b.id="B"; b.date="2026-12-06"; b.minuteOfDay=600;
    b.items.push_back({"live","M","Musica","/audio/live.mp3",ItemType::Music,180});
    for(int k=0;k<100;++k){auto id="missing"+std::to_string(k);auto type=k%3==0?ItemType::Commercial:k%3==1?ItemType::Music:ItemType::Track;
        b.items.push_back({id,"C087","AUDIO AUSENTE - C087","",type,0});}
    b.items.push_back({"legacy","X","ITEM PENDENTE - NAO EXECUTAR","",ItemType::Other,0});
    b.items.push_back({"valid","V","Vinheta","/audio/v.mp3",ItemType::Vinheta,10});
    b.items.push_back({"next","M","Musica seguinte","/audio/next.mp3",ItemType::Music,200});
    auto nominal=blockDuration(b,[](const Item&i){return i.durationSeconds;});
    ck(nominal.seconds==390&&!nominal.partial,"ausentes nao tornam cabecalho parcial");
    auto allMissing=b;allMissing.items.erase(allMissing.items.begin());allMissing.items.resize(100);
    nominal=blockDuration(allMissing,[](const Item&){return 999;});
    ck(nominal.seconds==0&&!nominal.partial,"bloco totalmente ausente tem zero, mesmo com cache antigo");
    ck(t.addBlock(b)&&t.startFromBeginning(),"timeline inicial");
    std::unordered_map<std::string,std::int64_t> stale{{"missing0",999999}};
    auto simple=forecast::project(t,20000,stale);
    ck(simple.size()==103,"todas as ocorrencias continuam visiveis");
    for(int k=0;k<101;++k)ck(simple[k].millisecondsFromNow==20000,"ausente mantem relogio");
    ck(simple[101].millisecondsFromNow==20000&&simple[102].millisecondsFromNow==30000,"ETA continua no proximo audio");
    ck(!forecast::nextOperatorStop(t,simple),"trilha ausente nao e pausa operacional");
    auto longInput=long_forecast::fromTimeline(t,1700000000000LL,20000,stale,{},{});
    auto extended=long_forecast::calculate(longInput,{});
    ck(extended.entries.size()==103,"horizonte nao perde itens");
    for(int k=0;k<101;++k)ck(extended.entries[k].kind==long_forecast::Kind::Pending&&extended.entries[k].millisecondsFromNow==20000,"previsao longa sem tempo inventado");
    ck(extended.entries.back().millisecondsFromNow==30000&&!extended.nextStop,"sem falsa barreira por trilha ausente");
    ck(extended.entries.back().confidence==long_forecast::Confidence::Exact,"ausencias nao geram aproximacao");
    auto view=rollingPlaylistView(t.blocks(),b.date,600,b.date,1439,"live","","",0,6,1,{{"missing0",9999}});
    ck(view.estimatedAheadSeconds==390&&view.last==104,"janela de uma hora nao soma ausentes");
    auto eta=t.estimateUpcoming(20,{{"missing0",999}});ck(eta.back().secondsFromNow==30,"ETA legado ignora ausentes");
    Item real{"real","M","AUDIO AUSENTE - titulo real","/audio/real.mp3",ItemType::Music,10};
    ck(!forecast::isPendingItem(real),"titulo de arquivo real nao e marcador");
    Item unknown{"unknown","M","Musica sem metadado","/audio/unknown.mp3",ItemType::Music,0};
    ck(!forecast::isPendingItem(unknown),"duracao ainda nao aferida nao e ausencia");
    auto withUnknown=b;withUnknown.items.push_back(unknown);
    ck(blockDuration(withUnknown,[](const Item&i){return i.durationSeconds;}).partial,"arquivo real sem duracao ainda sinaliza parcial");
    std::cout<<"OK: "<<checks<<" verificacoes\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
