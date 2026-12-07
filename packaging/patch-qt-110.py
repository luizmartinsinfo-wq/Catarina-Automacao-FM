"""1.0.10: commercial codes and explicit folder reconciliation. Apply after 1.0.9 hours."""
from pathlib import Path
import sys
root=Path(sys.argv[1])
def edit(rel, action):
    p=root/rel
    s=p.read_text(encoding="utf-8")
    def rep(old,new):
        nonlocal s
        if s.count(old)!=1:
            raise RuntimeError(f"{rel}: unexpected baseline ({s.count(old)}): {old[:140]}")
        s=s.replace(old,new,1)
    action(rep)
    p.write_text(s,encoding="utf-8")

def header(rep):
    rep("    int transferred = 0;","    int transferred = 0;\n    int removedRecords = 0;\n    int updatedRecords = 0;")
edit("src/core/audio_catalog.hpp",header)

def core(rep):
    # Keep Cnnn and old provisional codes reserved for commercials, but allow
    # the same syntax as other audio codes for commercial recordings.
    rep('    if(category=="COMERCIAL")return mapCode || provisional;',
        '    if(category=="COMERCIAL")return true;')
    rep('''    if(!validCode(code,it->category)){error="Codigo invalido para a categoria (comercial: C000 ate C999)";return false;}
    if(!it->folderId.empty()&&it->category=="COMERCIAL" &&
       !(code.size()==4 && code.front()=='C' &&
         std::all_of(code.begin()+1,code.end(),[](char c){return c>='0'&&c<='9';}))){
        error="Comercial cadastrado por pasta aceita apenas C000-C999";return false;
    }''','''    if(!validCode(code,it->category)){error="Codigo invalido para a categoria";return false;}
    if(it->category=="COMERCIAL" && (code=="PAUSA"||code=="TXT"||code=="TRILHA"||
        code=="GRADE"||code=="MAPA"||code=="HORA_CERTA"||code=="COMERCIAIS")){
        error="Codigo reservado a um comando operacional";return false;
    }''')
    rep('        else {error="Comercial precisa de C000-C999 no inicio do nome para integracao MAPA";return false;}','')
    rep('    record.code=owner->category=="COMERCIAL"?code:generateFolderCode(owner->code,&folders);',
        '    record.code=code.empty()?generateFolderCode(owner->code,&folders):code;')
    # No skip_permission_denied: a partial listing must never look like an empty folder.
    rep('''    fs::directory_iterator it(root,fs::directory_options::skip_permission_denied,ec),end;
    for(;it!=end;it.increment(ec)){
        if(ec)break;
        std::error_code le;
        if(!it->is_symlink(le)&&it->is_regular_file(le)&&!le&&audioFile(it->path())){''',
        '''    const auto folderStamp=fs::last_write_time(root,ec);
    if(ec){result.warnings.push_back("Pasta indisponivel; cadastro preservado.");return result;}
    fs::directory_iterator it(root,fs::directory_options::none,ec),end;
    for(;it!=end;it.increment(ec)){
        if(ec)break;
        std::error_code le;
        const auto state=it->symlink_status(le);
        if(le){result.warnings.push_back("Leitura incompleta; cadastro preservado.");return result;}
        if(fs::is_regular_file(state)&&audioFile(it->path())){''')
    rep('''            if(!onlyStableNew && (existing.filename!=name || !signatureMatches(existing))){
                result.warnings.push_back("Arquivo alterado no mesmo caminho, revise manualmente: "+name);
            }
            ++result.unchanged;continue;''',
        '''            if(!onlyStableNew && (existing.filename!=name || !signatureMatches(existing))){
                const auto signature=fileSignature(p);
                if(signature.empty()){
                    result.warnings.push_back("Audio alterado ainda indisponivel: "+name);
                    ++result.uncatalogued;continue;
                }
                // Same physical pathname: preserve ID, manual code and period.
                existing.filename=name;existing.path=key;existing.signature=signature;
                ++result.updatedRecords;continue;
            }
            ++result.unchanged;continue;''')
    rep('''            } else {
                result.warnings.push_back("COMERCIAL SEM C000-C999 NO INICIO DO NOME: "+name);
                ++result.uncatalogued;continue;
            }''','''            }
            // No legacy prefix: allocate an ordinary individual folder code. ''')
    rep('''        if(r.folderId==folder.id&&!visited.count(r.id)&&!available(r))absent[{r.filename,r.signature}].push_back(i);''',
        '''        if(r.folderId==folder.id&&!visited.count(r.id)&&!available(r))
            absent[{(!onlyStableNew&&!transferExisting)?std::string{}:r.filename,r.signature}].push_back(i);''')
    rep('    for(const auto& n:incoming)++incomingCount[{n.name,n.signature}];',
        '    for(const auto& n:incoming)++incomingCount[{(!onlyStableNew&&!transferExisting)?std::string{}:n.name,n.signature}];')
    rep('        const auto key=std::make_pair(n.name,n.signature);',
        '        const auto key=std::make_pair((!onlyStableNew&&!transferExisting)?std::string{}:n.name,n.signature);')
    rep('            r.path=n.path;visited.insert(r.id);++result.movedFiles;continue;',
        '            r.path=n.path;r.filename=n.name;visited.insert(r.id);++result.movedFiles;continue;')
    rep('        r.code=folder.category=="COMERCIAL"?n.code:nextCode();',
        '        r.code=n.code.empty()?nextCode():n.code;')
    rep('''    records_=std::move(staged.records_);
    return result;
}

ScanResult Catalog::scan(''',
        '''    // Destructive reconciliation is explicit only. Automatic incremental
    // indexing and recovery retain their original conservative policy.
    // A failed enumeration or changed folder must not be treated as deletion.
    if(!onlyStableNew&&!transferExisting && result.warnings.empty()){
        std::error_code verify;
        const auto afterStamp=fs::last_write_time(root,verify);
        if(!verify && folderStamp==afterStamp && fs::is_directory(root,verify)&&!verify){
            std::set<fs::path::string_type> present;
            for(const auto& file:files)present.insert(pathKey(file));
            result.removedRecords=static_cast<int>(std::erase_if(staged.records_,[&](const Record& r){
                if(r.folderId!=folder.id)return false;
                const auto path=pathOf(r.path);
                // Old paths after a folder relocation are retained for explicit recovery.
                if(pathKey(path.parent_path())!=pathKey(root)||present.count(pathKey(path)))return false;
                std::error_code missing;
                const auto state=fs::symlink_status(path,missing);
                return state.type()==fs::file_type::not_found &&
                    (!missing||missing==std::errc::no_such_file_or_directory);
            }));
        }else result.warnings.push_back("Pasta mudou durante a leitura; limpeza adiada.");
    }
    records_=std::move(staged.records_);
    return result;
}

ScanResult Catalog::scan(''')
    # Existing C088-A alias remains a fallback, never overrides an exact code.
    rep('''        if(block.source=="MAPA" && code.size()==6 && code[0]=='C' && code.ends_with("-A") &&
           std::all_of(code.begin()+1,code.begin()+4,[](char c){return c>='0'&&c<='9';}))
            code.resize(4);''',
        '''        const auto hasCommercial=[&](const std::string& value){
            const auto matches=catalog.byCode(value);
            return std::any_of(matches.begin(),matches.end(),[](const Record* r){
                return r->category=="COMERCIAL" && (!r->folderId.empty()||r->manualCode);
            });
        };
        if(block.source=="MAPA" && code.size()==6 && code[0]=='C' && code.ends_with("-A") &&
           std::all_of(code.begin()+1,code.begin()+4,[](char c){return c>='0'&&c<='9';}) &&
           !hasCommercial(code))
            code.resize(4);
        const bool commercialCode=block.source=="MAPA"&&hasCommercial(code);''')
    rep('        const auto* configured=registry?registry->byCode(code):nullptr;',
        '        const auto* configured=(block.source=="MAPA"&&commercialCode)?nullptr:(registry?registry->byCode(code):nullptr);')
    rep('''        } else if(code.size()==4 && code[0]=='C' &&
                  std::all_of(code.begin()+1,code.end(),[](char c){return c>='0'&&c<='9';})) {''',
        '''        } else if((code.size()==4 && code[0]=='C' &&
                  std::all_of(code.begin()+1,code.end(),[](char c){return c>='0'&&c<='9';})) ||
                  (block.source=="MAPA" && commercialCode)) {''')
    rep('tr.details="Comercial Cnnn permitido somente no MAPA.";','tr.details="Comercial permitido somente no MAPA.";')
    rep('tr.details="A pasta comercial nao e um sorteio; use C000-C999 no MAPA.";','tr.details="Use o codigo individual cadastrado do comercial no MAPA.";')
    # Same free code can exist in both categories; GRADE must not pick a commercial.
    rep('''for(const auto* record:matches)if(eligible(*record) &&''',
        '''for(const auto* record:matches)if(eligible(*record) &&
                (block.source!="GRADE"||record->category!="COMERCIAL") &&''')
edit("src/core/audio_catalog.cpp",core)

def ui(rep):
    rep('auto* refreshLibrary=new QPushButton("ATUALIZAR LISTA",actionFrame);',
        'auto* refreshLibrary=new QPushButton("ATUALIZAR TODAS",actionFrame);')
    rep('''        if((result.newRecords||result.movedFiles||result.transferred) && !prepared->catalog.save(path,error)){''',
        '''        if((result.newRecords||result.movedFiles||result.transferred||result.removedRecords||result.updatedRecords) && !prepared->catalog.save(path,error)){''')
    # Queue is also used when first adding a folder; explicit all uses the same
    # staged scans, one folder at a time. No new UI control.
    rep('return catarina::catalog::prepareFolderScan(c,f,id,false,true);',
        'return catarina::catalog::prepareFolderScan(c,f,id,false);')
    rep('if(!(r.newRecords||r.movedFiles||r.transferred) || prepared->catalog.save(path,error)){',
        'if(!(r.newRecords||r.movedFiles||r.transferred||r.removedRecords||r.updatedRecords) || prepared->catalog.save(path,error)){')
    rep('''status->setText(QString("ACERVO: %1 arquivos conferidos, %2 novos. %3 pastas na fila.")
                        .arg(r.foundFiles).arg(r.newRecords).arg(static_cast<qulonglong>(queued.size())));''',
        '''status->setText(QString("ACERVO: %1 arquivos, +%2 novos, -%3 removidos, %4 atualizados. %5 pastas na fila.")
                        .arg(r.foundFiles).arg(r.newRecords).arg(r.removedRecords).arg(r.updatedRecords)
                        .arg(static_cast<qulonglong>(queued.size())));
                    if(!r.warnings.empty())status->setText(catarinaText(r.warnings.front()));''')
    rep('''status->setText(QString("Pasta %1: %2 arquivos; %3 novos; %4 realocados; %5 já cadastrados; %6 pendentes; %7 vínculos recuperados.")
            .arg(catarinaText(code)).arg(result.foundFiles).arg(result.newRecords)
            .arg(result.movedFiles).arg(result.unchanged).arg(result.uncatalogued).arg(result.transferred));''',
        '''status->setText(QString("Pasta %1: %2 arquivos; +%3 novos; -%4 removidos; %5 atualizados; %6 realocados; %7 pendentes; %8 vínculos recuperados.")
            .arg(catarinaText(code)).arg(result.foundFiles).arg(result.newRecords)
            .arg(result.removedRecords).arg(result.updatedRecords).arg(result.movedFiles).arg(result.uncatalogued).arg(result.transferred));''')
    rep('''        refreshFolders();status->setText("Lista de pastas e áudios atualizada.");''',
        '''        for(const auto& folder:registry.folders()){
            if(folder.id!=activeScan && std::find(queued.begin(),queued.end(),folder.id)==queued.end())
                queued.push_back(folder.id);
        }
        status->setText("ACERVO: sincronizando pastas cadastradas em segundo plano.");
        startQueued();''')
    rep('C000–C999: rodízio comercial','Códigos livres: rodízio comercial')
    rep('A pasta comercial é especial: C000–C999 são os códigos dos arquivos.',
        'A pasta COMERCIAIS tem código reservado. Edite o código de cada áudio na tabela.')
edit("src/ui/acervodialog.cpp",ui)

# Update only assertions whose old contract was intentionally changed.
def rotation(rep):
    rep('scan.newRecords==6&&scan.uncatalogued==1,"seis audios, 1 fora do padrao"',
        'scan.newRecords==7&&scan.uncatalogued==0,"sete audios, inclusive sem prefixo"')
edit("tests/commercial_rotation_v091_tests.cpp",rotation)
def folders(rep):
    rep('catalog.records().size()==9,"9 audios cadastrados; subpasta e comercial sem codigo ignorados"',
        'catalog.records().size()==10,"10 audios cadastrados; subpasta ignorada"')
    rep('!Catalog::validCode("9DAD","COMERCIAL")&&Catalog::validCode("C001","COMERCIAL"),"formato comercial preservado"',
        'Catalog::validCode("9DAD","COMERCIAL")&&Catalog::validCode("C001","COMERCIAL"),"codigo livre e formato legado"')
edit("tests/registered_folders_v08_tests.cpp",folders)
def legacy(rep):
    rep('check(!c.changeCode(commercialId,"M001",err),"rejeita codigo nao comercial na categoria comercial");',
        'check(c.changeCode(commercialId,"M001",err),"codigo comercial livre");\n        check(c.changeCode(commercialId,"C001",err),"restaura codigo anterior para testes legados");')
edit("tests/acervo_v06_tests.cpp",legacy)

(root/"tests/acervo_110_tests.cpp").write_text(r'''#include "audio_catalog.hpp"
#include "registered_folders.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <chrono>
#include <set>
using namespace catarina::catalog;
namespace fs=std::filesystem;
static void ck(bool b,const char* message){if(!b)throw std::runtime_error(message);}
static void write(const fs::path& p,const char* bytes){std::ofstream f(p,std::ios::binary|std::ios::trunc);f<<bytes;ck(bool(f),"write");}
int main(){
 const auto root=fs::temp_directory_path()/("catarina110_"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
 try{
  const auto folder=root/"com";fs::create_directories(folder);
  write(folder/"C001 - A.mp3","AAAA");write(folder/"Livre.mp3","BBBB");write(folder/"Apagar.mp3","CCCC");
  FolderRegistry reg;Catalog cat;std::string err;
  ck(reg.add("COMERCIAIS","COMERCIAL",folder,err),"register");
  const auto f=*reg.byCode("COMERCIAIS");
  ck(cat.scanRegistered(f,&reg).newRecords==3,"scan prefix and free");
  ck(cat.byCode("C001").size()==1,"legacy");
  std::string a=cat.byCode("C001").front()->id,b,c;
  for(const auto& rec:cat.records()){if(rec.filename=="Livre.mp3")b=rec.id;if(rec.filename=="Apagar.mp3")c=rec.id;}
  ck(!b.empty()&&!c.empty(),"find records");
  ck(cat.changeCode(a,"CEPRAG",err)&&cat.changeCode(b,"CEPRAG",err),"manual code shared");
  ck(cat.setValidity(a,"2026-01-01","2099-12-31",err),"validity");
  ck(cat.save(root/"catalog.txt",err)&&cat.saveValidity(root/"catalog.txt",err),"save");
  Catalog loaded;ck(loaded.load(root/"catalog.txt",err),"reload");
  ck(loaded.byCode("CEPRAG").size()==2,"persist free code");
  catarina::txt::PlannedBlock block;block.source="MAPA";block.date="2099-01-01";block.codes="CEPRAG";block.id="MAPA-A";block.minuteOfDay=480;
  SelectionJournal journal;auto one=resolve(block,loaded,journal,nullptr,&reg);
  block.id="MAPA-B";auto two=resolve(block,loaded,journal,nullptr,&reg);
  ck(one.pending==0&&two.pending==0&&one.tokens[0].recordId!=two.tokens[0].recordId,"free code rotation");
  fs::remove(folder/"Apagar.mp3");
  fs::rename(folder/"Livre.mp3",folder/"Renomeado.mp3");
  write(folder/"C001 - A.mp3","AAAA nova versao");write(folder/"Novo.mp3","DDDD");
  const auto sync=loaded.scanRegistered(f,&reg);
  ck(sync.removedRecords==1&&sync.movedFiles==1&&sync.updatedRecords==1&&sync.newRecords==1,"sync diff");
  ck(!loaded.byId(c)&&loaded.byId(b)&&loaded.byId(b)->filename=="Renomeado.mp3","rename identity and removal");
  ck(loaded.byId(a)&&loaded.byId(a)->code=="CEPRAG"&&loaded.byId(a)->validFrom=="2026-01-01","settings survive replace");
  ck(loaded.byCode("CEPRAG").size()==2,"manual code not overwritten");
  ck(loaded.save(root/"catalog.txt",err),"save sync");
  Catalog again;ck(again.load(root/"catalog.txt",err)&&again.records().size()==3,"reload sync and existing validity");
  ck(again.scanRegistered(f,&reg).newRecords==0,"idempotent");
  fs::rename(folder,root/"offline");
  const auto offline=again.scanRegistered(f,&reg);
  ck(offline.removedRecords==0&&again.records().size()==3&&!offline.warnings.empty(),"offline protection");
  fs::remove_all(root);std::cout<<"ACERVO_110_OK\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';fs::remove_all(root);return 1;}
}
''',encoding="utf-8")
with (root/"CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(catarina_acervo_110_tests tests/acervo_110_tests.cpp)\ntarget_link_libraries(catarina_acervo_110_tests PRIVATE catarina_core)\nadd_test(NAME Acervo110 COMMAND catarina_acervo_110_tests)\n")
for rel in ("CMakeLists.txt","src/ui/main.cpp","src/ui/mainwindow.cpp","src/ui/performance_monitor_dialog.hpp","src/ui/txtpreviewdialog.cpp","src/ui/acervodialog.cpp"):
    p=root/rel
    if p.is_file():p.write_text(p.read_text(encoding="utf-8").replace("1.0.9","1.0.10"),encoding="utf-8")
print("Patch 1.0.10 aplicado.")
