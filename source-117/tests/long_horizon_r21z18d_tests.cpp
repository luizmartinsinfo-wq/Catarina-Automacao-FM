#include "forecast_long_horizon.hpp"
#include <cstdlib>
#include <iostream>
using namespace catarina::long_forecast;
static void check(bool x,const char* msg){if(!x){std::cerr<<"FALHA: "<<msg<<"\n";std::exit(1);}}
static Event ev(const char* id,Kind k,std::int64_t ms=60000,const char* day="2026-11-22"){
    return {id,"GRADE",day,k,ms,0};
}
static constexpr std::int64_t base=1700000000000LL;
int main(){
    // 22:37 -> 08:10 do DIA SEGUINTE, sem reset do contador as 00:00.
    Input in;in.nowUnixMs=base;in.remainingCurrentMs=120000;
    in.ordered={ev("NO_AR",Kind::Music,180000),ev("23_50",Kind::Music,600000),
        ev("00_00",Kind::Music,600000,"2026-11-23"),ev("LOCUCAO",Kind::Tts,60000,"2026-11-23"),
        ev("INICIO_BOM_DIA",Kind::Music,180000,"2026-11-23")};
    in.targets={{"Bom Dia 87", "INICIO_BOM_DIA",base+1400000}};
    auto r=calculate(in,Config{});
    check(r.entries.size()==4,"quatro futuros apos NO AR");
    check(r.entries[1].predictedUnixMs==base+720000,"00:00 nao zera contagem");
    check(r.alignments[0].deviationMs.has_value(),"desvio detectado");
    check(*r.alignments[0].deviationMs==-20000,"20s adiantado");
    check(r.alignments[0].confidence==Confidence::Exact,"preciso se todas as duracoes medidas");
    in.targets[0].scheduledUnixMs=base+1000000;
    r=calculate(in,Config{});
    check(*r.alignments[0].deviationMs==380000,"6m20s atrasado");
    // Audio nao medido, nao pode travar toda a contagem; deve marcar aproximado.
    in.ordered[2].knownDurationMs=0;
    r=calculate(in,Config{});
    check(r.entries.back().confidence==Confidence::Approximate,"duracao desconhecida gera previsao marcada");
    check(r.alignments[0].predictedUnixMs.has_value(),"duracao desconhecida nao encerra calculo");
    // Item pendente equivale a ZERO, nao a 3m30 nem interrompe o futuro.
    in.ordered.insert(in.ordered.begin()+2,ev("PENDENTE",Kind::Pending,0));
    auto after=calculate(in,Config{});
    check(after.alignments[0].predictedUnixMs==r.alignments[0].predictedUnixMs,"pendente e zero");
    // Pausa manual vira hipotese condicional; nao se pode prever garantido.
    in.ordered.insert(in.ordered.begin()+3,ev("PARADA",Kind::Pause,0));
    r=calculate(in,Config{});
    check(r.nextStop&&r.nextStop->itemId=="PARADA","proxima pausa identificada");
    check(r.alignments[0].confidence==Confidence::OperatorDependent,"apos pausa condicional");
    // Trilhas em loop tambem tornam a previsao futura condicional.
    in.ordered[3].kind=Kind::TrackLoop;
    r=calculate(in,Config{});
    check(r.nextStop&&r.nextStop->itemId=="PARADA","loop identificada como parada");
    check(r.alignments[0].confidence==Confidence::OperatorDependent,"apos loop nao e garantido");
    // PAUSA mais de 12h adiante deve ser visivel se configurar 24h.
    Input distant;distant.nowUnixMs=base;distant.remainingCurrentMs=1000;
    distant.ordered={ev("current",Kind::Music)};
    for(int i=0;i<200;i++)distant.ordered.push_back(ev(("song"+std::to_string(i)).c_str(),Kind::Music,240000));
    distant.ordered.push_back(ev("PAUSA_12H",Kind::Pause,0,"2026-11-23"));
    Config c;c.horizonHours=12;
    r=calculate(distant,c);check(!r.nextStop,"horizonte 12h exclui pausa depois de 13h");
    c.horizonHours=24;
    r=calculate(distant,c);check(r.nextStop&&r.nextStop->itemId=="PAUSA_12H","24h inclui pausa da madrugada");
    check(r.nextStop->millisecondsFromNow>12*3600000LL,"pausa depois de 12h");
    // horizonte ate 72h, respeitar quem definiu. Numero invalido retorna 24h.
    c.horizonHours=48;check(calculate(distant,c).effectiveHorizonHours==48,"48 horas possivel");
    c.horizonHours=72;check(calculate(distant,c).effectiveHorizonHours==72,"72 horas possivel");
    c.horizonHours=17;check(calculate(distant,c).effectiveHorizonHours==24,"invalido normaliza para 24h");
    // Nao inventar programa se dia 23 nao esta carregado.
    distant.ordered.resize(2);
    distant.targets={{"Bom Dia 87","sem_id",base+300000}};
    r=calculate(distant,c);check(!r.alignments[0].deviationMs,"id nao carregado sem falso desvio");
    // marcador individual de mix adianta a proxima musica, sem alterar hora real do relogio.
    Input mix;mix.nowUnixMs=base;mix.remainingCurrentMs=5000;
    mix.ordered={ev("A",Kind::Music,5000),ev("B",Kind::Music,5000)};
    mix.ordered[0].outgoingLeadMs=2000;
    r=calculate(mix,Config{});check(r.entries[0].millisecondsFromNow==3000,"mix antecipa entrada em 2s");
    // Sem duracao de FR_HORA, somente valor provisiorio, nao 0.
    bool guessed=false;
    check(estimateDuration(ev("HC",Kind::HoraCerta,0),Config{},guessed)==12000&&guessed,"Hora Certa estimada e marcada");
    // Item em curso PAUSA ou AR parado: nunca declarar horario garantido.
    mix.ordered[0].kind=Kind::Pause;
    r=calculate(mix,Config{});check(r.entries[0].confidence==Confidence::OperatorDependent,"pause atual condicional");
    mix.ordered[0].kind=Kind::Music;mix.arSuspended=true;
    r=calculate(mix,Config{});check(r.entries[0].confidence==Confidence::OperatorDependent,"AR parado condicional");
    std::cout<<"OK: virada 00h, ETA 12/24/48/72, metadados desconhecidos, PAUSA/TRILHA, mix e desvio programa\n";
}
