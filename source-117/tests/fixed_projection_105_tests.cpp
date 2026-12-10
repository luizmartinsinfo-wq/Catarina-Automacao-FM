#include "forecast_long_horizon.hpp"
#include "forecast_timeline_adapter.hpp"
#include "program_punctuality.hpp"
#include <iostream>
#include <stdexcept>
#include <algorithm>
using namespace catarina;
using namespace catarina::long_forecast;
constexpr std::int64_t base=1796596080000LL, minute=60000;
int checks=0;
void ck(bool b,const char* msg){++checks;if(!b)throw std::runtime_error(msg);}
Event ev(const char* id,Kind kind,std::int64_t duration){Event e;e.itemId=id;e.kind=kind;e.knownDurationMs=duration;return e;}
Event fixed(const char* id,std::int64_t time,std::int64_t duration,bool flex=false,int wait=120){auto e=ev(id,Kind::Music,duration);e.hardStart=true;e.fixedOffsetMs=time;e.flexibleStart=flex;e.fixedWaitSeconds=wait;return e;}
const Entry& at(const Result& r,const std::string& id){auto it=std::find_if(r.entries.begin(),r.entries.end(),[&](const auto&e){return e.itemId==id;});if(it==r.entries.end())throw std::runtime_error("missing "+id);return *it;}
bool skipped(const Result&r,const std::string&id){return std::find(r.skippedByFixed.begin(),r.skippedByFixed.end(),id)!=r.skippedByFixed.end();}
Block block(const char* id,const char* date,int time,int seconds,bool hard=false,bool flex=false){Block b;b.id=id;b.date=date;b.minuteOfDay=time;b.hardStart=hard;b.flexibleStart=flex;b.items.push_back({id,id,id,"audio.mp3",ItemType::Music,seconds});return b;}
int main(){try{
    Input in;in.nowUnixMs=base;in.remainingCurrentMs=2*minute;
    in.ordered={ev("now",Kind::Music,3*minute),ev("madrugada",Kind::Music,400*minute),ev("excedente",Kind::Music,90*minute),fixed("05h",330*minute,180*minute),ev("bom87",Kind::Music,3*minute)};
    in.targets={{"BOM DIA 87","bom87",base+510*minute},{"excedente","excedente",base+320*minute}};
    auto r=calculate(in,{});
    ck(at(r,"05h").millisecondsFromNow==330*minute,"rigido inicia 05h");
    ck(at(r,"bom87").millisecondsFromNow==510*minute,"BOM DIA 87 inicia 08h");
    ck(r.alignments[0].deviationMs==0,"pontualidade sem atraso ficticio");
    ck(skipped(r,"excedente")&&!r.alignments[1].predictedUnixMs,"excedente nao entra na previsao");
    ck(in.ordered.size()==5,"nao modifica grade");
    in.ordered[3].flexibleStart=true;in.ordered[3].fixedWaitSeconds=120;
    r=calculate(in,{});ck(at(r,"05h").millisecondsFromNow==332*minute,"flex aguarda ate limite");
    ck(at(r,"bom87").millisecondsFromNow==512*minute,"somente atraso real do flex");
    in.ordered[3].fixedWaitSeconds=0;r=calculate(in,{});ck(at(r,"05h").millisecondsFromNow==402*minute,"flex sem limite aguarda apenas audio ativo");
    in.ordered[1].knownDurationMs=3*minute;r=calculate(in,{});ck(at(r,"05h").millisecondsFromNow==330*minute,"chegar cedo espera relogio");
    in.ordered[1].knownDurationMs=0;in.ordered[3].flexibleStart=false;r=calculate(in,{});ck(at(r,"05h").confidence==Confidence::Exact,"rigido limpa incerteza anterior");
    in.ordered[1].kind=Kind::Pause;r=calculate(in,{});ck(at(r,"05h").confidence==Confidence::Exact,"fixo autorizado vence pausa programada");
    in.fixedOverridesStops=false;r=calculate(in,{});ck(at(r,"05h").confidence==Confidence::OperatorDependent,"respeita ajuste de pausa");
    in.fixedOverridesStops=true;in.arSuspended=true;r=calculate(in,{});ck(at(r,"05h").confidence==Confidence::OperatorDependent,"AR suspenso nao garante fixo");
    in.arSuspended=false;in.ordered[1]=ev("madrugada",Kind::Music,800*minute);Config horizon;horizon.horizonHours=12;
    r=calculate(in,horizon);ck(at(r,"05h").millisecondsFromNow==330*minute,"fixo dentro horizonte mesmo com fila longa");
    Input flex;flex.nowUnixMs=base;flex.remainingCurrentMs=20*minute;flex.ordered={ev("now",Kind::Music,20*minute),fixed("flex",2*minute,minute,true,0),ev("skip",Kind::Music,minute),fixed("rigid",5*minute,minute)};
    r=calculate(flex,{});ck(skipped(r,"flex")&&skipped(r,"skip")&&at(r,"rigid").millisecondsFromNow==5*minute,"rigido posterior vence espera flexivel");
    Input mix;mix.nowUnixMs=base;mix.remainingCurrentMs=5*minute;mix.firstCueInMs=4*minute;mix.ordered={ev("now",Kind::Music,5*minute),ev("tooLate",Kind::Vinheta,minute),fixed("fixed",3*minute,minute,true,0)};
    r=calculate(mix,{});ck(skipped(r,"tooLate")&&at(r,"fixed").millisecondsFromNow==5*minute,"flex nao usa cue antecipado como fim do audio");
    Timeline t;auto a=block("night","2026-12-06",23*60,120);auto b=block("over","2026-12-07",60,400*60);auto c=block("discard","2026-12-07",4*60,90*60);auto d=block("fixed5","2026-12-07",5*60,180*60,true);auto e=block("bom","2026-12-07",8*60,180);
    ck(t.addBlock(a)&&t.addBlock(b)&&t.addBlock(c)&&t.addBlock(d)&&t.addBlock(e)&&t.startFromBeginning(),"carrega timeline real");
    FixedClock clock;clock.localDate="2026-12-06";clock.millisOfDay=(23*60+30)*minute;
    auto adapted=fromTimeline(t,base,2*minute,{},{},{},{},false,clock);
    r=calculate(adapted,{});ck(at(r,"fixed5").millisecondsFromNow==330*minute,"adapter civil dia seguinte");ck(at(r,"bom").millisecondsFromNow==510*minute,"adapter 08h");ck(skipped(r,"discard"),"adapter descarta fila anterior");
    catarina::punctuality::ProgramOccurrence o;o.programId="bom87";o.programName="BOM DIA 87";o.localDate="2026-12-07";o.startMinute=480;o.scheduledUnixMs=base+510*minute;o.monitored=true;
    auto dash=catarina::punctuality::calculate(t,adapted,{o},{});ck(dash.programs.size()==1&&dash.programs[0].deviationMs==0,"painel pontualidade usa novo motor");
    clock.recordedSlots.insert("2026-12-07|300");adapted=fromTimeline(t,base,2*minute,{},{},{},{},false,clock);r=calculate(adapted,{});ck(at(r,"fixed5").millisecondsFromNow>330*minute,"fixo registrado nao reinicia novamente");
    clock.recordedSlots.clear();clock.localDate="2026-12-07";clock.millisOfDay=301*minute;adapted=fromTimeline(t,base,2*minute,{},{},{},{},false,clock);r=calculate(adapted,{});ck(at(r,"fixed5").millisecondsFromNow>0,"fixo vencido nao dispara retroativo");
    Timeline same;auto s0=block("current","2026-12-07",4*60,600);auto s1=block("mapa","2026-12-07",5*60,60,true,true);s1.type=BlockType::Commercial;auto s2=block("grade","2026-12-07",5*60,60,true);
    ck(same.addBlock(s0)&&same.addBlock(s1)&&same.addBlock(s2)&&same.startFromBeginning(),"timeline simultanea");
    clock.millisOfDay=299*minute;adapted=fromTimeline(same,base,10*minute,{},{},{},{},false,clock);r=calculate(adapted,{});ck(skipped(r,"mapa")&&at(r,"grade").millisecondsFromNow==minute,"rigido prevalece no mesmo minuto");
    std::cout<<"OK: "<<checks<<" verificacoes FIXO, flexivel, pontualidade e virada de dia\n";return 0;
}catch(const std::exception&e){std::cerr<<"FALHA: "<<e.what()<<"\n";return 1;}}
