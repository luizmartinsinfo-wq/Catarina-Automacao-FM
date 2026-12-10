#include "grade_mix_preview.hpp"
#include <cstdio>
#include <cstdlib>
#include <string>
using namespace catarina;
using namespace catarina::mix;
#define CHECK(x) do{ if(!(x)){std::fprintf(stderr,"FALHA linha %d: %s\n",__LINE__,#x);std::exit(1);} }while(false)
static Item makeItem(const char* id,ItemType type,const char* file){
    Item i;i.id=id;i.code=id;i.title=id;i.type=type;i.path=file;i.durationSeconds=90;return i;
}
static Timeline simple(){
    Timeline t;Block b;b.id="B1";b.date="2026-11-17";b.minuteOfDay=600;
    b.items={makeItem("A",ItemType::Music,"a.mp3"),
        makeItem("V",ItemType::Vinheta,"v.mp3"),makeItem("B",ItemType::Music,"b.mp3"),
        makeItem("C",ItemType::Music,"c.mp3")};
    CHECK(t.addBlock(b));return t;
}
int main(){
    std::string why;auto t=simple();const auto rev=t.revision();
    auto triplet=selectGradeMixPreview(t,"A",why);
    CHECK(triplet&&triplet->bridge&&triplet->blockId=="B1");
    CHECK(triplet->musicAId=="A"&&triplet->vinhetaId=="V"&&triplet->musicBId=="B");
    CHECK(triplet->musicAPath=="a.mp3"&&triplet->vinhetaPath=="v.mp3"&&triplet->musicBPath=="b.mp3");
    auto fromV=selectGradeMixPreview(t,"V",why);
    CHECK(fromV&&fromV->bridge&&fromV->musicAId=="A"&&fromV->musicBId=="B");
    auto pair=selectGradeMixPreview(t,"B",why);
    CHECK(pair&&!pair->bridge&&pair->musicAId=="B"&&pair->musicBId=="C");
    CHECK(!selectGradeMixPreview(t,"C",why)&&!why.empty());
    CHECK(!selectGradeMixPreview(t,"inexistente",why)&&!why.empty());
    CHECK(!selectGradeMixPreview(t,"",why)&&!why.empty());
    CHECK(t.revision()==rev && t.blocks().size()==1 && t.blocks()[0].items.size()==4);
    // Ao reordenar a playlist, a selecao consulta IDs/ordem atuais, nao o indice anterior.
    CHECK(t.moveItem("C","B1","A",InsertSide::Before));
    auto moved=selectGradeMixPreview(t,"C",why);
    CHECK(moved&&!moved->bridge&&moved->musicAId=="C"&&moved->musicBId=="A");
    CHECK(t.blocks()[0].items.front().id=="C"&&t.revision()>rev);
    // Uma PAUSA ou comercial nunca pode ser pulada para testar duas musicas.
    Timeline blocked;Block b;b.id="S";b.date="2026-11-17";b.items={
        makeItem("P1",ItemType::Music,"p1.mp3"),makeItem("PAUSE",ItemType::Pause,""),
        makeItem("P2",ItemType::Music,"p2.mp3")};
    CHECK(blocked.addBlock(b)); CHECK(!selectGradeMixPreview(blocked,"P1",why));
    b.id="S2";b.items[1]=makeItem("AD",ItemType::Commercial,"ad.mp3");
    Timeline ads;CHECK(ads.addBlock(b));CHECK(!selectGradeMixPreview(ads,"P1",why));
    // Nao atravessa cabecalhos de bloco, nem MAPA, nem FIXO.
    Timeline across;Block x;x.id="X";x.date="2026-11-17";
    x.items={makeItem("END",ItemType::Music,"end.mp3")};CHECK(across.addBlock(x));
    Block y;y.id="Y";y.date="2026-11-17";y.hardStart=true;y.minuteOfDay=900;
    y.items={makeItem("START",ItemType::Music,"start.mp3")};CHECK(across.addBlock(y));
    CHECK(!selectGradeMixPreview(across,"END",why));
    // Caminho vazio nao pode ser enviado ao player Qt.
    Timeline noPath;Block z;z.id="Z";z.date="2026-11-17";
    z.items={makeItem("PATH1",ItemType::Music,"x.mp3"),makeItem("PATH2",ItemType::Music,"")};
    CHECK(noPath.addBlock(z)); CHECK(!selectGradeMixPreview(noPath,"PATH1",why));
    // Teste de rejeicao da vinheta quando nao houver as duas musicas.
    CHECK(!selectGradeMixPreview(across,"START",why));
    std::puts("GradeMixPreviewV014: selecao por ID, 2/3 decks, sem pular itens/blocos, sem mudar timeline. OK");
}
