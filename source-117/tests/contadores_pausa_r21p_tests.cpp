#include "timeline.hpp"
#include <iostream>
#include <optional>
#include <unordered_map>
#include <string>
#include <vector>
using namespace catarina;
#define CHECK(x) do {if(!(x)){std::cerr << "FALHA LINHA " << __LINE__ << ": " << #x << '\n';return 1;}}while(0)
static Item sound(const std::string& id,int secs){return {id,"",id,id+".mp3",ItemType::Music,secs};}
static Item pause(const std::string& id){return {id,"","PAUSA","",ItemType::Pause,0};}
static Block block(const std::string& id,int minute,std::vector<Item> items){
    return {id,"2026-11-21",minute,BlockType::Musical,id,std::move(items)};
}
static std::optional<std::int64_t> eta(const std::vector<Timeline::Eta>& data,const std::string& id){
    for(const auto& item:data)if(item.itemId==id)return item.secondsFromNow;
    return std::nullopt;
}
int main(){
    Timeline t;
    CHECK(t.addBlock(block("bloco1",900,{sound("tocando",180),sound("vinheta_sem_duracao",0),
        sound("musica",120),pause("pausa")})));
    CHECK(t.addBlock(block("bloco2",930,{sound("outro_bloco",180)})));
    CHECK(t.startFromBeginning());
    const auto revision=t.revision();
    auto unknown=t.estimateUpcoming(30);
    CHECK(eta(unknown,"vinheta_sem_duracao")==30);
    CHECK(!eta(unknown,"musica").has_value());
    CHECK(!eta(unknown,"pausa").has_value());
    CHECK(!eta(unknown,"outro_bloco").has_value());
    // Metadado extraído é aplicado APENAS ao cálculo visual, sem alterar a fila.
    auto withProbe=t.estimateUpcoming(30,{{"vinheta_sem_duracao",8}});
    CHECK(eta(withProbe,"vinheta_sem_duracao")==30);
    CHECK(eta(withProbe,"musica")==38);
    CHECK(eta(withProbe,"pausa")==158);
    CHECK(!eta(withProbe,"outro_bloco").has_value()); // depende de CONTINUAR
    CHECK(t.revision()==revision);
    CHECK(t.current()&&t.current()->id=="tocando");

    Timeline withoutPause;
    CHECK(withoutPause.addBlock(block("primeiro",900,{sound("no_ar",180),sound("vinheta",8)})));
    CHECK(withoutPause.addBlock(block("segundo",930,{sound("entrada_bloco",180)})));
    CHECK(withoutPause.startFromBeginning());
    CHECK(eta(withoutPause.estimateUpcoming(30),"entrada_bloco")==38);
    std::cout << "PASSOU: METADADOS VISUAIS / CONTAGEM ATE PAUSA / BLOCO APOS PAUSA / SEM ALTERAR AR\n";
}
