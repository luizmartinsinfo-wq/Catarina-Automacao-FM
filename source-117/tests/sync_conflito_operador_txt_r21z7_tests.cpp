#include "timeline.hpp"
#include <cstdlib>
#include <iostream>
#include <set>
#include <vector>

using namespace catarina;

void require(bool condition,const char* message){
    if(!condition){std::cerr<<"ERRO R21Z7: "<<message<<'\n';std::abort();}
}
Block makeBlock(int hour,const std::string& song){
    Block b;
    b.date="2026-11-22";b.minuteOfDay=hour*60;
    b.id=std::string("GRADE|2026-11-22|")+(hour<10?"0":"")+std::to_string(hour)+":00";
    b.type=BlockType::Musical;b.label="GRADE";
    b.items.push_back({b.id+"#0",song,song,"/acervo/"+song+".mp3",ItemType::Music,180});
    return b;
}
const Block& blockAt(const Timeline& timeline,int hour){
    for(const auto& b:timeline.blocks())if(b.minuteOfDay==hour*60)return b;
    std::abort();
}
std::vector<std::string> signatures(const Block& b){
    std::vector<std::string> result;
    for(const auto& item:b.items)result.push_back(Timeline::sourceSignature(item));
    return result;
}
bool has(const Block& b,const std::string& code){
    for(const auto& item:b.items)if(item.code==code)return true;
    return false;
}
int main(){
    Timeline tl;
    const auto playing=makeBlock(9,"AR-ATUAL");
    const auto base=makeBlock(10,"MUSICA-ORIGINAL");
    const auto clear=makeBlock(11,"FONTE-ORIGINAL");
    require(tl.addBlock(playing)&&tl.addBlock(base)&&tl.addBlock(clear),"blocos iniciais");
    require(tl.startAt("2026-11-22",9*60),"iniciar NO AR");
    const auto current=tl.current()->id;
    Timeline::SourceBaselines baselines;
    baselines[base.id]=signatures(base);baselines[clear.id]=signatures(clear);
    const std::set<std::string> locked{base.id};
    // Operador retirou A e colocou B na mesma posicao.
    require(tl.deleteItem(base.items[0].id),"operador remove A");
    const Item local{"manual-uuid-999","B-OPERADOR","B-OPERADOR",
                     "/acervo/B-OPERADOR.mp3",ItemType::Music,200};
    require(tl.insertItem(base.id,local),"operador coloca B");
    // TXT muda A -> C; manter B + C sem substituir nenhum.
    auto remote=makeBlock(10,"C-TXT");
    auto untouched=makeBlock(11,"FONTE-ORIGINAL");
    Timeline::SyncReport report;
    require(tl.synchronizeSources({remote,untouched},"2026-11-22",locked,report,
                                  &baselines,&locked),"primeira sincronizacao");
    require(report.mergedTxtItems==1,"novo audio TXT adicionado");
    require(blockAt(tl,10).items.size()==2 && has(blockAt(tl,10),"B-OPERADOR") &&
            has(blockAt(tl,10),"C-TXT"),"B e C coexistem no mesmo bloco");
    require(tl.current()->id==current,"NO AR nunca se altera");
    // A leitura seguinte nao pode duplicar C. A origem fica em baseline novo.
    baselines[base.id]=signatures(remote);
    const auto rev=tl.revision();
    Timeline::SyncReport repeat;
    require(tl.synchronizeSources({remote,untouched},"2026-11-22",locked,repeat,
                                  &baselines,&locked),"mesmo TXT repetido");
    require(tl.revision()==rev && blockAt(tl,10).items.size()==2,"sem duplicacao a cada 30 segundos");
    // Operador exclui C: reimportar TXT identico NAO ressuscita C.
    std::string idC;
    for(const auto& item:blockAt(tl,10).items)if(item.code=="C-TXT")idC=item.id;
    require(!idC.empty() && tl.deleteItem(idC),"operador exclui C");
    Timeline::SyncReport afterDelete;
    require(tl.synchronizeSources({remote,untouched},"2026-11-22",locked,afterDelete,
                                  &baselines,&locked),"rever TXT depois de apagar");
    require(blockAt(tl,10).items.size()==1 && !has(blockAt(tl,10),"C-TXT"),
            "C apagada pelo operador nao reaparece");
    // Outra mudanca de TXT C -> D adiciona D, preservando B.
    remote=makeBlock(10,"D-TXT");
    Timeline::SyncReport subsequent;
    require(tl.synchronizeSources({remote,untouched},"2026-11-22",locked,subsequent,
                                  &baselines,&locked),"TXT subsequente");
    require(blockAt(tl,10).items.size()==2 && has(blockAt(tl,10),"B-OPERADOR") &&
            has(blockAt(tl,10),"D-TXT"),"B e D coexistem");
    // Sem baseline comprovado, nenhum audio supostamente original reaparece.
    Timeline untracked;
    require(untracked.addBlock(playing)&&untracked.addBlock(base),"sem baseline setup");
    require(untracked.startAt("2026-11-22",9*60),"inicio sem baseline");
    require(untracked.deleteItem(base.items[0].id),"exclusao anterior");
    Timeline::SourceBaselines absent;
    Timeline::SyncReport unknown;
    require(untracked.synchronizeSources({base},"2026-11-22",locked,unknown,
                                         &absent,&locked),"sync de origem antiga");
    require(blockAt(untracked,10).items.empty() && unknown.untrackedManualBlocks==1,
            "sem origem comprovada jamais ressuscitar audio excluido");
    // Sem bloqueio manual, o novo TXT deve continuar substituindo normalmente.
    Timeline automatic;
    require(automatic.addBlock(playing)&&automatic.addBlock(base),"normal setup");
    require(automatic.startAt("2026-11-22",9*60),"normal play");
    Timeline::SyncReport autoReport;
    require(automatic.synchronizeSources({remote},"2026-11-22",{},autoReport,
                                         &baselines,&locked),"sync automatica");
    require(blockAt(automatic,10).items.size()==1 && has(blockAt(automatic,10),"D-TXT"),
            "automatico continua substituindo sem conflito");
    // Clique explicito de quem migrou da R21Z6: sem baseline da fonte,
    // so apos a confirmacao acrescentar o audio novo sem remover o local.
    Timeline migrated;
    require(migrated.addBlock(playing)&&migrated.addBlock(base),"migracao setup");
    require(migrated.startAt("2026-11-22",9*60),"migracao start");
    require(migrated.deleteItem(base.items[0].id),"migracao exclui A");
    require(migrated.insertItem(base.id,local),"migracao insere B");
    Timeline::SyncReport approval;
    require(migrated.synchronizeSources({makeBlock(10,"C-TXT")},"2026-11-22",locked,
                                  approval,&absent,&locked,true),"mesclagem explicitamente autorizada");
    require(blockAt(migrated,10).items.size()==2 && has(blockAt(migrated,10),"B-OPERADOR")
            && has(blockAt(migrated,10),"C-TXT"),"forca conserva B e acrescenta C");
    // Inserir um titulo antes de dois existentes na origem nao duplica os
    // subsequentes: a diferenca e por contagem de ocorrencias, nao por indice.
    Timeline insertion;
    const auto original=makeBlock(10,"A-ORIGINAL");
    auto a=original.items.front();
    auto b=a;b.id=original.id+"#1";b.code="B-ORIGINAL";b.title=b.code;b.path="/acervo/B-ORIGINAL.mp3";
    Block oldSource=original;oldSource.items.push_back(b);
    require(insertion.addBlock(playing)&&insertion.addBlock(oldSource),"insercao setup");
    require(insertion.startAt("2026-11-22",9*60),"insercao start");
    Timeline::SourceBaselines oldBaseline;oldBaseline[oldSource.id]=signatures(oldSource);
    // uma alteracao local trava o bloco sem eliminar a fonte original
    auto manual=local;manual.id="manual-local-insertion";
    require(insertion.insertItem(oldSource.id,manual),"insercao manual");
    Block remoteInserted=oldSource;
    auto fresh=a;fresh.id=original.id+"#0";fresh.code="X-NOVO";fresh.title=fresh.code;fresh.path="/acervo/X-NOVO.mp3";
    a.id=original.id+"#1";b.id=original.id+"#2";
    remoteInserted.items={fresh,a,b};
    Timeline::SyncReport insertReport;
    require(insertion.synchronizeSources({remoteInserted},"2026-11-22",locked,insertReport,
                                         &oldBaseline,&locked),"insercao no inicio do TXT");
    require(insertReport.mergedTxtItems==1 && blockAt(insertion,10).items.size()==4,
            "apenas X novo sem duplicar A ou B");
    std::cout<<"R21Z7: mescla operador + TXT, sem repeticao, sem fantasmas, NO AR protegido OK\n";
}
