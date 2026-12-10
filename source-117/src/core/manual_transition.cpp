#include "manual_transition.hpp"
#include <algorithm>
#include <limits>

namespace catarina::mix {
namespace {
bool prepare(LabPlan& plan,std::size_t current,std::int64_t now,
             std::int64_t fade,bool loop,std::string& error,
             std::int64_t& actualFade){
    error.clear();
    if(current>=plan.cues.size() || now<0 || fade<100 || fade>10000){
        error="Posicao ou duracao de transicao manual invalida.";return false;
    }
    const auto& cue=plan.cues[current];
    if(now<cue.startMs){error="O audio atual ainda nao iniciou.";return false;}
    const auto elapsed=now-cue.startMs;
    if(!loop && elapsed>=cue.durationMs){error="O audio atual ja terminou.";return false;}
    const auto remaining=loop?fade:cue.durationMs-elapsed;
    actualFade=std::min(fade,remaining);
    if(actualFade<=0 || elapsed>std::numeric_limits<std::int64_t>::max()-actualFade){
        error="Sem janela util para o fade manual.";return false;
    }
    return true;
}
void recalc(LabPlan& plan){
    plan.endMs=0;
    for(const auto& c:plan.cues)plan.endMs=std::max(plan.endMs,c.startMs+c.durationMs);
}
}
bool retimeManualNext(LabPlan& plan,std::size_t current,
                      std::int64_t now,std::int64_t fade,
                      bool loop,std::string& error){
    if(current+1>=plan.cues.size()){
        error="Proximo audio ainda nao preparado.";return false;
    }
    auto& outgoing=plan.cues[current];
    auto& next=plan.cues[current+1];
    std::int64_t actual=0;
    if(!prepare(plan,current,now,fade,loop,error,actual))return false;
    // Vinhetas curtissimas nao devem criar quatro decks simultaneos.
    if(current+2<plan.cues.size()){
        const auto ahead=plan.cues[current+2].startMs-next.startMs;
        if(ahead>0)actual=std::min(actual,std::max<std::int64_t>(100,ahead));
    }
    const auto startNext=now+40; // primeiro tick disponivel (~30ms): sem silencio programado
    const auto shift=startNext-next.startMs;
    outgoing.durationMs=(now-outgoing.startMs)+actual;
    outgoing.fadeOutMs=actual;
    for(std::size_t i=current+1;i<plan.cues.size();++i)
        plan.cues[i].startMs+=shift;
    // O audio que entra mantem seu volume: nao aplicar fade-in mesmo se
    // o perfil automatico anterior armazenava essa opcao.
    plan.cues[current+1].fadeInMs=0;
    recalc(plan);
    return true;
}
bool retimeManualBarrier(LabPlan& plan,std::size_t current,
                         std::int64_t now,std::int64_t fade,
                         bool loop,std::string& error){
    if(current+1<plan.cues.size()){
        error="Existem proximos audios; use retimeManualNext.";return false;
    }
    std::int64_t actual=0;
    if(!prepare(plan,current,now,fade,loop,error,actual))return false;
    auto& outgoing=plan.cues[current];
    outgoing.durationMs=(now-outgoing.startMs)+actual;
    outgoing.fadeOutMs=actual;
    recalc(plan);
    return true;
}
}
