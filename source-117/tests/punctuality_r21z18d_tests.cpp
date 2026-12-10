#include "program_punctuality.hpp"
#include <cassert>
#include <iostream>
using namespace catarina;
using namespace catarina::punctuality;
using namespace catarina::long_forecast;
static Block block(const std::string& id,const std::string& date,int minute,
                   BlockType type=BlockType::Musical){
    Block b;b.id=id;b.date=date;b.minuteOfDay=minute;b.type=type;
    return b;
}
int main(){
    Timeline timeline;
    auto night=block("d22","2026-11-22",22*60);
    night.items.push_back({"now","M1","musica","a.mp3",ItemType::Music,100});
    assert(timeline.addBlock(night));
    auto early=block("d23","2026-11-23",8*60+10);
    early.items.push_back({"bom87","AC","abertura","b.mp3",ItemType::Music,100});
    assert(timeline.addBlock(early));
    auto mapa=block("mapa14","2026-11-23",14*60,BlockType::Commercial);
    mapa.items.push_back({"comercial","C1","comercial","c.mp3",ItemType::Commercial,30});
    assert(timeline.addBlock(mapa));
    auto tarde=block("grade14","2026-11-23",14*60);
    tarde.items.push_back({"chegaMais","CH","abertura tarde","d.mp3",ItemType::Music,200});
    assert(timeline.addBlock(tarde));
    auto noite=block("grade18","2026-11-23",18*60);
    noite.items.push_back({"programa18","N","entrada 18h","e.mp3",ItemType::Music,200});
    assert(timeline.addBlock(noite));
    assert(timeline.startAt("2026-11-22",22*60));
    constexpr std::int64_t when=1795384800000LL; // placeholder absolute timestamp; offsets are relative
    const std::vector<ProgramOccurrence> progs={
       {"bom", "Bom Dia 87", "2026-11-23", 490, when+36000000,2,true,{}},
       {"chega", "Chega Mais", "2026-11-23", 840,when+57000000,2,true,{}},
       {"noite", "Programa das 18", "2026-11-23",1080,when+71400000,2,true,{}},
    };
    auto anchors=resolveAnchors(progs,timeline);
    assert(anchors.size()==3);
    assert(anchors[0].firstItemId=="bom87");
    assert(anchors[1].firstItemId=="chegaMais"); // escolhe musical, nao MAPA
    assert(anchors[2].firstItemId=="programa18");
    Input input;input.nowUnixMs=when;input.remainingCurrentMs=100000;
    input.ordered={{"now","d22","2026-11-22",Kind::Music,100000,0},
       {"bom87","d23","2026-11-23",Kind::Music,100000,0},
       {"comercial","mapa14","2026-11-23",Kind::Commercial,30000,0},
       {"chegaMais","grade14","2026-11-23",Kind::Music,200000,0},
       {"programa18","grade18","2026-11-23",Kind::Music,200000,0}};
    Config config;config.horizonHours=24;
    const auto d=calculate(timeline,input,progs,config);
    assert(d.programs.size()==3);
    assert(d.programs[0].anchor==AnchorKind::ExactMusicalBlock);
    assert(d.programs[0].anchorItemId=="bom87");
    assert(d.nextProgram && *d.nextProgram==0);
    assert(d.programs[1].predictedUnixMs==when+230000);
    assert(d.programs[1].state==PunctualityState::Ahead);
    // Pausa e loop manual: o inicio futuro vira CONDICIONAL, nao EXATO.
    input.ordered.insert(input.ordered.begin()+2,{"PAUSA","d23","2026-11-23",Kind::Pause,0,0});
    const auto conditional=calculate(timeline,input,progs,config);
    assert(conditional.programs[2].state==PunctualityState::Conditional);
    // Programas sem bloco ou marco expresso devem indicar MARCO AUSENTE.
    auto extra=progs;
    extra.push_back({"sem", "Sabadão", "2026-11-23",13*60,when+60000000,2,true,{}});
    const auto missing=calculate(timeline,input,extra,config);
    assert(missing.programs[2].state==PunctualityState::MissingMarker);
    extra.back().explicitItemId="programa18";
    auto resolved=resolveAnchors(extra,timeline);
    assert(resolved[2].kind==AnchorKind::Explicit);
    extra.back().explicitItemId="item_apagado";
    resolved=resolveAnchors(extra,timeline);
    assert(resolved[2].kind==AnchorKind::Missing);
    // Programa atrasado mas ainda NAO EXECUTADO permanece no topo.
    input.nowUnixMs=when+36000000;
    input.remainingCurrentMs=57000000; // caso extremo, ainda ha audio no ar
    auto late=calculate(timeline,input,progs,config);
    assert(late.nextProgram && *late.nextProgram==0);
    // Se o Chega Mais JA COMECou, a proxima entrada monitorada e as 18h.
    Input afternoon;afternoon.nowUnixMs=when+60000000;
    afternoon.remainingCurrentMs=100000;
    afternoon.ordered={{"chegaMais","grade14","2026-11-23",Kind::Music,100000,0},
                       {"programa18","grade18","2026-11-23",Kind::Music,200000,0}};
    auto after=calculate(timeline,afternoon,progs,config);
    assert(after.nextProgram && after.programs[*after.nextProgram].source.programId=="noite");
    // Dois blocos musicais no MESMO minuto sao ambiguos: nao escolher um ao acaso.
    auto duplicate=block("grade14duplicado","2026-11-23",14*60);
    duplicate.items.push_back({"outro","D","outro programa","f.mp3",ItemType::Music,30});
    assert(timeline.addBlock(duplicate));
    auto ambiguous=resolveAnchors(progs,timeline);
    assert(ambiguous[1].kind==AnchorKind::Missing);
    assert(ambiguous[1].warning.find("AMBIGUO")!=std::string::npos);
    std::cout<<"OK: varios programas, MAPA, pausa, marco ausente/ambiguo, atrasado, 18h seguinte\n";
}
