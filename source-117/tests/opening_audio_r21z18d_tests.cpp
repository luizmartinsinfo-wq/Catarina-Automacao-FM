#include "program_punctuality.hpp"
#include <cassert>
#include <iostream>
using namespace catarina;
using namespace catarina::punctuality;
int main(){
    Timeline grade;
    Block b;b.id="b22";b.date="2026-11-22";b.minuteOfDay=14*60;b.type=BlockType::Musical;
    b.items.push_back({"intro22","VIN1","Vinheta Chega Mais","C:\\RADIO\\ABERTURA-CHEGA-MAIS.MP3",ItemType::Vinheta,12});
    b.items.push_back({"music22","M","Musica","C:\\RADIO\\MUSICA.MP3",ItemType::Music,210});
    assert(grade.addBlock(b));
    Block next=b;next.id="b23";next.date="2026-11-23";
    next.items[0].id="intro23";next.items[0].path="c:/radio/abertura-chega-mais.mp3";
    next.items[1].id="music23";
    assert(grade.addBlock(next));
    ProgramOccurrence first{"cm","Chega Mais","2026-11-22",840,1795384800000LL,2,true,"","c:/radio/abertura-chega-mais.mp3"};
    ProgramOccurrence second=first;second.localDate="2026-11-23";second.scheduledUnixMs+=24LL*3600000;
    auto found=resolveAnchors({first,second},grade);
    assert(found.size()==2 && found[0].kind==AnchorKind::OpeningAudio);
    assert(found[0].firstItemId=="intro22");
    assert(found[1].firstItemId=="intro23");
    // Conteudo/rotulo igual, mas local errado: nao encontra por nome.
    second.openingAudioPath="c:/radio/nao-cadastrada.mp3";
    found=resolveAnchors({second},grade);
    assert(found[0].kind==AnchorKind::Missing && found[0].firstItemId.empty());
    assert(found[0].warning.find("NAO ENCONTRADA")!=std::string::npos);
    // Uma unica data contem duas insercoes da mesma vinheta: nunca adivinhar.
    Block repeat=b;repeat.id="extra";repeat.minuteOfDay=15*60;
    repeat.items.clear();repeat.items.push_back({"repeat22","VIN1","Repete Chega Mais",
        "c:/radio/abertura-chega-mais.mp3",ItemType::Vinheta,12});
    assert(grade.addBlock(repeat));
    found=resolveAnchors({first},grade);
    assert(found[0].kind==AnchorKind::Missing && found[0].warning.find("REPETIDA")!=std::string::npos);
    // ID selecionado POR DIA prevalece sobre a abertura padrao ambigua.
    first.explicitItemId="intro22";
    found=resolveAnchors({first},grade);
    assert(found[0].kind==AnchorKind::Explicit && found[0].firstItemId=="intro22");
    // Nao associar ID de outro dia a um programa em data errada.
    first.explicitItemId="intro23";
    found=resolveAnchors({first},grade);
    assert(found[0].kind==AnchorKind::Missing);
    // Nao identificar abertura no MAPA comercial, mesmo se mesmo caminho.
    Timeline onlyCommercial;
    Block ad;ad.id="mapa22";ad.date="2026-11-22";ad.minuteOfDay=14*60;ad.type=BlockType::Commercial;
    ad.items.push_back({"vinhetaComercial","V","Igual",
        "C:/RADIO/ABERTURA-CHEGA-MAIS.MP3",ItemType::Commercial,12});
    assert(onlyCommercial.addBlock(ad));
    first.explicitItemId.clear();
    found=resolveAnchors({first},onlyCommercial);
    assert(found[0].kind==AnchorKind::Missing);
    // Sem abertura configurada mantém busca exata no primeiro bloco musical.
    first.openingAudioPath.clear();
    found=resolveAnchors({first},grade);
    assert(found[0].kind==AnchorKind::ExactMusicalBlock && found[0].firstItemId=="intro22");
    std::cout << "OK: abertura padrao reutilizada por dia, ambiguidade, excecao, MAPA e caminho de audio\n";
}
