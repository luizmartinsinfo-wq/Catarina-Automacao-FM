#include "direct_txt_plan.hpp"
#include "registered_folders.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace fs=std::filesystem;
using namespace catarina;
static void write(const fs::path& p,const std::string& data) {
    fs::create_directories(p.parent_path());
    std::ofstream file(p,std::ios::binary|std::ios::trunc);file<<data;
    if(!file)throw std::runtime_error("Erro ao gerar arquivo de teste");
}
int main() {
    const auto base=fs::temp_directory_path()/"catarina_audio_ausente_v092";
    fs::remove_all(base);
    int count=0;
    const auto check=[&](bool pass,const char* message){
        ++count;if(!pass)throw std::runtime_error(message);
    };
    try {
        write(base/"A/MUSICA/primeira.mp3","musica A");
        write(base/"A/MUSICA/segunda.mp3","musica B");
        write(base/"A/VINHETAS/abertura.mp3","vinheta A");
        write(base/"A/COMERCIAIS/C001 - primeiro.mp3","comercial A");
        write(base/"A/COMERCIAIS/C001 - segundo.mp3","comercial B");
        write(base/"GRADE/SEGUNDA.txt","08:00 MUSIC VHT MUSIC\n");
        write(base/"MAPA/SEGUNDA.txt","08:00 C001 C099 C001\n");
        catalog::FolderRegistry registry;
        std::string error;
        check(registry.add("MUSIC","MUSICA",base/"A/MUSICA",error),"Pasta musical");
        check(registry.add("VHT","VINHETA",base/"A/VINHETAS",error),"Pasta vinheta");
        check(registry.add("COMERCIAIS","COMERCIAL",base/"A/COMERCIAIS",error),"Pasta comercial");
        catalog::Catalog catalog;
        for(const auto& folder:registry.folders())catalog.scanRegistered(folder,&registry);
        check(registry.save(base/"dados/folders.txt",error),"Salvar pastas");
        check(catalog.save(base/"dados/catalog.txt",error),"Salvar acervo");
        direct::Request req{base/"GRADE",base/"MAPA",base/"dados/catalog.txt",
                            base/"dados/folders.txt",base/"dados/selections.txt","2026-11-16",1};
        auto prepared=direct::prepare(req);
        check(prepared.ready()&&prepared.prepared.blockCount==2&&prepared.prepared.itemCount==6,
              "Mantem todas as ocorrencias mesmo com C099 ausente");
        check(prepared.prepared.missingCount==1&&prepared.prepared.warnings.size()==1,
              "Relata um ausente sem bloqueio integral");
        const auto& blocks=prepared.prepared.timeline.blocks();
        check(blocks[0].type==BlockType::Commercial&&blocks[1].type==BlockType::Musical,
              "MAPA vem antes da GRADE no mesmo horario");
        const auto missing=blocks[0].items[1];
        check(missing.code=="C099"&&missing.path.empty()&&
              missing.title.find("AUDIO AUSENTE")!=std::string::npos,
              "Item ausente mantem codigo, slot e nenhum caminho de execucao");
        check(!missing.id.empty()&&blocks[0].items[0].path!=blocks[0].items[2].path,
              "Identidade estavel e rodizio C001 continua normal");
        check(prepared.selections.save(req.selectionsFile,error),"Persistir sorteios");
        auto second=direct::prepare(req);
        check(second.ready()&&second.prepared.timeline.blocks()[0].items[1].id==missing.id,
              "Releitura preserva ID de ocorrencia ausente");
        check(second.prepared.timeline.blocks()[0].items[0].path==blocks[0].items[0].path,
              "Releitura preserva comercial ja sorteado");
        // Remover apenas a versao ja sorteada de C001; a outra continua disponivel.
        const auto fixedPath=fs::path(blocks[0].items[0].path);
        fs::remove(fixedPath);
        auto disappeared=direct::prepare(req);
        check(disappeared.ready()&&disappeared.prepared.missingCount==2,
              "Comercial fixado e C099 ausentes aparecem separadamente");
        const auto& vanished=disappeared.prepared.timeline.blocks()[0].items[0];
        check(vanished.code=="C001"&&vanished.path.empty()&&vanished.id==blocks[0].items[0].id,
              "C001 nao troca pela outra versao do mesmo codigo");
        check(disappeared.prepared.timeline.blocks()[0].items[2].path==blocks[0].items[2].path,
              "Outro comercial ja fixado nao muda de caminho");
        check(disappeared.prepared.timeline.startFromBeginning(),"Inicia a fila com audio ausente");
        check(disappeared.prepared.timeline.current()->path.empty(),"O primeiro slot esta ausente");
        check(disappeared.prepared.timeline.next()&&disappeared.prepared.timeline.current()->code=="C099",
              "Avanca sem perder o codigo ausente seguinte");
        check(disappeared.prepared.timeline.next()&&
              !disappeared.prepared.timeline.current()->path.empty(),
              "Continua em audio valido, sem trocar ordem");
        fs::remove_all(base);
        std::cout<<"AUDIO_AUSENTE_V092_OK "<<count<<" verificacoes\n";
        return 0;
    }catch(const std::exception& e){
        std::cerr<<"AUDIO_AUSENTE_V092_FAIL "<<e.what()<<'\n';
        fs::remove_all(base);return 1;
    }
}
