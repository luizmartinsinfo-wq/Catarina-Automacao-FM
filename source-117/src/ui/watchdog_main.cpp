#include "../core/recovery_policy.hpp"
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSaveFile>
#include <QThread>
#include <QStringList>
#ifdef Q_OS_WIN
#ifndef NOMINMAX
# define NOMINMAX
#endif
# include <windows.h>
#endif

namespace {
QJsonObject readJson(const QString& name){
 QFile file(name);if(!file.open(QIODevice::ReadOnly))return {};
 const auto doc=QJsonDocument::fromJson(file.readAll());
 return doc.isObject()?doc.object():QJsonObject{};
}
bool writeJson(const QString& name,const QJsonObject& obj){
 QSaveFile file(name);if(!file.open(QIODevice::WriteOnly))return false;
 const auto bytes=QJsonDocument(obj).toJson(QJsonDocument::Compact);
 return file.write(bytes)==bytes.size()&&file.commit();
}
}
int main(int argc,char** argv){
 QCoreApplication app(argc,argv);
 // O monitor nao tem som nem interfaces. Inicia apenas UMA substituicao
 // quando o processo original tiver efetivamente terminado.
 const auto args=app.arguments();
 if((args.size()!=5&&args.size()!=6)||args[1]!="--watch"||
    (args.size()==6&&args[5]!="--motor-ar"&&args[5]!="--motor-local"))return 2;
 const QString motorMode=args.size()==6?args[5]:QStringLiteral("--motor-local");
 bool valid=false;
 const qint64 pid=args[2].toLongLong(&valid);
 const QString session=args[3];
 const QString exe=args[4];
 if(!valid || pid<=0 || !QFileInfo(exe).isFile() || !QFileInfo(session).isFile())return 2;
#ifdef Q_OS_WIN
 HANDLE proc=OpenProcess(SYNCHRONIZE|PROCESS_TERMINATE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,static_cast<DWORD>(pid));
 if(!proc)return 3; // nunca iniciar outro AR quando nao podemos observar o atual
 bool crashed=false;
 QString reason;
 DWORD exitCode=0;
 for(;;){
   const DWORD signal=WaitForSingleObject(proc,2000);
   const auto heartbeat=readJson(session);
   if(heartbeat.value("fase").toString()=="encerrado")break;
   if(signal==WAIT_OBJECT_0){
     GetExitCodeProcess(proc,&exitCode);
     crashed=true;reason="encerramento inesperado";break;
   }
   if(signal!=WAIT_TIMEOUT)break;
   const qint64 epoch=static_cast<qint64>(heartbeat.value("unix_ms").toDouble(0));
   const qint64 lag=QDateTime::currentMSecsSinceEpoch()-epoch;
   if(epoch>0 && lag>45000){
     // Primeiro matar, depois ESPERAR: nunca teremos dois players em paralelo.
     if(!TerminateProcess(proc,72))break;
     if(WaitForSingleObject(proc,10000)!=WAIT_OBJECT_0)break;
     GetExitCodeProcess(proc,&exitCode);
     crashed=true;reason="interface sem resposta por mais de 45 segundos";break;
   }
 }
 CloseHandle(proc);
 if(!crashed)return 0;
#else
 Q_UNUSED(pid)
 Q_UNUSED(session)
 Q_UNUSED(exe)
 return 0;
#endif
 const QString stateDir=QFileInfo(session).absolutePath();
 const QString history=QDir(stateDir).filePath("supervisor_tentativas.json");
 auto old=readJson(history).value("tentativas").toArray();
 QJsonArray attempts;
 const qint64 now=QDateTime::currentMSecsSinceEpoch();
 std::vector<std::int64_t> past;
 for(const auto& val:old)past.push_back(static_cast<std::int64_t>(val.toDouble(0)));
 const bool allowed=catarina::recovery::mayRestart(past,now,2);
 for(const auto t:catarina::recovery::recentRestarts(past,now))attempts.append(static_cast<double>(t));
 attempts.append(static_cast<double>(now));
 if(!writeJson(history,{{"tentativas",attempts}}))return 5;
 const auto checkpoint=readJson(session);
 const QString failure=QDir(stateDir).filePath("RECUPERACAO_ULTIMA_FALHA.json");
 const QJsonObject report{{"quando",QDateTime::currentDateTime().toString(Qt::ISODate)},
    {"motivo",reason},{"checkpoint",checkpoint},
    {"codigo_saida",QString("0x%1").arg(static_cast<qulonglong>(exitCode),8,16,QLatin1Char('0'))},
    {"reinicio_automatico",allowed}};
 writeJson(failure,report);
 writeJson(QDir(stateDir).filePath("FALHA_"+QString::number(now)+".json"),report);
 // The startup notice may be consumed; retain dated evidence for diagnosis.

 if(!allowed)return 6; // ciclo de falhas: exige operador
 qint64 newPid=0;
 QStringList restartArgs{"--apos-falha-supervisionada"};
 restartArgs<<motorMode;
 if(!QProcess::startDetached(exe,restartArgs,QFileInfo(exe).absolutePath(),&newPid))return 7;
 return 0;
}
