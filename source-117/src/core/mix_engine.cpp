#include "mix_engine.hpp"
#include <algorithm>
#include <cmath>

namespace catarina::mix {
std::optional<LivePreviewPlan> planLivePreview(std::int64_t a,std::int64_t b,
    std::int64_t v,const Profile& musicA,const Profile& musicB,const Profile& vinheta) {
    std::string reason;
    if(a<=0||b<=0||v<0||!validProfile(musicA,reason)||!validProfile(musicB,reason)||!validProfile(vinheta,reason))
        return std::nullopt;
    const auto cross=previewCrossfade(a,b,musicB);
    if(!cross)return std::nullopt;
    LivePreviewPlan p;
    p.durationA=a;p.durationB=b;p.durationV=v;
    p.startB=cross->secondStartMs;
    p.overlapAB=cross->overlapMs;
    p.fadeA=p.overlapAB>0?std::min<std::int64_t>(p.overlapAB,musicA.fadeOutMs):0;
    p.fadeB=std::min<std::int64_t>(musicB.fadeInMs,b);
    if(v>0) {
        if(vinheta.style!=Style::Bridge)return std::nullopt;
        const auto bridge=previewBridge(a,v,b,vinheta,musicB);
        if(!bridge)return std::nullopt;
        p.bridge=true;p.startV=bridge->vinhetaStartMs;p.duckDb=vinheta.duckDb;
        p.fadeVIn=std::min(v,vinheta.fadeInMs);
        p.fadeVOut=std::min(v,vinheta.fadeOutMs);
    }
    p.end=std::max({a,p.startB+b,p.startV+v});
    return p;
}
namespace {
double clamp01(double x) {return std::clamp(x,0.0,1.0);}
double inFade(std::int64_t t,std::int64_t begin,std::int64_t length){
    if(length<=0)return 1.0;
    return clamp01(double(t-begin)/double(length));
}
double outFade(std::int64_t t,std::int64_t end,std::int64_t length){
    if(length<=0)return 1.0;
    return clamp01(double(end-t)/double(length));
}
}
LivePreviewGains gainsAt(const LivePreviewPlan& p,std::int64_t t,PreviewGainMode mode){
    LivePreviewGains g;
    if(t<0||t>=p.end)return g;
    if(mode==PreviewGainMode::FullVolumeBridge && p.bridge){
        // Teste de vinheta-ponte com volume integral por deck: SEM ducking,
        // SEM fade de entrada/saida e SEM normalizacao pela soma dos canais.
        // Cada audio comeca e termina na duracao original. A sobreposicao
        // de 2/3 decks a 100% pode causar clipping no mixer do Windows;
        // laboratorio isolado, nunca no AR ate existir limitador true-peak.
        g.a=t<p.durationA?1.0:0.0;
        g.b=t>=p.startB && t<p.startB+p.durationB?1.0:0.0;
        g.v=t>=p.startV && t<p.startV+p.durationV?1.0:0.0;
        return g;
    }
    if(t<p.durationA){
        g.a=1;
        if(p.overlapAB>0&&p.fadeA>0)
            g.a*=outFade(t,p.durationA,p.fadeA);
    }
    if(t>=p.startB&&t<p.startB+p.durationB){
        g.b=inFade(t,p.startB,p.fadeB);
    }
    if(p.bridge&&t>=p.startV&&t<p.startV+p.durationV){
        g.v=inFade(t,p.startV,p.fadeVIn)*outFade(t,p.startV+p.durationV,p.fadeVOut);
        if(p.duckDb>0){
            // Duck suave, evita degrau abrupto ao comecar/terminar a vinheta.
            const auto easing=std::min<std::int64_t>(180,p.durationV/4);
            const double enter=inFade(t,p.startV,easing);
            const double leave=outFade(t,p.startV+p.durationV,easing);
            const double reduction=std::pow(10.0,-double(p.duckDb)/20.0);
            const double factor=1.0-clamp01(enter*leave)*(1.0-reduction);
            g.a*=factor;g.b*=factor;
        }
    }
    // Somatorio de ganhos restrito no laboratorio (nao substitui limiter digital).
    const double sum=g.a+g.b+g.v;
    if(sum>1.0){g.a/=sum;g.b/=sum;g.v/=sum;}
    return g;
}
} // namespace catarina::mix
