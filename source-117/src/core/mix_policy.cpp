#include "mix_policy.hpp"
#include <algorithm>

namespace catarina::mix {
const Profile& category(const Globals& g,ItemType t){
    switch(t){
    case ItemType::Music:return g.music;
    case ItemType::Vinheta:return g.vinheta;
    case ItemType::Commercial:return g.commercial;
    default:return g.other;
    }
}
bool horaCertaCanMixNext(const Block& currentBlock,const Block& nextBlock,
                         const Item& next){
    return currentBlock.type==BlockType::Musical &&
        nextBlock.type==BlockType::Musical &&
        !nextBlock.hardStart && currentBlock.date==nextBlock.date &&
        !next.path.empty() && (next.type==ItemType::Music ||
                               next.type==ItemType::Vinheta);
}
bool validProfile(const Profile& p,std::string& err){
    err.clear();
    if(p.style!=Style::Sequential&&p.style!=Style::Crossfade&&p.style!=Style::Bridge&&p.style!=Style::DryOverlap){
        err="Modo de mixagem invalido";return false;
    }
    // Um maximo tecnico impede overflow; nao limita mixes usuais de 2,10,30 s.
    constexpr std::int64_t maximum=3600LL*1000;
    if(p.overlapMs<0||p.overlapMs>maximum||p.fadeInMs<0||p.fadeInMs>maximum||
       p.fadeOutMs<0||p.fadeOutMs>maximum){
        err="Tempo de mixagem fora de 0 a 3600 segundos";return false;
    }
    if(p.duckDb<0||p.duckDb>36){err="Reducao fora de 0 a 36 dB";return false;}
    return true;
}
std::optional<CrossfadePlan> previewCrossfade(std::int64_t a,std::int64_t b,
                                              const Profile& p){
    std::string reason;
    if(!validProfile(p,reason)||a<=0||b<=0)return std::nullopt;
    const std::int64_t over=p.style==Style::Crossfade?
        std::min({p.overlapMs,a/2,b/2}):0;
    return CrossfadePlan{0,a-over,a,a-over+b,over,over>0};
}
std::optional<BridgePlan> previewBridge(std::int64_t a,std::int64_t v,
                                        std::int64_t b,const Profile& p,const Profile& musicRule){
    std::string reason;
    if(!validProfile(p,reason)||p.style!=Style::Bridge||a<=0||v<=0||b<=0)return std::nullopt;
    // Se a vinheta for curta, metade toca sobre A e metade sobre B;
    // se o operador pede 10s, ela entra ate 10s antes da saida da musica A.
    const std::int64_t lead=std::min({p.overlapMs,a/2,v/2});
    const auto crossfade=previewCrossfade(a,b,musicRule);
    if(!crossfade)return std::nullopt;
    const std::int64_t bStart=crossfade->secondStartMs;
    const std::int64_t vStart=a-lead;
    const std::int64_t vEnd=vStart+v;
    // Intersecao tripla A + vinheta + B: ocorre quando a musica B começa
    // antes de a A terminar e a vinheta segue tocando no intervalo.
    const std::int64_t triple=std::max<std::int64_t>(0,
        std::min(a,vEnd)-std::max(vStart,bStart));
    return BridgePlan{0,a,vStart,vEnd,bStart,bStart+b,lead,
                      std::min(vEnd-bStart,b),p.duckDb,triple};
}
} // namespace catarina::mix
