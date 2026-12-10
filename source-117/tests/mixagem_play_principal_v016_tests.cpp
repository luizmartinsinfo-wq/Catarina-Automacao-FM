#include "timeline.hpp"
#include "playlist_mix_lab.hpp"
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace catarina;
using namespace catarina::mix;
void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
Item item(const char* id,ItemType type){return Item{id,id,id,std::string("/audio/")+id+".mp3",type,50};}
int main(){
  Timeline timeline;
  Block a; a.id="BL1";a.date="2026-11-18";a.minuteOfDay=0;
  a.items={item("A",ItemType::Music),item("V",ItemType::Vinheta),item("B",ItemType::Music),
           item("C",ItemType::Music),item("D",ItemType::Music)};
  check(timeline.addBlock(a),"bloco musical nao inserido");
  Block fixed;fixed.id="FIX";fixed.date="2026-11-18";fixed.minuteOfDay=120;fixed.hardStart=true;
  fixed.items={item("X",ItemType::Commercial)};
  check(timeline.addBlock(fixed),"bloco fixo nao inserido");
  check(timeline.startFromBeginning(),"grade nao iniciou");
  std::string why;
  auto chunk=labItemsFromSelected(timeline,"A",8,why);
  check(chunk.size()==5,"mix nao deve atravessar limite de bloco nem FIXO");
  check(chunk.front().id=="A"&&chunk.back().id=="D","ordem errada");
  Globals globals;
  auto bridge=globals.vinheta;bridge.style=Style::Bridge;bridge.overlapMs=4000;
  auto music=globals.music;music.overlapMs=2000;
  std::vector<LabItem> sequence={{"A",ItemType::Music,60000,music},
      {"V",ItemType::Vinheta,9000,bridge},{"B",ItemType::Music,55000,music},
      {"C",ItemType::Music,45000,music}};
  auto plan=planPlaylistMix(sequence,false,why);
  check(plan.has_value(),"vinheta configurada como ponte deve funcionar no PLAY principal");
  check(plan->cues[1].bridgeFullVolume&&plan->cues[2].bridgeFullVolume,
        "vinheta-ponte nao mantida em 100 por cento");
  check(plan->cues[0].startMs==0&&plan->cues[1].startMs>0&&
        plan->cues[2].startMs>plan->cues[1].startMs,"inicio fora da ordem da grade");
  check(plan->peakActive<=3,"limite de decks violado");
  sequence[1].profile=globals.vinheta; // Vinheta comum nao pode virar ponte automaticamente
  auto normal=planPlaylistMix(sequence,false,why);
  check(normal.has_value()&&!normal->cues[1].bridgeFullVolume,
        "vinheta comum virou ponte sem autorizacao");
  check(timeline.current()->id=="A", "planejar mexeu no cursor");
  auto revision=timeline.revision();
  check(timeline.next() && timeline.current()->id=="V", "proxima ocorrencia errada");
  check(timeline.revision()!=revision,"revisao nao avanca junto do cursor");
  check(timeline.next() && timeline.current()->id=="B", "nao seguiu ID original");
  auto moved=timeline.moveItem("D","BL1","C",InsertSide::Before);
  check(moved,"edicao FUTURA deveria ser aceita");
  check(timeline.revision()!=revision,"edicao nao alterou revisao");
  // Ao mudar a grade, o modo de audio deve detectar a nova revisao e parar;
  // nao deve reproduzir snapshot antigo nem recolocar audios apagados.
  why.clear();
  auto after=labItemsFromSelected(timeline,"B",8,why);
  check(after.size()==3&&after[1].id=="D"&&after[2].id=="C",
        "snapshot futuro nao segue a grade editada");
  check(timeline.current()->id=="B", "edicao afetou o audio no ar");
  std::cout<<"V0.16: contratos de PLAY, IDs, FIXO, ponte e revisao OK\n";
}
