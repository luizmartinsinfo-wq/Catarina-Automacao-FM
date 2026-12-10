#include "audio_catalog.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace catarina::catalog;
namespace fs=std::filesystem;
static int checks=0;
void check(bool b,const std::string& info){++checks;if(!b)throw std::runtime_error("ACERVO_V06: "+info);}
void touch(const fs::path& p){fs::create_directories(p.parent_path());std::ofstream(p,std::ios::binary)<<"AUDIOTEST";}
const Record* named(const Catalog& c,const std::string& filename){
    for(const auto& r:c.records())if(r.filename==filename)return &r;
    return nullptr;
}
int main(){
    const auto temp=fs::temp_directory_path()/"catarina_v06_acervo_tests";
    fs::remove_all(temp);
    try{
        const auto root=temp/"Acervo de Radio";
        touch(root/"Musicas"/"musica a.mp3");
        touch(root/"Musicas"/"musica b.mp3");
        touch(root/"Vinhetas Cantadas"/"entrada.wav");
        touch(root/"Comerciais"/"produto 1.mp3");
        touch(root/"Comerciais"/"produto 2.mp3");
        touch(root/"Locucoes"/"locucao.m4a");
        touch(root/"Musicas"/"nao_e_audio.txt");
        Catalog c;
        auto scan=c.scan(root);
        check(scan.foundFiles==6 && scan.newRecords==6,"le somente audios de forma recursiva");
        check(c.records().size()==6,"cadastro inicial com 6 registros");
        check(named(c,"musica a.mp3")->category=="MUSICA","identifica pasta de musica");
        check(named(c,"entrada.wav")->category=="VINHETA","identifica vinheta");
        check(named(c,"produto 1.mp3")->category=="COMERCIAL","identifica comercial");
        check(named(c,"produto 1.mp3")->code.starts_with("PC"),"comercial recebe somente codigo provisório");
        check(named(c,"produto 1.mp3")->code.size()==8,"codigo provisório nao colide com C001 do MAPA");
        check(named(c,"locucao.m4a")->category=="LOCUCAO","identifica locucao");
        const auto musicId=named(c,"musica a.mp3")->id;
        const auto musicCode=named(c,"musica a.mp3")->code;
        const auto commercialId=named(c,"produto 1.mp3")->id;
        const auto provisionalCode=named(c,"produto 1.mp3")->code;
        const auto otherCommercialId=named(c,"produto 2.mp3")->id;
        std::string err;
        catarina::txt::PlannedBlock beforeLink{"MAPA|2026-11-15|08:30","2026-11-15",510,
            "MAPA","C001","","MAPA.txt",false};
        SelectionJournal beforeJournal;
        check(resolve(beforeLink,c,beforeJournal).tokens[0].status=="NAO_ENCONTRADO",
            "codigo C001 nao pode tocar comercial atribuido aleatoriamente");
        check(resolve(catarina::txt::PlannedBlock{"MAPA|2026-11-15|08:31","2026-11-15",511,
            "MAPA",provisionalCode,"","MAPA.txt",false},c,beforeJournal).tokens[0].status=="CADASTRO_PENDENTE",
            "codigo provisório nao e executavel");
        check(c.changeCode(commercialId,"c001",err),"editar codigo C001 permite casefold");
        check(c.byId(commercialId)->code=="C001","codigo editado e permanente");
        const auto otherProvisional=c.byId(otherCommercialId)->code;
        check(c.changeCode(otherCommercialId,"C001",err),"comerciais diferentes compartilham codigo de grupo");
        check(c.byCode("C001").size()==2,"grupo comercial C001 tem 2 arquivos");
        check(c.changeCode(otherCommercialId,otherProvisional,err),"permite manter comercial antigo provisório");
        check(c.changeCode(commercialId,"M001",err),"codigo comercial livre");
        check(c.changeCode(commercialId,"C001",err),"restaura codigo anterior para testes legados");
        check(!c.changeCode(musicId,"C001",err),"impede codigo reservado aos comerciais nas musicas");
        const auto file=temp/"dados"/"acervo_v1.txt";
        check(c.save(file,err),"salva cadastro versionado");
        Catalog restored;
        check(restored.load(file,err),"reabre cadastro");
        check(restored.records().size()==6,"persistencia de registros");
        check(restored.byId(musicId)->code==musicCode,"codigo musical igual apos abrir");
        check(restored.byId(commercialId)->code=="C001","codigo manual persistiu");
        scan=restored.scan(root);
        check(scan.newRecords==0 && scan.unchanged==6,"reindexacao idempotente");
        fs::create_directories(root/"Musicas"/"2026");
        fs::rename(root/"Musicas"/"musica a.mp3",root/"Musicas"/"2026"/"musica a.mp3");
        scan=restored.scan(root);
        check(scan.newRecords==0 && scan.movedFiles==1,"movimento unico nao atribui codigo novo");
        check(restored.byId(musicId)->code==musicCode,"codigo preservado ao mover pasta");
        check(restored.byId(musicId)->path.find("2026")!=std::string::npos,"novo caminho salvo mantendo identidade");
        check(restored.save(file,err),"salva apos mover");
        Catalog restored2;
        check(restored2.load(file,err),"reabre apos mover");
        check(restored2.byId(musicId)->code==musicCode,"codigo apos segunda reabertura");
        // Um segundo comercial com o mesmo codigo entra no rodizio,
        // inclusive se o nome for diferente.
        touch(root/"Comerciais"/"backup"/"produto 1.mp3");
        scan=restored2.scan(root);
        check(scan.newRecords==1,"novo caminho com mesmo nome registrado separadamente");
        std::vector<std::string> sameNameIds;
        for(const auto& r:restored2.records())if(r.filename=="produto 1.mp3")sameNameIds.push_back(r.id);
        check(sameNameIds.size()==2,"duas identidades para duas copias com mesmo nome");
        const auto newId=sameNameIds[0]==commercialId?sameNameIds[1]:sameNameIds[0];
        check(restored2.changeCode(newId,"C001",err),"permite codigo duplicado so para o mesmo nome exato");
        check(restored2.byCode("C001").size()==2,"duas referencias C001 no cadastro");
        catarina::txt::PlannedBlock plan{"MAPA|2026-11-15|04:15","2026-11-15",255,"MAPA","VHT, C001, C042, +HC","","MAPA.txt",false};
        SelectionJournal journal;
        auto resolved=resolve(plan,restored2,journal);
        check(resolved.tokens.size()==4,"tokeniza expressao preservando codigo e comando");
        check(resolved.tokens[0].ok(),"VHT resolvido pela categoria vinheta");
        check(resolved.tokens[1].ok()&&resolved.tokens[1].code=="C001",
              "C001 com dois arquivos e grupo comercial valido");
        check(resolved.tokens[2].status=="NAO_ENCONTRADO","comercial ausente sinalizado");
        check(resolved.tokens[3].status=="COMANDO_PENDENTE","+HC nao recebe arquivo inventado");
        check(journal.changed(),"sorteio vinheta fixado");
        auto firstVht=resolved.tokens[0].recordId;
        const auto journalFile=temp/"dados"/"sorteios.txt";
        check(journal.save(journalFile,err),"salva fixacoes");
        SelectionJournal reread;
        check(reread.load(journalFile,err),"recupera fixacoes");
        auto second=resolve(plan,restored2,reread);
        check(second.tokens[0].recordId==firstVht,"vinheta fixa ao reabrir");
        check(!reread.changed(),"reconferencia nao modifica sorteios");
        // O sorteio da musica esta ligado ao ID do bloco + posicao.
        catarina::txt::PlannedBlock music{"GRADE|2026-11-15|04:15","2026-11-15",255,"GRADE","MUSIC, VHT MUSIC","","DOMINGO.txt",false};
        auto songs=resolve(music,restored2,reread);
        check(songs.tokens.size()==3 && songs.pending==0,"MUSIC, VHT MUSIC separados em tres itens");
        check(songs.tokens[0].recordId!=songs.tokens[2].recordId,"nao repete enquanto houver outras musicas");
        auto frozen=songs.tokens[0].recordId;
        check(reread.save(journalFile,err),"salva musica selecionada");
        SelectionJournal again;
        check(again.load(journalFile,err),"rele sorteios da musica");
        auto recomputed=resolve(music,restored2,again);
        check(recomputed.tokens[0].recordId==frozen,"reabertura mantem a musica");
        touch(root/"Musicas"/"musica c.mp3");
        scan=restored2.scan(root);
        check(scan.newRecords==1,"nova musica cadastrada");
        check(resolve(music,restored2,again).tokens[0].recordId==frozen,"nova musica nao embaralha sorteio fixo");
        fs::remove(fs::path(std::u8string(
            reinterpret_cast<const char8_t*>(restored2.byId(frozen)->path.data()),
            restored2.byId(frozen)->path.size())));
        check(resolve(music,restored2,again).tokens[0].status=="FIXADO_AUSENTE","falta de arquivo fixado nao dispara sorteio substituto");
        // Caminho de acervo indisponivel nao apaga o catalogo existente.
        const auto countBefore=restored2.records().size();
        scan=restored2.scan(temp/"NAO_EXISTE");
        check(!scan.warnings.empty()&&restored2.records().size()==countBefore,"pasta desconectada preserva cadastro");
        // Arquivo corrompido nao destrói o estado em memoria, nem e sobrescrito.
        const auto broken=temp/"dados"/"broken.txt";
        {std::ofstream out(broken);out<<"VERSAO_INVALIDA\n";}
        check(!restored2.load(broken,err),"cadastro corrompido rejeitado");
        check(restored2.records().size()==countBefore,"cadastro existente continua intacto");
        auto noTokens=music; noTokens.codes="";
        check(resolve(noTokens,restored2,again).tokens.empty(),"bloco vazio seguro");
        // SEGURANCA: mesmo filename nao e prova de que o audio seja o mesmo.
        const auto oldProduct=restored2.byId(otherCommercialId)->path;
        const auto oldCode=restored2.byId(otherCommercialId)->code;
        fs::remove(fs::path(std::u8string(
            reinterpret_cast<const char8_t*>(oldProduct.data()),oldProduct.size())));
        const auto unrelated=root/"Comerciais"/"nova pasta"/"produto 2.mp3";
        fs::create_directories(unrelated.parent_path());
        {std::ofstream out(unrelated,std::ios::binary);out<<"OUTRO ANUNCIANTE E OUTRO AUDIO";}
        scan=restored2.scan(root);
        check(scan.newRecords==1 && scan.movedFiles==0,
            "novo audio com mesmo nome e conteudo diferente nao herda codigo");
        check(restored2.byId(otherCommercialId)->code==oldCode,
            "codigo antigo preservado como referencia ausente");
        check(!Catalog::available(*restored2.byId(otherCommercialId)),
            "vinculo antigo nao muda silenciosamente para novo arquivo");
        check(restored2.save(file,err),"salva cadastro com duplicata permitida");
        Catalog last;
        check(last.load(file,err),"carrega persistencia com duplicata do mesmo nome");
        check(last.byCode("C001").size()==2,"duplicata permitida persiste");
        const auto accented=temp/"acervo_acentos";
        touch(accented/fs::path(u8"Músicas")/fs::path(u8"faixa ç.mp3"));
        Catalog accentedCatalog;
        const auto accentedScan=accentedCatalog.scan(accented);
        check(accentedScan.newRecords==1 &&
              accentedCatalog.records()[0].category=="MUSICA",
              "aceita categorias de pasta com acentos UTF-8");
        std::cout<<"ACERVO V0.6 OK: "<<checks<<" verificacoes.\n";
    } catch(const std::exception& ex){
        fs::remove_all(temp);
        std::cerr<<ex.what()<<'\n';return 1;
    }
    fs::remove_all(temp);
}
