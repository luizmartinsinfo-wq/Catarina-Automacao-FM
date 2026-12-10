#include "drop_position.hpp"
#include <cstdlib>
#include <iostream>
using namespace catarina;
// Verificacoes obrigatorias tambem em Release (-DNDEBUG).
// Nunca colocar operacoes de teste dentro de assert(): o compilador as elimina.
#define CHECK(expr) do { \
  if (!(expr)) { \
    std::cerr << "FALHOU: " << #expr << " (" << __FILE__ << ":" << __LINE__ << ")\n"; \
    return EXIT_FAILURE; \
  } \
  ++verifications; \
} while (false)

int main(){
    int verifications=0;
    const std::vector<DropRow> rows={
        {DropRowKind::BlockHeader,"B1",{}},
        {DropRowKind::Item,"B1","a"},
        {DropRowKind::Item,"B1","b"},
        {DropRowKind::BlockHeader,"B2",{}},
        {DropRowKind::EmptyBlock,"B2",{}},
        {DropRowKind::BlockHeader,"B3",{}},
        {DropRowKind::Item,"B3","c"},
    };
    auto p=resolveDropPosition(rows,0,false);
    CHECK(p && p->blockId=="B1" && p->anchorId=="a" && p->side==InsertSide::Before);
    p=resolveDropPosition(rows,1,true);
    CHECK(p && p->anchorId=="a" && p->side==InsertSide::After);
    p=resolveDropPosition(rows,2,false);
    CHECK(p && p->anchorId=="b" && p->side==InsertSide::Before);
    p=resolveDropPosition(rows,4,false);
    CHECK(p && p->blockId=="B2" && p->anchorId.empty());
    p=resolveDropPosition(rows,3,true);
    CHECK(p && p->blockId=="B2" && p->anchorId.empty());
    p=resolveDropPosition(rows,5,false);
    CHECK(p && p->blockId=="B3" && p->anchorId=="c");
    CHECK(!resolveDropPosition(rows,rows.size(),false));

    Timeline tl;
    auto make=[](std::string id){return Item{std::move(id),{},"audio","/temp.mp3",ItemType::Music,12};};
    Block a{"B1","2026-11-17",540,BlockType::Musical,"",{make("a"),make("b")}};
    Block b{"B2","2026-11-17",600,BlockType::Commercial,"",{}};
    Block c{"B3","2026-11-17",630,BlockType::Musical,"",{make("c")}};
    CHECK(tl.addBlock(a) && tl.addBlock(b) && tl.addBlock(c));
    CHECK(tl.startFromBeginning());
    const auto playing=tl.current()->id;
    CHECK(playing=="a");
    const auto previousRev=tl.revision();
    CHECK(!tl.moveItem("a","B2"));  // NO AR
    CHECK(!tl.moveItem("b","B1","a",InsertSide::Before)); // historico/antes do ar
    CHECK(tl.revision()==previousRev);
    CHECK(tl.moveItem("b","B2")); // atravessa bloco e preserva IDs
    CHECK(tl.blocks()[0].items.size()==1 && tl.blocks()[1].items.size()==1);
    CHECK(tl.blocks()[1].items[0].id=="b");
    CHECK(!tl.moveItem("c","B1","a",InsertSide::Before));
    auto state=tl;
    CHECK(tl.moveItem("c","B2","b",InsertSide::Before));
    CHECK(tl.blocks()[1].items[0].id=="c");
    // Simula falha de persistencia: restaura fotografia anterior, sem fantasmas.
    tl=std::move(state);
    CHECK(tl.blocks()[1].items[0].id=="b");
    CHECK(tl.blocks()[2].items[0].id=="c");
    CHECK(tl.current()->id==playing);
    CHECK(tl.next() && tl.current()->id=="b");
    std::cout<<"OK drag drop IDs estaveis, protecao no ar e rollback: "<<verifications<<" verificacoes reais\n";
}
