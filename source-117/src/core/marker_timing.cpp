#include "marker_timing.hpp"
#include <algorithm>
#include <limits>
namespace catarina::mix {
std::optional<PlaybackWindow> playbackWindow(const std::optional<AudioMarkers>& m,
                                           std::int64_t fileMs,std::string& error){
    error.clear();
    if(fileMs<=0||fileMs>24LL*3600000){error="Duracao original invalida";return std::nullopt;}
    PlaybackWindow w;w.endMs=fileMs;
    if(m){
        const auto valid=validateMarkers(*m,fileMs,error);
        if(!valid)return std::nullopt;
        w.beginMs=valid->startMs;w.endMs=valid->endMs.value_or(fileMs);w.mixAtMs=m->mixPointMs;
        w.mixInDurationMs=m->mixInDurationMs;
        if(m->introEndMs)w.introEndRelativeMs=*m->introEndMs-w.beginMs;
    }
    w.durationMs=w.endMs-w.beginMs;
    if(w.durationMs<=0){error="Janela util vazia";return std::nullopt;}
    return w;
}
Profile traditionalIncomingProfile(ItemType previous,ItemType incoming,
    const PlaybackWindow& from,Profile rule){
    if(rule.style==Style::Bridge){rule.style=Style::Sequential;rule.overlapMs=0;}
    if(previous!=ItemType::Music||incoming!=ItemType::Music){
        rule.style=Style::Sequential;rule.overlapMs=0;rule.fadeInMs=0;return rule;
    }
    if(from.mixAtMs){
        const auto overlap=std::max<std::int64_t>(0,from.endMs-*from.mixAtMs);
        // MIX no FINAL UTIL nao pede sobreposicao de 0 s: significa
        // "sem antecipacao individual", portanto preserva o perfil global.
        // Isso permite cortar o fim util sem desligar o crossfade de musica.
        if(overlap>0){
            rule.style=Style::Crossfade;
            rule.overlapMs=overlap;
        }
    }
    return rule;
}
Profile traditionalIncomingProfile(ItemType previous,ItemType incoming,
    const PlaybackWindow& from,const PlaybackWindow& to,Profile rule){
    rule=traditionalIncomingProfile(previous,incoming,from,rule);
    if(previous==ItemType::Music&&incoming==ItemType::Music&&to.mixInDurationMs)
        rule.fadeInMs=*to.mixInDurationMs;
    return rule;
}
Profile operationalIncomingProfile(ItemType previous,ItemType incoming,
    const std::string& previousBlockId,const std::string& incomingBlockId,
    const PlaybackWindow& from,const PlaybackWindow& to,Profile incomingRule){
    // PAUSA/FIXO sao barreiras que o coletor operationalWindow ja impede
    // atravessar; o identificador de bloco em si nao e uma barreira sonora.
    // R15: MIX e perfil sao aplicados a qualquer par reproduzivel,
    // inclusive GRADE->MAPA, entre spots do MAPA e MAPA->GRADE.
    // Nao atravessar PAUSA/TXT/FIXO: operationalWindow os bloqueia.
    const auto playable=[](ItemType t){
        return t==ItemType::Music || t==ItemType::Vinheta || t==ItemType::Commercial;
    };
    const bool allowed=playable(previous)&&playable(incoming);
    auto rule=incomingRule;
    const bool commercialPair=previous==ItemType::Commercial || incoming==ItemType::Commercial;
    const bool individuallyMarked=from.mixAtMs.has_value()||to.mixInDurationMs.has_value();
    // O estilo comercial Sequencial antigo permanece sequencial sem marcas.
    // Mas uma marca individual explicitamente configurada deve valer.
    if(allowed && commercialPair && individuallyMarked && rule.style==Style::Sequential)
        rule.style=Style::DryOverlap;
    if(rule.style==Style::DryOverlap && allowed){
        rule.fadeInMs=0;rule.fadeOutMs=0;rule.duckDb=0;
        // Entrada do proximo audio na saida marcada do audio anterior.
        // Na falta dessa marca, o MIX ENTRADA do proximo define o overlap.
        // Se ambos estiverem ausentes, usa o perfil da Central de Mixagem.
        if(from.mixAtMs){
            // Marcador individual explicito prevalece mesmo se coincidir
            // com o FINAL UTIL (sobreposicao zero escolhida pelo operador).
            rule.overlapMs=std::max<std::int64_t>(0,from.endMs-*from.mixAtMs);
        } else if(to.mixInDurationMs){
            // Marcacao individual de entrada, inclusive 0 s, prevalece.
            rule.overlapMs=*to.mixInDurationMs;
        }
        // Sem marcador individual, manter EXATAMENTE o valor da Central.
        // O planejador limita pela duracao util dos dois arquivos.
        // Nao reduzir silenciosamente VINHETA -> MUSICA a 1,5 s.
        // Cabeca/sustentacao da vinheta ficam audiveis antes da proxima musica.
        // O planejador ainda limita o overlap a metade de cada arquivo.
        rule.overlapMs=std::max<std::int64_t>(0,rule.overlapMs);
        return rule;
    }
    rule=traditionalIncomingProfile(previous,incoming,from,to,rule);
    // Nao aplicar veto por categoria no limite de blocos; o estilo efetivo
    // (Sequencial, DryOverlap ou Crossfade opt-in) decide o comportamento.
    // Blocos FIXO/PAUSA sao barrados pela camada de janela, nao por ID.
    (void)previousBlockId;
    (void)incomingBlockId;
    return rule;
}
Profile operationalOutgoingProfile(ItemType previous,ItemType incoming,
    const PlaybackWindow& from,const PlaybackWindow& to,Profile outgoingRule,bool incomingSpeech){
    if(outgoingRule.protectSpeech||incomingSpeech)return Profile{Style::Sequential,0,0,0,0,true};
    // A GRADE nunca cria passagens sobre PAUSA/TXT/FIXO. Por seguranca,
    // ainda bloqueamos qualquer tipo nao reproduzivel nesta camada.
    const auto playable=[](ItemType type){
        return type==ItemType::Music || type==ItemType::Vinheta ||
               type==ItemType::Commercial || type==ItemType::Tts ||
               type==ItemType::Other || type==ItemType::Track;
    };
    if(!playable(previous)||!playable(incoming))
        return Profile{Style::Sequential,0,0,0,0};
    Profile rule{Style::DryOverlap,std::max<std::int64_t>(0,outgoingRule.overlapMs),0,0,0};
    // MIX SAIDA do atual: posicao absoluta no arquivo, nao tempo relativo.
    if(from.mixAtMs){
        rule.overlapMs=std::max<std::int64_t>(0,from.endMs-*from.mixAtMs);
    }else if(to.mixInDurationMs){
        // MIX ENTRADA: duracao de antecipacao escolhida no audio seguinte.
        rule.overlapMs=std::max<std::int64_t>(0,*to.mixInDurationMs);
    }
    return rule;
}
std::optional<std::int64_t> introRemainingMs(const PlaybackWindow& w,
                                            std::int64_t elapsedMs){
    if(!w.introEndRelativeMs)return std::nullopt;
    return std::max<std::int64_t>(0,*w.introEndRelativeMs-std::max<std::int64_t>(0,elapsedMs));
}
std::optional<int> estimatedUsefulSeconds(const AudioMarkers& m,
                                         std::optional<std::int64_t> fileMs){
    std::string error;
    const auto w=validateMarkers(m,fileMs,error);
    if(!w||!w->effectiveDurationMs||*w->effectiveDurationMs<=0)return std::nullopt;
    const auto sec=(*w->effectiveDurationMs+999)/1000;
    if(sec>std::numeric_limits<int>::max())return std::nullopt;
    return static_cast<int>(sec);
}
}
