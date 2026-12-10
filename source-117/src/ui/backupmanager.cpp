#include "backupmanager.hpp"
#include "daily_manifest_refs.hpp"
#include <QCryptographicHash>
#include <QDateTime>
#include <QDate>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QSaveFile>
#include <QSettings>
#include <QUuid>
#include <QSet>
#include <algorithm>

namespace CatarinaBackup {
namespace {
constexpr qint64 maxFile=64LL*1024*1024;
constexpr qint64 maxAll=512LL*1024*1024;
const QStringList aliases={"OPERACIONAL","ACERVO","GRADE","MAPA","RDS"};
QString digest(const QByteArray& bytes){return QString::fromLatin1(QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex());}
bool isDataFile(const QString& name){
 const QString suffix=QFileInfo(name).suffix().toLower();
 return suffix=="json"||suffix=="txt"||suffix=="ini";
}
bool safeRelative(const QString& relative){
 if(relative.isEmpty() || relative.contains('\\') || relative.startsWith('/') ||
    QDir::isAbsolutePath(relative))return false;
 const auto parts=relative.split('/');
 for(const auto& p:parts)if(p.isEmpty() || p=="." || p=="..")return false;
 if(!isDataFile(relative) && relative!="AJUSTES_DO_CATARINA.ini")return false;
 return true;
}
bool safeRoot(const QString& root){
 if(root.trimmed().isEmpty())return false;
 QFileInfo info(root);
 return !info.isSymLink() && (!info.exists() || info.isDir());
}
bool safeSubpath(const QString& root,const QString& relative){
 QString dir=root;
 for(const auto& p:relative.split('/').mid(0,relative.split('/').size()-1)){
   dir=QDir(dir).filePath(p);
   if(QFileInfo(dir).isSymLink())return false;
 }
 return !QFileInfo(QDir(root).filePath(relative)).isSymLink();
}
bool writeBytes(const QString& to,const QByteArray& bytes){
 if(!QDir().mkpath(QFileInfo(to).absolutePath()))return false;
 QSaveFile output(to);
 return output.open(QIODevice::WriteOnly) && output.write(bytes)==bytes.size() && output.commit();
}
bool readManifest(const QString& base,QJsonObject& manifest,QString& error){
 QFile input(QDir(base).filePath("MANIFESTO_BACKUP.json"));
 if(!input.open(QIODevice::ReadOnly)){error="Manifesto nao encontrado.";return false;}
 QJsonParseError pe;
 const auto doc=QJsonDocument::fromJson(input.read(8*1024*1024+1),&pe);
 if(input.size()>8*1024*1024 || pe.error!=QJsonParseError::NoError || !doc.isObject()){
   error="Manifesto invalido.";return false;
 }
 manifest=doc.object();
 if(manifest.value("formato").toString()!="CatarinaBackupR21Z"){
   error="Formato de backup desconhecido.";return false;
 }
 return true;
}
// Verifica a geracao operacional como CONJUNTO, nao somente arquivo por
// arquivo. Nunca publicar um backup de manifesto novo com dias antigos.
bool dailySnapshotCoherent(const QString& root,QString& error){
 const QString home=QDir(root).filePath("OPERACIONAL/programacao_diaria");
 QFile file(QDir(home).filePath("manifest.json"));
 if(!file.exists())return true; // legado sem manifesto oficial
 if(!file.open(QIODevice::ReadOnly)){error="Falha ao ler manifesto da copia diaria.";return false;}
 const auto doc=QJsonDocument::fromJson(file.readAll());
 if(!doc.isObject()){error="Manifesto operacional invalido na copia.";return false;}
 const auto obj=doc.object();
 const auto dates=obj.value("dates").toArray();
 const auto hashes=obj.value("sha256").toObject();
 if(!CatarinaDailyRefs::valid(obj) || (obj.value("schema").toInt()==5 &&
    CatarinaDailyRefs::stateHash(obj)!=obj.value("stateHash").toString())){
    error="Manifesto operacional inconsistente.";return false;
 }
 for(const auto& dateValue:dates){
    const auto day=dateValue.toString();
    if(day.size()!=10 || day.contains('/') || day.contains('\\') ||
       day.contains("..") || !QDate::fromString(day,"yyyy-MM-dd").isValid()){
       error="Data invalida na geracao copiada.";return false;
    }
    QFile item(QDir(home).filePath("geracoes/"+CatarinaDailyRefs::forDay(obj,day)+"/"+day+".json"));
    if(!item.open(QIODevice::ReadOnly)||digest(item.readAll())!=hashes.value(day).toString()){
        error="Copia diaria incompleta: "+day+" (backup cancelado).";return false;
    }
 }
 return true;
}
struct Source{QString original;QString relative;};
}

Result create(const QString& destinationRoot,const QString& appData,
              const QString& localData,const QString& gradeFolder,
              const QString& mapaFolder,const QString& rdsFolder,bool automatic){
 Result result;
 if(!safeRoot(destinationRoot) || !QDir().mkpath(destinationRoot)){
    result.error="Destino nao acessivel ou um link simbolico.";return result;
 }
 const QString base=QDir(destinationRoot).absolutePath();
 const QString unique=QString(automatic?"Catarina_Backup_AUTO_":"Catarina_Backup_MANUAL_")+
    QDateTime::currentDateTime().toString("yyyyMMdd_HHmmsszzz")+"_"+
    QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
 const QString temp=QDir(base).filePath("."+unique+"_PARCIAL");
 const QString final=QDir(base).filePath(unique);
 if(!QDir().mkpath(temp)){result.error="Nao foi possivel criar backup.";return result;}
 auto fail=[&](const QString& why){result.error=why;QDir(temp).removeRecursively();return result;};
 QStringList roots={appData,localData,gradeFolder,mapaFolder,rdsFolder};
 // O diario conserva varias geracoes antigas. Apenas a geracao ATIVA e a
 // anterior (recuperacao) fazem parte do backup atual; as copias historicas
 // ja permanecem nos backups anteriores, evitando centenas de MB extras.
 QSet<QString> generations;
 for(const auto& filename:{QStringLiteral("manifest.json"),QStringLiteral("manifest.anterior.json"),QStringLiteral("manifest.pre_rev6143.json")}){
    QFile mf(QDir(appData).filePath("programacao_diaria/"+filename));
    if(!mf.open(QIODevice::ReadOnly))continue;
    const auto doc=QJsonDocument::fromJson(mf.read(1024*1024+1));
    const auto obj=doc.object();
    if(!CatarinaDailyRefs::valid(obj))continue;
    for(const auto& date:obj.value("dates").toArray())generations.insert(CatarinaDailyRefs::forDay(obj,date.toString()));
 }
 QList<Source> sources;
 for(int r=0;r<roots.size();++r){
    if(!safeRoot(roots[r]))continue;
    const QString root=QDir(roots[r]).absolutePath();
    if(!QFileInfo(root).isDir())continue;
    QDirIterator it(root,QDir::Files|QDir::NoSymLinks,QDirIterator::Subdirectories);
    while(it.hasNext()){
        const QString path=it.next();
        if(path.startsWith(base+"/",Qt::CaseInsensitive)||!isDataFile(path))continue;
        const auto file=QFileInfo(path);
        if(!file.isFile()||file.isSymLink())continue;
        if((r==2||r==3||r==4)&&file.suffix().compare("txt",Qt::CaseInsensitive)!=0)continue;
        const QString relative=QDir(root).relativeFilePath(path);
        if(r==0 && !generations.isEmpty() &&
           relative.startsWith("programacao_diaria/geracoes/")){
           const auto parts=relative.split('/');
           if(parts.size()<4 || !generations.contains(parts[2]))continue;
        }
        // Arquivos de sessao e tentativas de reinicio NAO sao dados a restaurar.
        if(relative.startsWith("Supervisao/",Qt::CaseInsensitive) ||
           relative.startsWith("RECUPERACAO_R21Z18_ANTES_",Qt::CaseInsensitive))continue;
        if(!safeRelative(relative))continue;
        sources.push_back({path,aliases[r]+"/"+relative});
        if(sources.size()>20000)return fail("Mais de 20 mil arquivos de dados. Backup cancelado.");
    }
 }
 if(sources.isEmpty())return fail("Nenhum arquivo de dados encontrado.");
 QJsonArray entries;
 qint64 copiedBytes=0;
 for(const auto& source:sources){
    const auto info=QFileInfo(source.original);
    if(info.size()>maxFile||info.size()<0||copiedBytes+info.size()>maxAll)
        return fail("Limite de seguranca de 512 MB atingido nos arquivos de dados.");
    QFile input(source.original);
    if(!input.open(QIODevice::ReadOnly))return fail("Falha ao ler "+source.original);
    const QByteArray bytes=input.readAll();
    if(input.error()!=QFile::NoError||bytes.size()!=info.size())
        return fail("Origem mudou durante o backup: "+source.original);
    const QString output=QDir(temp).filePath(source.relative);
    if(!writeBytes(output,bytes))return fail("Falha ao salvar "+source.relative);
    QFile verify(output);
    if(!verify.open(QIODevice::ReadOnly)||digest(verify.readAll())!=digest(bytes))
        return fail("Falha no SHA-256 de "+source.relative);
    entries.append(QJsonObject{{"origem",source.original},{"arquivo",source.relative},
       {"bytes",static_cast<double>(bytes.size())},{"sha256",digest(bytes)}});
    copiedBytes+=bytes.size();++result.copied;
 }
 QString dailyError;
 if(!dailySnapshotCoherent(temp,dailyError))return fail(dailyError);
 const QString settingsFile=QDir(temp).filePath("AJUSTES_DO_CATARINA.ini");
 {
   QSettings original;
   QSettings snapshot(settingsFile,QSettings::IniFormat);
   for(const auto& key:original.allKeys())snapshot.setValue(key,original.value(key));
   snapshot.sync();
   if(snapshot.status()!=QSettings::NoError)return fail("Falha ao exportar ajustes do Windows.");
 }
 // Windows nao permite renomear com seguranca a pasta de backup enquanto
 // um arquivo interno permanece aberto (CreateFile sem FILE_SHARE_DELETE).
 // Leia e FECHE o arquivo de ajustes antes de publicar a pasta definitiva.
 QByteArray cfg;
 {
   QFile exported(settingsFile);
   if(!exported.open(QIODevice::ReadOnly))return fail("Falha ao ler ajustes exportados.");
   cfg=exported.readAll();
   if(exported.error()!=QFile::NoError)return fail("Falha durante leitura dos ajustes exportados.");
 } // QFile fechado; nenhum handle desse arquivo atravessa QDir::rename.
 entries.append(QJsonObject{{"origem","QSettings do Windows"},{"arquivo","AJUSTES_DO_CATARINA.ini"},
    {"bytes",static_cast<double>(cfg.size())},{"sha256",digest(cfg)}});
 QJsonObject paths;
 for(int r=0;r<roots.size();++r)paths.insert(aliases[r],roots[r]);
 const QJsonObject manifest{{"formato","CatarinaBackupR21Z"},
   {"versao_protocolo",18},{"tipo",automatic?"automatico":"manual"},
   {"data",QDateTime::currentDateTime().toString(Qt::ISODate)},
   {"raizes",paths},{"arquivos",entries},
   {"observacao","Somente configuracoes e TXT/JSON/INI. Nunca contem audio."}};
 const auto bytes=QJsonDocument(manifest).toJson(QJsonDocument::Indented);
 if(!writeBytes(QDir(temp).filePath("MANIFESTO_BACKUP.json"),bytes))
    return fail("Falha ao publicar manifesto.");
 if(!QDir(base).rename(QFileInfo(temp).fileName(),QFileInfo(final).fileName()))
    return fail("Falha ao publicar backup completo.");
 result.ok=true;result.directory=final;
 return result;
}

Check verify(const QString& backupDirectory){
 Check check;
 QJsonObject manifest;
 if(!readManifest(backupDirectory,manifest,check.error))return check;
 const auto entries=manifest.value("arquivos").toArray();
 if(entries.isEmpty()||entries.size()>20001){check.error="Quantidade invalida de arquivos.";return check;}
 const QString base=QDir(backupDirectory).absolutePath();
 if(!safeRoot(base)){check.error="Backup em diretorio simbolico.";return check;}
 QSet<QString> used;
 bool config=false;
 qint64 total=0;
 for(const auto& val:entries){
   if(!val.isObject()){check.error="Entrada invalida.";return check;}
   const auto item=val.toObject();
   const QString relative=item.value("arquivo").toString();
   const QString digestExpected=item.value("sha256").toString();
   const qint64 bytesExpected=static_cast<qint64>(item.value("bytes").toDouble(-1));
   const bool settings=relative=="AJUSTES_DO_CATARINA.ini";
   const auto parts=relative.split('/');
   if(!safeRelative(relative)||used.contains(relative)||(!settings &&
       (parts.size()<2||!aliases.contains(parts.first()))) ||
       digestExpected.size()!=64||bytesExpected<0||bytesExpected>maxFile){
       check.error="Entrada suspeita: "+relative;return check;
   }
   used.insert(relative);
   if(settings)config=true;
   total+=bytesExpected;
   if(total>maxAll){check.error="Backup excede limite verificado.";return check;}
   const QString full=QDir(base).filePath(relative);
   if(!safeSubpath(base,relative)||!QFileInfo(full).isFile()||QFileInfo(full).size()!=bytesExpected){
       check.error="Arquivo ausente, simbolico ou tamanho incorreto: "+relative;return check;
   }
   QFile input(full);
   if(!input.open(QIODevice::ReadOnly)||digest(input.readAll())!=digestExpected){
       check.error="SHA-256 diferente em: "+relative;return check;
   }
   ++check.files;
 }
 if(!config){check.error="Backup nao contem ajustes do Catarina.";return check;}
 if(!dailySnapshotCoherent(base,check.error))return check;
 const auto roots=manifest.value("raizes").toObject();
 for(const auto& alias:aliases)check.originalRoots<<roots.value(alias).toString();
 check.ok=true;
 return check;
}

Result restore(const QString& backupDirectory,const RestoreTargets& targets){
 Result result;
 const Check checked=verify(backupDirectory);
 if(!checked.ok){result.error=checked.error;return result;}
 const QStringList roots={targets.operational,targets.catalog,targets.grade,targets.mapa,targets.rds};
 QJsonObject manifest;QString error;
 if(!readManifest(backupDirectory,manifest,error)){result.error=error;return result;}
 struct FileEntry{QString source,dest,relative;};
 QList<FileEntry> entries;
 QSet<QString> used;
 const QString base=QDir(backupDirectory).absolutePath();
 for(const auto& root:roots){
    // Nao sobrescrever o arquivo de origem nem um parent do backup.
    if(!root.isEmpty() && (base==QDir(root).absolutePath() ||
        base.startsWith(QDir(root).absolutePath()+"/",Qt::CaseInsensitive))){
        result.error="Destino de restauracao envolve a propria pasta de backup.";
        return result;
    }
 }
 for(const auto& value:manifest.value("arquivos").toArray()){
   const QString relative=value.toObject().value("arquivo").toString();
   if(relative=="AJUSTES_DO_CATARINA.ini")continue;
   const auto parts=relative.split('/');
   const int idx=aliases.indexOf(parts.first());
   if(idx<0||roots[idx].trimmed().isEmpty()){
     result.error="Falta configurar destino para "+parts.first();return result;
   }
   const QString suffix=relative.mid(parts.first().size()+1);
   if(!safeRelative(suffix)||!safeRoot(roots[idx])||!safeSubpath(roots[idx],suffix)){
     result.error="Destino inseguro: "+relative;return result;
   }
   const QString dest=QDir(roots[idx]).filePath(suffix);
   if(used.contains(dest)){result.error="Dois arquivos para o mesmo destino: "+dest;return result;}
   used.insert(dest);
   entries.append({QDir(base).filePath(relative),dest,relative});
 }
 // A restauracao somente pode ocorrer com o APP fechado. Um conjunto de
 // originais e salvo antes de qualquer substituicao, para permitir rollback.
 const QString rollback=QDir(targets.operational).filePath("RECUPERACAO_R21Z18_ANTES_"+
      QDateTime::currentDateTime().toString("yyyyMMdd_HHmmsszzz"));
 if(!QDir().mkpath(rollback)){result.error="Falha ao criar pasta de reversao.";return result;}
 struct Old{QString dest,saved;bool existed;};
 QList<Old> old;
 for(int i=0;i<entries.size();++i){
   const auto& e=entries[i];
   const bool existed=QFileInfo::exists(e.dest);
   const QString saved=QDir(rollback).filePath(QString::number(i)+".bak");
   if(existed && (!QFileInfo(e.dest).isFile()||!QFile::copy(e.dest,saved))){
     result.error="Nao foi possivel proteger arquivo existente: "+e.dest;return result;
   }
   old.append({e.dest,saved,existed});
 }
 int written=0;
 for(const auto& e:entries){
   QFile input(e.source);
   if(!input.open(QIODevice::ReadOnly)||!writeBytes(e.dest,input.readAll())){
     bool rolled=true;
     for(int i=written-1;i>=0;--i){
       if(old[i].existed){
         QFile prev(old[i].saved);
         if(!prev.open(QIODevice::ReadOnly)||!writeBytes(old[i].dest,prev.readAll()))rolled=false;
       }else if(QFileInfo::exists(old[i].dest) && !QFile::remove(old[i].dest))rolled=false;
     }
     result.error="Falha restaurando "+e.relative+
       (rolled?". Arquivos anteriores restaurados.":". REVERSAO INCOMPLETA: confira "+rollback);
     return result;
   }
   ++written;
 }
 // Ajustes so sao aplicados DEPOIS do sucesso de todos os arquivos.
 QSettings snapshot(QDir(base).filePath("AJUSTES_DO_CATARINA.ini"),QSettings::IniFormat);
 if(snapshot.status()!=QSettings::NoError){result.error="Ajustes exportados invalidos.";return result;}
 QSettings live;
 const QStringList settingsKeys=live.allKeys();
 QMap<QString,QVariant> originalSettings;
 for(const auto& key:settingsKeys)originalSettings.insert(key,live.value(key));
 for(const auto& key:snapshot.allKeys())live.setValue(key,snapshot.value(key));
 // Corrige caminho externo apos formatacao / alteracao de letra da unidade.
 if(!targets.grade.isEmpty())live.setValue("txt/gradeFolder",targets.grade);
 if(!targets.mapa.isEmpty())live.setValue("txt/mapaFolder",targets.mapa);
 live.sync();
 if(live.status()!=QSettings::NoError){
     // Evita estado misto: reverte dados e ajustes quando falha ultima etapa.
     for(const auto& key:live.allKeys())if(!originalSettings.contains(key))live.remove(key);
     for(auto it=originalSettings.begin();it!=originalSettings.end();++it)
         live.setValue(it.key(),it.value());
     live.sync();
     bool rolled=true;
     for(int i=written-1;i>=0;--i){
         if(old[i].existed){
             QFile prev(old[i].saved);
             if(!prev.open(QIODevice::ReadOnly)||!writeBytes(old[i].dest,prev.readAll()))rolled=false;
         }else if(QFileInfo::exists(old[i].dest) && !QFile::remove(old[i].dest))rolled=false;
     }
     result.error="Falhou a gravacao dos ajustes do Windows. "+
        QString(rolled?"Dados anteriores restaurados. ":"Reversao de arquivos incompleta! ")+
        "Confira "+rollback;
     return result;
 }
 result.ok=true;result.copied=written+1;result.directory=rollback;
 return result;
}

int pruneVerified(const QString& destinationRoot,int keep){
 if(keep<2||keep>100||!safeRoot(destinationRoot))return 0;
 QDir root(destinationRoot);
 const auto dirs=root.entryInfoList({"Catarina_Backup_AUTO_*"},QDir::Dirs|QDir::NoDotAndDotDot|QDir::NoSymLinks,QDir::Name|QDir::Reversed);
 int kept=0,removed=0;
 for(const auto& d:dirs){
   if(!d.fileName().startsWith("Catarina_Backup_AUTO_"))continue;
   QJsonObject mf;QString error;
   if(!readManifest(d.absoluteFilePath(),mf,error) ||
      mf.value("tipo").toString()!="automatico" ||
      !verify(d.absoluteFilePath()).ok)continue;
   if(++kept<=keep)continue;
   if(QDir(d.absoluteFilePath()).removeRecursively())++removed;
 }
 return removed;
}
}
