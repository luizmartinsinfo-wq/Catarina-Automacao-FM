#include "playlist_forecast.hpp"
#include <cassert>
#include <string>
#include <vector>
using namespace catarina;
using namespace catarina::forecast;

static Item item(const char* id,ItemType type=ItemType::Music,int sec=15){
    Item result; result.id=id;result.title=id;
    result.type=type;result.durationSeconds=type==ItemType::Pause?0:sec;
    result.path=type==ItemType::Pause?"":"/tmp/teste.mp3";
    return result;
}
static Timeline makeTimeline(const std::vector<Item>& items){
    Timeline t;Block block;block.id="bloco";block.date="2026-11-21";
    block.items=items;assert(t.addBlock(block));assert(t.startFromBeginning());return t;
}
int main(){
    // 1. Trilha tem horario de ENTRADA, mesmo sem duracao de saida calculavel.
    {
        auto t=makeTimeline({item("ao_ar"),item("vinheta",ItemType::Vinheta,10),
                             item("trilha",ItemType::Track,40),item("pausa",ItemType::Pause),
                             item("depois")});
        const auto f=project(t,5000,{},{});
        assert(f.size()==4);
        assert(f[1].itemId=="trilha" && f[1].millisecondsFromNow==15000);
        assert(f[2].itemId=="pausa" && !f[2].millisecondsFromNow);
        assert(f[2].unavailableReason=="TRILHA EM LOOP");
        const auto next=nextOperatorStop(t,f);
        assert(next && next->itemId=="trilha" && next->type==ItemType::Track);
        assert(next->millisecondsFromNow==15000);
    }
    // 2. Se a PAUSA vier antes da TRILHA, ela permanece o primeiro obstaculo.
    {
        auto t=makeTimeline({item("ao_ar"),item("pausa",ItemType::Pause),
                             item("trilha",ItemType::Track),item("depois")});
        auto f=project(t,7000,{},{});
        const auto next=nextOperatorStop(t,f);
        assert(next && next->itemId=="pausa" && next->type==ItemType::Pause);
        assert(next->millisecondsFromNow==7000);
        assert(!f[1].millisecondsFromNow);
    }
    // 3. Se TRILHA ja esta no ar, horario da PAUSA posterior depende de PRÓXIMO.
    {
        auto t=makeTimeline({item("trilha",ItemType::Track),item("pausa",ItemType::Pause)});
        auto f=project(t,13000,{},{});
        const auto next=nextOperatorStop(t,f);
        assert(next && next->itemId=="pausa" && !next->millisecondsFromNow);
        assert(next->unavailableReason=="TRILHA EM LOOP");
    }
    // 4. Duração ainda desconhecida: nunca inventar horario para a TRILHA.
    {
        auto t=makeTimeline({item("ao_ar"),item("desconhecido",ItemType::Music,0),
                             item("trilha",ItemType::Track)});
        auto f=project(t,2000,{},{});
        const auto next=nextOperatorStop(t,f);
        assert(next && next->type==ItemType::Track && !next->millisecondsFromNow);
        assert(next->unavailableReason=="DURACAO DO AUDIO DESCONHECIDA");
    }
    // 5. Sem obstáculos futuros, o cartão indica ausencia de paradas.
    {
        auto t=makeTimeline({item("a"),item("b")});
        auto f=project(t,1000,{},{});
        assert(!nextOperatorStop(t,f));
    }
    // 6. Pausada pelo operador: nao projetar um horario absoluto para a TRILHA.
    {
        auto t=makeTimeline({item("a"),item("trilha",ItemType::Track)});
        auto f=project(t,1000,{},{},std::nullopt,true);
        const auto next=nextOperatorStop(t,f);
        assert(next && !next->millisecondsFromNow);
        assert(next->unavailableReason=="REPRODUCAO PAUSADA");
    }
}
