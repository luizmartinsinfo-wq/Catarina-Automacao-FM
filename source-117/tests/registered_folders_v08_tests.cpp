#include "registered_folders.hpp"
#include "audio_catalog.hpp"
#include "plan_staging.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <set>
#include <string>
namespace fs=std::filesystem;
using namespace catarina::catalog;
int main(){
 int checks=0;
 auto check=[&](bool good,const std::string& what){++checks;if(!good)throw std::runtime_error(what);};
 const auto root=fs::temp_directory_path()/"catarina_pastas_v08_test";
 fs::remove_all(root);
 try {
 auto addAudio=[&](const fs::path& file,const std::string& content){fs::create_directories(file.parent_path());std::ofstream f(file,std::ios::binary);f<<content;};
 addAudio(root/"musicas"/"a.mp3","audio a");
 addAudio(root/"musicas"/"b.mp3","audio b");
 addAudio(root/"musicas"/"subpasta"/"ignore.mp3","NAO escanear subpastas");
 addAudio(root/"vinheta_longa"/"abertura.mp3","vinheta A");
 addAudio(root/"vinheta_curta"/"curta.mp3","vinheta B");
 addAudio(root/"comerciais"/"C001 - mercado.mp3","mercado");
 addAudio(root/"comerciais"/"C006_ótica.mp3","otica");
 addAudio(root/"comerciais"/"C008.mp3","outra");
 addAudio(root/"comerciais"/"SEM CODIGO.mp3","PENDENTE");
 addAudio(root/"comerciais"/"C009 - anunciante A.mp3","A");
 addAudio(root/"comerciais"/"C009 - anunciante B.mp3","B");
 FolderRegistry folders;Catalog catalog;std::string error;
 check(folders.add("MUSIC","MUSICA",root/"musicas",error),"cadastra pasta MUSIC");
 check(folders.add("VHT","VINHETA",root/"vinheta_longa",error),"cadastra pasta VHT");
 check(folders.add("V","VINHETA",root/"vinheta_curta",error),"cadastra outra pasta de vinhetas V");
 check(folders.add("COMERCIAIS","COMERCIAL",root/"comerciais",error),"cadastra comerciais sem codigo unico");
 check(!folders.add("V","VINHETA",root/"vinheta_longa",error),"impede codigo de pasta repetido");
 check(!folders.add("MUSIC","VINHETA",root/"vinheta_curta",error),"impede dois comandos MUSIC");
 check(!folders.add("C001","MUSICA",root/"comerciais",error),"C001 reservado ao MAPA");
 auto scanAll=[&]{for(const auto& f:folders.folders()){auto r=catalog.scanRegistered(f,&folders);check(r.warnings.empty()||f.category=="COMERCIAL","escaneamento normal sem avisos inesperados");}};
 scanAll();
 check(catalog.records().size()==10,"10 audios cadastrados; subpasta ignorada");
 check(catalog.byCode("C009").size()==2,"C009 reconhece dois audios em rodizio");
 check(catalog.byCode("C001").size()==1&&catalog.byCode("C006").size()==1&&catalog.byCode("C008").size()==1,"comerciais C001 C006 C008 reconhecidos");
 check(catalog.byFolder(folders.byCode("VHT")->id).size()==1,"VHT escolhe so a pasta de vinhetas longa");
 check(catalog.byFolder(folders.byCode("V")->id).size()==1,"V escolhe outra pasta da mesma categoria");
 std::set<std::string> musicCodes;
 for(const auto* r:catalog.byFolder(folders.byCode("MUSIC")->id)){
   check(r->code.starts_with("MUSIC")&&r->code.size()==11,"codigo individual tem prefixo da pasta");
   musicCodes.insert(r->code);
 }
 check(musicCodes.size()==2,"codigos individuais musicais distintos");
 // Audio copiado DEPOIS de cadastrar a pasta ganha codigo individual sob demanda.
 addAudio(root/"musicas"/"novo_depois.mp3","novo arquivo depois do cadastro");
 bool changed=false;
 check(catalog.ensureRegisteredFile(root/"musicas"/"novo_depois.mp3",folders,changed,error)&&changed,
       "arquivo novo ganha codigo individual sem recadastrar pasta");
 auto newCode=catalog.records().back().code;
 check(newCode.starts_with("MUSIC")&&newCode.size()==11,"novo codigo recebe prefixo da pasta");
 const auto newSize=catalog.records().size();
 check(catalog.ensureRegisteredFile(root/"musicas"/"novo_depois.mp3",folders,changed,error)&&!changed&&catalog.records().size()==newSize,
       "segunda consulta nao duplica nem modifica codigo");
 check(catalog.records().back().code==newCode,"codigo do novo audio permanece estavel");
 check(!catalog.ensureRegisteredFile(root/"musicas"/"subpasta"/"ignore.mp3",folders,changed,error),
       "subpasta nao herda cadastro sem autorizacao");
 const auto filenameBefore=catalog.byCode(*musicCodes.begin()).front()->filename;
 const auto musicId=catalog.byCode(*musicCodes.begin()).front()->id;
 check(catalog.changeCode(musicId,"MINHA123",error),"operador pode editar codigo de audio");
 check(catalog.byId(musicId)->filename==filenameBefore,"nao renomeia MP3");
 check(!catalog.changeCode(musicId,"C001",error),"musica nao ganha codigo comercial");
 check(catalog.save(root/"dados"/"catalogo.txt",error),"salva cadastro V3");
 check(folders.save(root/"dados"/"pastas.txt",error),"salva pastas V1");
 Catalog reopened;FolderRegistry reopenedFolders;
 check(reopened.load(root/"dados"/"catalogo.txt",error),"reabre acervo V3");
 check(reopenedFolders.load(root/"dados"/"pastas.txt",error),"reabre pastas");
 check(reopened.byId(musicId)->code=="MINHA123","codigo editado permanente");
 check(reopenedFolders.folders().size()==4,"pastas persistidas");
 for(const auto& f:reopenedFolders.folders()){
   const auto before=reopened.records().size();auto r=reopened.scanRegistered(f,&reopenedFolders);
   check(r.newRecords==0&&reopened.records().size()==before,"reindexacao nao muda codigo");
 }
 catarina::txt::PlannedBlock grade{"GRADE|2026-11-16|08:00","2026-11-16",480,"GRADE","MUSIC, VHT, V, MUSIC","","SEGUNDA.txt",false};
 SelectionJournal journal;PoolCache cache;
 auto result=resolve(grade,reopened,journal,&cache,&reopenedFolders);
 check(result.tokens.size()==4&&result.pending==0,"resolver MUSIC, VHT, V e MUSIC por pastas distintas");
 check(result.tokens[1].recordId!=result.tokens[2].recordId,"V e VHT nao misturam vinhetas");
 check(result.tokens[0].recordId!=result.tokens[3].recordId,"nao repete musica quando ha outras");
 const auto frozen=result.tokens[0].recordId;
 catarina::txt::ReadResult imported;
 imported.blocks.push_back(grade);
 auto mapValid=grade;mapValid.id="MAPA|2026-11-16|08:00";mapValid.source="MAPA";mapValid.codes="C001, C006, C008";
 imported.blocks.insert(imported.blocks.begin(),mapValid);
 auto prepared=catarina::staging::prepare(imported,reopened,journal,&reopenedFolders);
 check(prepared.ready()&&prepared.blockCount==2&&prepared.itemCount==7,
       "staging real monta MAPA e GRADE com pastas manuais sem tocar player");
 check(journal.save(root/"dados"/"selections.txt",error),"grava selecoes");
 SelectionJournal persisted;check(persisted.load(root/"dados"/"selections.txt",error),"reabre selecoes");
 check(resolve(grade,reopened,persisted,nullptr,&reopenedFolders).tokens[0].recordId==frozen,"sorteio nao muda ao reler");
 auto map=grade;map.source="MAPA";map.codes="C001 C006 C008";
 check(resolve(map,reopened,persisted,nullptr,&reopenedFolders).pending==0,"comerciais existentes identificados no MAPA");
 auto notConfigured=grade;notConfigured.codes="OUTROCOMANDO";
 check(resolve(notConfigured,reopened,persisted,nullptr,&reopenedFolders).pending==1,"sem pasta cadastrada nao inventa categoria");
 check(reopenedFolders.changePrefix(reopenedFolders.byCode("VHT")->id,"VHT2",error),"edita codigo da pasta");
 check(reopened.byId(musicId)->code=="MINHA123","codigo individual nao alterado ao mudar codigo de pasta");
 // REV6.12.5: uma escolha FIXADA permanece o mesmo audio quando a pasta
 // de vinhetas e renomeada. Nenhum novo sorteio substitui essa escolha.
 const auto renamed=resolve(grade,reopened,persisted,nullptr,&reopenedFolders);
 check(renamed.pending==0 && renamed.tokens[1].recordId==result.tokens[1].recordId,
       "vinheta fixada permanece identica apos renomear VHT para VHT2");
 auto movedFolder=root/"musicas_novo";fs::rename(root/"musicas",movedFolder);
 auto id=reopenedFolders.byCode("MUSIC")->id;
 check(reopenedFolders.changePath(id,movedFolder,error),"operador muda caminho da pasta");
 const auto newScan=reopened.scanRegistered(*reopenedFolders.byId(id),&reopenedFolders);
 check(newScan.movedFiles==3&&newScan.newRecords==0,"mover pasta preserva registros e codigos");
 check(reopened.byId(musicId)->code=="MINHA123","codigo continua apos movimento");
 check(reopenedFolders.remove(reopenedFolders.byCode("V")->id,error),"desvincula V sem apagar arquivos");
 auto onlyV=grade;onlyV.codes="V";
 check(resolve(onlyV,reopened,persisted,nullptr,&reopenedFolders).pending==1,"pasta desvinculada nao pode ser sorteada");
 check(fs::exists(root/"vinheta_curta"/"curta.mp3"),"arquivo permanece intacto");
 // REV6.14.2: recriar a pasta nao deve impedir marcadores de noticia.
 const auto news=root/"noticias"/"previsao.wav";
 addAudio(news,"noticia");
 FolderRegistry newsFolders;Catalog newsCatalog;
 check(newsFolders.add("NOTICIAS","GERAL",news.parent_path(),error),"pasta noticias");
 check(newsCatalog.scanRegistered(*newsFolders.byCode("NOTICIAS"),&newsFolders).newRecords==1,"noticia cadastrada");
 const auto oldNews=newsCatalog.records().front();
 check(newsFolders.remove(oldNews.folderId,error),"remove vinculo da pasta antiga");
 check(newsFolders.add("NOTICIAS2","GERAL",news.parent_path(),error),"recadastra pasta com novo ID");
 check(newsFolders.byCode("NOTICIAS2")->id!=oldNews.folderId,"reproduz conflito real de ID");
 check(!newsCatalog.ensureRegisteredFile(news,newsFolders,changed,error)&&!changed,"cadastro normal continua bloqueando conflito");
 std::string markerId;
 check(newsCatalog.ensureMarkerFile(news,newsFolders,markerId,changed,error)&&!changed,"marcadores abrem apesar da pasta recadastrada");
 check(markerId==oldNews.id&&newsCatalog.records().size()==1,"mesma identidade de marcadores, sem duplicata");
 const auto* savedNews=newsCatalog.byId(markerId);
 check(savedNews&&savedNews->code==oldNews.code&&savedNews->folderId==oldNews.folderId&&savedNews->category==oldNews.category&&savedNews->signature==oldNews.signature,"nenhuma transferencia ou recodificacao silenciosa");
 FolderRegistry noFolders;
 check(newsCatalog.ensureMarkerFile(news,noFolders,markerId,changed,error)&&!changed&&markerId==oldNews.id,"arquivo conhecido ainda editavel sem pasta ativa");
 const auto unregistered=root/"temporarios"/"outro.wav";addAudio(unregistered,"fora do cadastro");
 check(!newsCatalog.ensureMarkerFile(unregistered,noFolders,markerId,changed,error)&&markerId.empty()&&!changed,"nao inventa cadastro para arquivo desconhecido fora de pasta");
 const auto freshNews=news.parent_path()/"noticia nova.wav";addAudio(freshNews,"novo");
 check(newsCatalog.ensureMarkerFile(freshNews,newsFolders,markerId,changed,error)&&changed&&markerId!=oldNews.id,"noticia nova recebe ID proprio sob demanda");
 const auto freshId=markerId;
 check(newsCatalog.ensureMarkerFile(freshNews,newsFolders,markerId,changed,error)&&!changed&&markerId==freshId,"segunda abertura reutiliza ID novo");
 check(!newsCatalog.ensureMarkerFile(news.parent_path()/"ausente.wav",newsFolders,markerId,changed,error)&&markerId.empty(),"arquivo ausente protegido");
 check(newsCatalog.save(root/"dados"/"noticias.txt",error),"persiste catalogo de noticias");
 Catalog loadedNews;check(loadedNews.load(root/"dados"/"noticias.txt",error),"reabre catalogo de noticias");
 check(loadedNews.ensureMarkerFile(news,newsFolders,markerId,changed,error)&&!changed&&markerId==oldNews.id,"ID antigo preservado apos reiniciar");
 // 1.0: codigos iniciados por numeros, inclusive apos reiniciar.
 const auto digitRoot=root/"codigos_numericos";
 addAudio(digitRoot/"a"/"abertura.mp3","audio alfanumerico A");
 addAudio(digitRoot/"b"/"noticia.mp3","audio alfanumerico B");
 addAudio(digitRoot/"c"/"numerico.wav","audio numerico");
 FolderRegistry digitFolders;Catalog digitCatalog;
 check(FolderRegistry::validPrefix("9DAD")&&FolderRegistry::validPrefix("2026")&&FolderRegistry::validPrefix("87FM")&&FolderRegistry::validPrefix("1VINHETA"),"prefixos numericos e alfanumericos");
 check(!FolderRegistry::validPrefix("_9DAD")&&!FolderRegistry::validPrefix("9:DAD")&&!FolderRegistry::validPrefix("C001")&&!FolderRegistry::validPrefix("PAUSA"),"prefixos invalidos e reservados continuam protegidos");
 check(digitFolders.add("9dad","VINHETA",digitRoot/"a",error),"cadastra pasta 9DAD normalizando caixa");
 check(digitFolders.add("87FM","GERAL",digitRoot/"b",error),"cadastra pasta 87FM");
 check(digitFolders.add("2026","GERAL",digitRoot/"c",error),"cadastra pasta numerica");
 check(!digitFolders.add("9DAD","GERAL",digitRoot/"c",error),"codigo duplicado nao permitido");
 for(const auto& f:digitFolders.folders()){
   check(digitCatalog.scanRegistered(f,&digitFolders).newRecords==1,"scan de pasta com prefixo numerico");
   const auto audio=digitCatalog.byFolder(f.id);
   check(audio.size()==1&&audio.front()->code.starts_with(f.code)&&audio.front()->code.size()==f.code.size()+6,"codigo automatico com prefixo numerico");
 }
 const auto originalDigitId=digitCatalog.byFolder(digitFolders.byCode("87FM")->id).front()->id;
 const auto originalFilename=digitCatalog.byId(originalDigitId)->filename;
 check(digitCatalog.changeCode(originalDigitId,"1vinheta",error),"edita codigo individual iniciando por numero");
 check(digitCatalog.byId(originalDigitId)->code=="1VINHETA"&&digitCatalog.byId(originalDigitId)->filename==originalFilename,"normaliza codigo sem renomear audio");
 check(!digitCatalog.changeCode(originalDigitId,"C001",error),"comercial permanece reservado");
 check(Catalog::validCode("9DAD","COMERCIAL")&&Catalog::validCode("C001","COMERCIAL"),"codigo livre e formato legado");
 check(!Catalog::validCode("9:DAD","GERAL")&&!Catalog::validCode("-9DAD","GERAL"),"sintaxe invalida preservada");
 check(digitFolders.changePrefix(digitFolders.byCode("87FM")->id,"8FM",error),"edita prefixo numerico");
 check(digitCatalog.save(digitRoot/"catalogo.txt",error)&&digitFolders.save(digitRoot/"pastas.txt",error),"salva os dois cadastros");
 Catalog digitLoaded;FolderRegistry digitLoadedFolders;
 check(digitLoaded.load(digitRoot/"catalogo.txt",error)&&digitLoadedFolders.load(digitRoot/"pastas.txt",error),"reabre cadastros com codigos numericos");
 check(digitLoaded.byId(originalDigitId)->code=="1VINHETA"&&digitLoadedFolders.byCode("8fm"),"identidades persistem apos reiniciar");
 const auto gradeDir=digitRoot/"GRADE",mapaDir=digitRoot/"MAPA";
 fs::create_directories(gradeDir);fs::create_directories(mapaDir);
 {std::ofstream f(gradeDir/"DOMINGO.txt");f<<"08:00 9DAD 1VINHETA 2026\n";}
 {std::ofstream f(mapaDir/"DOMINGO.txt");f<<"08:10 9DAD 1VINHETA\n";}
 const auto checkTxt=[&](const std::string& context){
   const auto plan=catarina::txt::readWindow(gradeDir,mapaDir,"2026-12-06",1);
   check(plan.errors.empty()&&plan.blocks.size()==2,context+" le dois TXT");
   SelectionJournal digitJournal;
   for(const auto& block:plan.blocks){
     const auto resolved=resolve(block,digitLoaded,digitJournal,nullptr,&digitLoadedFolders);
     check(resolved.pending==0&&resolved.resolved==(block.source=="GRADE"?3:2),context+" resolve codigos "+block.source);
     check(resolved.tokens.at(1).recordId==originalDigitId,context+" seleciona audio exato por codigo numerico");
   }
 };
 checkTxt("modelo semanal");
 {std::ofstream f(gradeDir/"06-12-2026.txt");f<<"08:00 9DAD, 1VINHETA, 2026\n";}
 {std::ofstream f(mapaDir/"06-12-2026.txt");f<<"08:10 9DAD 1VINHETA\n";}
 checkTxt("TXT diario");
 {std::ofstream f(gradeDir/"06-12-2026.txt");f<<"08:00\n    9DAD\n    1VINHETA\n    2026\n";}
 checkTxt("TXT diario vertical");
 std::cout<<"PASTAS V0.8 OK: "<<checks<<" verificacoes.\n";
 }catch(const std::exception& ex){std::cerr<<"V08 FAILED: "<<ex.what()<<'\n';fs::remove_all(root);return 1;}
 fs::remove_all(root);
}
