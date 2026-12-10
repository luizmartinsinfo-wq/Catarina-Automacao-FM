#include "../src/ui/backupmanager.hpp"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QTemporaryDir>
#include <QDebug>
#include "../src/ui/daily_manifest_refs.hpp"
#include <cstdlib>
static void require(bool ok,const char* reason){if(!ok)qFatal("R21Z18: %s",reason);}
static void write(const QString& file,const QByteArray& bytes){
 require(QDir().mkpath(QFileInfo(file).absolutePath()),"mkpath");
 QFile out(file);require(out.open(QIODevice::WriteOnly),"open");
 require(out.write(bytes)==bytes.size(),"write");
}
int main(int argc,char** argv){
 QCoreApplication app(argc,argv);
 QCoreApplication::setOrganizationName("Catarina Backup TESTES R21Z18");
 QCoreApplication::setApplicationName("Catarina Backup TESTE INDEPENDENTE");
 QTemporaryDir temp;
 require(temp.isValid(),"tmp");
 const QString base=temp.path();
 QString op=base+"/appData",cat=base+"/localData",grade=base+"/grade",mapa=base+"/mapa",rds=base+"/rds";
 const QByteArray validDay="{\"dia\":\"teste\"}";
 const QString generation="123e4567-e89b-12d3-a456-426614174000";
 write(op+"/programacao_diaria/geracoes/"+generation+"/2026-11-22.json",validDay);
 const auto hash=QString::fromLatin1(QCryptographicHash::hash(validDay,QCryptographicHash::Sha256).toHex());
 const QString another="abcdefab-1234-1234-1234-123456789abc";
 write(op+"/programacao_diaria/geracoes/"+another+"/2026-11-23.json",validDay);
 QJsonObject mf{{"schema",5},{"generation",generation},{"dates",QJsonArray{"2026-11-22","2026-11-23"}},
     {"sha256",QJsonObject{{"2026-11-22",hash},{"2026-11-23",hash}}},
     {"dayGenerations",QJsonObject{{"2026-11-22",generation},{"2026-11-23",another}}},
     {"syncManaged",false},{"sourceFingerprint",""}};
 mf["stateHash"]=CatarinaDailyRefs::stateHash(mf);
 const QByteArray manifest=QJsonDocument(mf).toJson(QJsonDocument::Compact);
 write(op+"/programacao_diaria/manifest.json",manifest);
 const QString staleGeneration="00000000-0000-0000-0000-000000000000";
 write(op+"/programacao_diaria/geracoes/"+staleGeneration+"/2026-11-21.json","ANTIGO");
 write(cat+"/marcadores_acervo_v1.json","{\"faixa\":\"teste.mp3\"}");
 write(grade+"/22-11-2026.txt","15:00 LOCUCAO A");
 write(mapa+"/22-11-2026.txt","15:00 COMERCIAL");
 write(rds+"/rds.txt","Catarina FM");
 write(grade+"/musica.mp3","FAKE MP3 NAO PODE BACKUP");
 write(cat+"/locucao.wav","FAKE WAV NAO PODE BACKUP");
 QSettings().setValue("testes_r21z18/valor","ok");
 const auto saved=CatarinaBackup::create(base+"/externo",op,cat,grade,mapa,rds);
 if(!saved.ok)qFatal("R21Z18: create falhou: %s",qPrintable(saved.error));
 const auto chk=CatarinaBackup::verify(saved.directory);
 if(!chk.ok)qFatal("R21Z18: verify falhou: %s",qPrintable(chk.error));
 require(chk.files==saved.copied+1,"verify quantidade");
 require(!QFileInfo::exists(saved.directory+"/GRADE/musica.mp3"),"MP3 nao copiado");
 require(!QFileInfo::exists(saved.directory+"/ACERVO/locucao.wav"),"WAV nao copiado");
 require(!QFileInfo::exists(saved.directory+"/OPERACIONAL/programacao_diaria/geracoes/"+
    staleGeneration+"/2026-11-21.json"),"geracao obsoleta nao copiada");
 const CatarinaBackup::RestoreTargets targets{base+"/newOp",base+"/newCat",
                  base+"/newGrade",base+"/newMapa",base+"/newRds"};
 const auto restored=CatarinaBackup::restore(saved.directory,targets);
 if(!restored.ok)qFatal("R21Z18: restore falhou: %s",qPrintable(restored.error));
 require(QFileInfo::exists(targets.operational+"/programacao_diaria/manifest.json"),"operacional");
 require(QFileInfo::exists(targets.operational+"/programacao_diaria/geracoes/"+another+"/2026-11-23.json"),"dia reutilizado restaurado");
 require(QFileInfo::exists(targets.catalog+"/marcadores_acervo_v1.json"),"marcadores");
 require(QFileInfo::exists(targets.grade+"/22-11-2026.txt"),"grade");
 require(QSettings().value("txt/gradeFolder").toString()==targets.grade,"relocalizacao");
 const QString damaged=saved.directory+"/GRADE/22-11-2026.txt";
 write(damaged,"ALTERADO, HASH ERRADO");
 require(!CatarinaBackup::verify(saved.directory).ok,"tampering rejected");
 require(!CatarinaBackup::restore(saved.directory,targets).ok,"restore rejects tampering");
 qInfo()<<"R21Z18: backup e restore com hash, exclusao MP3/WAV, realocacao, corrupcao OK";
 return 0;
}
