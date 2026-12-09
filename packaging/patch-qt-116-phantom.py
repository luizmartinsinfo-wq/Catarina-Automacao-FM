#!/usr/bin/env python3
"""Candidate regression fix for phantom missing items after manual editing.
Apply AFTER patches 107–115. Does not extract the independent audio engine.
Fails closed when expected source anchors are absent.
"""
from pathlib import Path
import sys

root = Path(sys.argv[1])
changes = {}
def replace(rel, before, after):
    p = root / rel
    src = changes.get(p, p.read_text(encoding="utf-8"))
    if src.count(before) != 1:
        raise RuntimeError(f"Unexpected anchor count in {rel}: {src.count(before)}")
    changes[p] = src.replace(before, after, 1)

replace("src/core/timeline.cpp", """            const bool liveBlock = active && *existing == active->block;""", """            // An unresolved catalog reference is not a proven TXT edit.
            // Never merge a missing placeholder into a manually changed block.
            // Keep its prior source baseline as well, so the next complete
            // source can still be compared with the actual previous TXT.
            if(mergeableManualIds && mergeableManualIds->contains(old.id) && unresolvedSlots){
                const auto pending=unresolvedSlots->find(incoming.id);
                if(pending!=unresolvedSlots->end()){
                    const bool incomplete=std::any_of(pending->second.begin(),pending->second.end(),
                        [&](std::size_t index){
                            return index>=safeIncoming.items.size() ||
                                safeIncoming.items[index].path.empty() ||
                                safeIncoming.items[index].title=="ITEM PENDENTE - NAO EXECUTAR";
                        });
                    bool edited=true;
                    if(sourceBaselines){
                        const auto prior=sourceBaselines->find(old.id);
                        if(prior!=sourceBaselines->end()){
                            edited=prior->second.size()!=old.items.size();
                            if(!edited)for(std::size_t j=0;j<old.items.size();++j){
                                if(sourceSignature(old.items[j])!=prior->second[j]){edited=true;break;}
                            }
                        }
                    }
                    if(incomplete && edited){
                        ++local.protectedBlocks;
                        local.skippedSourceBlockIds.insert(incoming.id);
                        continue;
                    }
                }
            }
            const bool liveBlock = active && *existing == active->block;""")

replace("src/ui/mainwindow.cpp", """            if(staged.prepared.unresolvedSlots.contains(b.id)) {
                hasIncomplete=true;continue;
            }""", """            if(staged.prepared.unresolvedSlots.contains(b.id)) {
                // A future block omitted from reconciliation must not advance
                // its baseline as if it had been accepted.
                report.skippedSourceBlockIds.insert(b.id);
                hasIncomplete=true;continue;
            }""")
replace("src/ui/mainwindow.cpp", """            report.untrackedManualIds.insert(futureReport.untrackedManualIds.begin(),
                                             futureReport.untrackedManualIds.end());""", """            report.untrackedManualIds.insert(futureReport.untrackedManualIds.begin(),
                                             futureReport.untrackedManualIds.end());
            report.skippedSourceBlockIds.insert(futureReport.skippedSourceBlockIds.begin(),
                                                futureReport.skippedSourceBlockIds.end());""")

replace("tests/sync_delete_vinheta_r21z12_tests.cpp", """    std::cout<<"R21Z12 PASS: apagar VHT + trocar musica + outras intactas\\n";""", """    // 1.0.16: a missing source reference cannot resurrect a locally
    // deleted occurrence next to its replacement or reorder the block.
    {
        Timeline t;check(t.addBlock(ar)&&t.addBlock(base),"phantom setup");
        check(t.startAt("2026-11-22",540),"phantom AR");
        check(t.deleteItem(base.items[1].id),"delete old item");
        Item op=base.items[1];op.id="OPERADOR|SUBSTITUTO";
        op.code="SUBSTITUTO";op.title="SUBSTITUTO.mp3";op.path="/Catarina/SUBSTITUTO.mp3";
        check(t.insertItem(base.id,op,base.items[2].id),"insert replacement");
        check(t.moveItem(base.items[6].id,base.id,base.items[4].id,InsertSide::Before),
              "manual move");
        const auto wanted=nomes(t);
        auto pending=base;
        pending.items[1].title="ITEM PENDENTE - NAO EXECUTAR";
        pending.items[1].path.clear();pending.items[1].type=ItemType::Other;
        std::map<std::string,std::set<std::size_t>> unresolved{{base.id,{1}}};
        Timeline::SyncReport report;
        for(int attempt=0;attempt<3;++attempt){
            check(t.synchronizeSources({pending},"2026-11-22",legacy,report,&origins,&legacy,false,&unresolved),
                  "partial sync accepted without overwriting manual edit");
            check(report.skippedSourceBlockIds.contains(base.id),"baseline must remain unchanged");
            check(nomes(t)==wanted,"deleted item stays deleted and manual order survives");
            check(t.current()->code=="NO_AR","AR stays unchanged");
        }
        check(t.synchronizeSources({base},"2026-11-22",legacy,report,&origins,&legacy),
              "complete unchanged source recovers");
        check(nomes(t)==wanted,"old source does not resurrect deleted item on recovery");
    }
    std::cout<<"R21Z12 PASS: apagar VHT + trocar musica + outras intactas\\n";""")

for p, src in changes.items():
    p.write_text(src, encoding="utf-8")
print("Patch candidato 1.0.16: proteção de edição manual contra TXT incompleto.")
