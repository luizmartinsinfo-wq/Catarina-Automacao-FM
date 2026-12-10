#include "music_rules_qt.hpp"
#include <iostream>
using namespace catarina;
using namespace catarina::rules;
static bool has(const std::vector<Key>& keys,Kind k,const std::string& v){
    return std::any_of(keys.begin(),keys.end(),[&](const Key& x){return x.kind==k&&x.value==v;});
}
#define CHECK(c) do {if(!(c)){std::cerr<<"failed "<<__LINE__<<'\n';return 1;}}while(false)
int main(){
    Item song{"1","M001","Marília Mendonça - Infiel (feat. Jorge e Mateus)","C:/Musicas/Infiel.mp3",ItemType::Music,180};
    const auto keys=catarina::rules::qt::keys(song);
    CHECK(has(keys,Kind::Artist,"marilia mendonca"));
    CHECK(has(keys,Kind::Artist,"jorge e mateus"));
    CHECK(has(keys,Kind::Track,"name:marilia mendonca|infiel"));
    CHECK(has(keys,Kind::Track,"code:m001"));
    CHECK(has(keys,Kind::Folder,"c:/musicas"));
    song.title="Sem separador";const auto unknown=catarina::rules::qt::keys(song);
    CHECK(std::none_of(unknown.begin(),unknown.end(),[](const Key& x){return x.kind==Kind::Artist;}));
    song.type=ItemType::Commercial;CHECK(catarina::rules::qt::keys(song).empty());
    song.type=ItemType::Vinheta;const auto vinheta=catarina::rules::qt::keys(song);CHECK(vinheta.size()==1&&vinheta[0].kind==Kind::Vinheta);
    return 0;
}
