#include "plan_staging.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace fs=std::filesystem;
using namespace catarina;

namespace {
int checks=0;
void expect(bool correct,const std::string& name) {
    ++checks;
    if(!correct)throw std::runtime_error("FALHOU: "+name);
}
void write(const fs::path& path,const std::string& data) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path,std::ios::binary|std::ios::trunc);
    out<<data;
    if(!out)throw std::runtime_error("Nao foi possivel gravar teste");
}
txt::PlannedBlock block(std::string source,std::string date,int minute,std::string codes) {
    txt::PlannedBlock b;
    b.id=source+"|"+date+"|"+std::to_string(minute);
    b.source=std::move(source);b.date=std::move(date);b.minuteOfDay=minute;
    b.codes=std::move(codes);b.program="PROGRAMA TESTE";
    return b;
}
}

int main() {
    const fs::path root=fs::temp_directory_path()/
        ("catarina_staging_v07_"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        write(root/"audios"/"Musicas"/"musica.mp3", "musica correta 2026");
        write(root/"audios"/"Vinhetas"/"vinheta.mp3", "vinheta correta 2026");
        write(root/"audios"/"Comerciais"/"anunciante.mp3", "comercial correto 2026");
        catalog::Catalog catalog;
        const auto scan=catalog.scan(root/"audios");
        expect(scan.foundFiles==3 && scan.newRecords==3,"acervo base de 3 arquivos");
        const catalog::Record *commercial=nullptr;
        for(const auto& r:catalog.records()) if(r.category=="COMERCIAL")commercial=&r;
        expect(commercial!=nullptr && commercial->code.starts_with("PC"),"comercial sem C aleatorio");
        std::string error;
        expect(catalog.changeCode(commercial->id,"C001",error),"vinculacao explicita comercial");
        const auto commercialId=commercial->id;
        commercial=catalog.byId(commercialId);
        expect(commercial!=nullptr && commercial->code=="C001","C001 apos vinculacao");

        txt::ReadResult source;
        source.blocks.push_back(block("MAPA","2026-11-16",8*60,"VHT C001"));
        source.blocks.push_back(block("GRADE","2026-11-16",8*60,"VHT MUSIC"));
        source.blocks.push_back(block("GRADE","2026-11-17",0,"MUSIC"));
        catalog::SelectionJournal journal;
        auto ready=staging::prepare(source,catalog,journal);
        expect(ready.ready() && ready.blockCount==3 && ready.itemCount==5,"preparo total de 3 blocos 5 itens");
        expect(ready.timeline.blocks()[0].type==BlockType::Commercial,"MAPA primeiro no empate");
        expect(ready.timeline.blocks()[1].type==BlockType::Musical,"GRADE segundo no empate");
        expect(ready.timeline.blocks()[2].date=="2026-11-17","virada de dia preservada");
        expect(ready.timeline.blocks()[0].items[1].code=="C001","comercial correto no MAPA");
        expect(ready.timeline.blocks()[0].items[1].type==ItemType::Commercial,"tipo comercial");
        const auto stableId=ready.timeline.blocks()[1].items[1].id;
        const auto stablePath=ready.timeline.blocks()[1].items[1].path;
        expect(!stableId.empty() && !stablePath.empty(),"ocorrencia com ID e caminho");
        auto again=staging::prepare(source,catalog,journal);
        expect(again.ready() && again.timeline.blocks()[1].items[1].id==stableId,
               "IDs estaveis apos releitura");
        expect(again.timeline.blocks()[1].items[1].path==stablePath,"sorteio fixo sem troca");
        expect(journal.changed(),"primeira escolha do sorteio a fixar");

        expect(ready.timeline.startFromBeginning(),"reproducao da fila preparada");
        expect(ready.timeline.next() && ready.timeline.next(),"passar MAPA para GRADE");
        expect(ready.timeline.current()->type==ItemType::Vinheta,"ordem musical apos MAPA");
        for(int i=0;i<3;++i)ready.timeline.next();
        expect(ready.timeline.exhausted(),"parar ao fim sem reiniciar");

        auto unknown=source;
        unknown.blocks[0].codes="VHT C999";
        auto bad=staging::prepare(unknown,catalog,journal);
        expect(bad.ready() && bad.missingCount==1 && bad.timeline.blocks().size()==3,
               "codigo ausente preservado na playlist, sem descartar blocos");
        expect(bad.timeline.blocks()[0].items[1].code=="C999" &&
               bad.timeline.blocks()[0].items[1].path.empty() &&
               bad.timeline.blocks()[0].items[1].title.find("AUDIO AUSENTE")!=std::string::npos,
               "slot ausente mantem codigo e caminho vazio");
        auto unsupported=source;
        unsupported.blocks[1].codes="VHT +HC MUSIC";
        bad=staging::prepare(unsupported,catalog,journal);
        expect(!bad.ready() && bad.timeline.blocks().empty(),"comando nao implementado bloqueado");
        auto missingMap=source;
        missingMap.errors.push_back("MAPA: pasta de rede desconectada");
        bad=staging::prepare(missingMap,catalog,journal);
        expect(!bad.ready() && bad.timeline.blocks().empty(),"MAPA indisponivel impede parcial");
        auto hard=source;
        hard.blocks[1].hardStart=true;
        bad=staging::prepare(hard,catalog,journal);
        expect(bad.ready() && bad.timeline.blocks().size()==3 &&
               bad.timeline.blocks()[1].hardStart,
               "horario rigido preservado na playlist sem virar comum");
        txt::ReadResult empty;
        bad=staging::prepare(empty,catalog,journal);
        expect(!bad.ready() && bad.timeline.blocks().empty(),"plano vazio nunca exportado");

        // Comando que foi resolvido na conferencia, mas arquivo mudou SEM mudar nome.
        write(root/"audios"/"Musicas"/"musica.mp3","arquivo ERRADO mesmo nome");
        bad=staging::prepare(source,catalog,journal);
        expect(!bad.ready() && bad.timeline.blocks().empty(),"assinatura detecta substituicao do audio");
        write(root/"audios"/"Musicas"/"musica.mp3","musica correta 2026");
        expect(staging::prepare(source,catalog,journal).ready(),"recuperacao apos restaurar audio");
        fs::remove(root/"audios"/"Comerciais"/"anunciante.mp3");
        bad=staging::prepare(source,catalog,journal);
        expect(bad.ready() && bad.missingCount==1 &&
               bad.timeline.blocks()[0].items[1].path.empty(),
               "comercial sumido vira item visivel, sem mudar o restante da playlist");

        // Teste ponta a ponta: dois TXT oficiais com mesma hora em 48h.
        write(root/"GRADE"/"SEGUNDA.txt","08:00 VHT MUSIC\n");
        write(root/"MAPA"/"MAPA.txt","[SEGUNDA]\n08:00 VHT C001\n[TERCA]\n00:00 C001\n");
        const auto loaded=txt::readWindow(root/"GRADE",root/"MAPA","2026-11-16",2);
        expect(loaded.errors.empty() && loaded.blocks.size()==3,
               "leitura conjunta de TXT para segunda/terca");
        expect(loaded.blocks[0].source=="MAPA" && loaded.blocks[1].source=="GRADE",
               "empate real dos TXT preserva MAPA antes da GRADE");
        // O comercial foi removido no teste anterior; restaura exatamente os bytes.
        write(root/"audios"/"Comerciais"/"anunciante.mp3", "comercial correto 2026");
        const auto realReady=staging::prepare(loaded,catalog,journal);
        expect(realReady.ready() && realReady.itemCount==5,
               "TXT -> cadastro -> selecao -> timeline completa");
        expect(realReady.timeline.blocks()[2].date=="2026-11-17",
               "bloco real apos meia-noite");
        const auto idBefore=realReady.timeline.blocks()[0].items[0].id;
        expect(staging::prepare(loaded,catalog,journal).timeline.blocks()[0].items[0].id==idBefore,
               "reler TXT nao inventa novo item ID");
        fs::remove_all(root);
        std::cout<<"OK - GradeMapaStagingV07: "<<checks<<" verificacoes\n";
        return 0;
    } catch(const std::exception& ex) {
        std::cerr<<ex.what()<<'\n';
        std::error_code ec;fs::remove_all(root,ec);
        return 1;
    }
}
