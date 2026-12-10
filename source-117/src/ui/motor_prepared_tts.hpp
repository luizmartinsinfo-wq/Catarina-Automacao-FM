#pragma once
// Immutable, pre-generated TTS only. This never authorizes dynamic clock
// commands or generation; normal GRADE validation remains unchanged.
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QCryptographicHash>
namespace catarina::motor_tts {
// Installed 1.0.17 and local build are intentionally named differently.
// Never pick an older version or an arbitrary executable on PATH.
inline QString generatorExecutable(const QString& folder){
    const QDir dir(folder);
    for(const auto* name:{"CatarinaFM_1_0_17.exe","CatarinaAutomacaoFM.exe"}){
        const QFileInfo file(dir.filePath(QLatin1String(name)));
        if(file.isFile()&&!file.isSymLink()&&file.isReadable())return file.absoluteFilePath();
    }
    return {};
}
inline QJsonObject readObject(const QString& path){
    QFile f(path);
    if(!f.open(QIODevice::ReadOnly)||f.size()>1024*1024)return {};
    return QJsonDocument::fromJson(f.readAll()).object();
}
inline QJsonObject proof(const QString& path,const QString& id,const QString& code,const QString& day,bool hashAudio){
    const QFileInfo f(path);
    if(id.isEmpty()||day.isEmpty()||!code.startsWith("TTS_",Qt::CaseInsensitive)||
       !f.isAbsolute()||!f.isFile()||f.isSymLink()||f.size()<128)return {};
    const auto job=readObject(path+".job.json"),meta=readObject(path+".json");
    const auto signature=job.value("signature").toString(),sha=meta.value("audioSha256").toString();
    const auto validity=job.value("validadeAudio").toString("diario");
    if(!job.value("isHour").isBool()||job.value("isHour").toBool()||
       job.value("occurrenceId").toString()!=id||QDir::cleanPath(job.value("outputPath").toString())!=QDir::cleanPath(path)||
       (job.contains("code")&&job.value("code").toString()!=code)||
       (meta.contains("occurrenceId")&&meta.value("occurrenceId").toString()!=id)||
       job.value("commandId").toString().isEmpty()||job.value("commandId")!=meta.value("commandId")||
       signature.size()!=64||meta.value("signature").toString()!=signature||sha.size()!=64||
       (validity!="permanente"&&(validity!="diario"||job.value("dataReferencia").toString()!=day))||
       (meta.contains("dataReferencia")&&meta.value("dataReferencia")!=job.value("dataReferencia"))||
       job.value("context").toObject().contains("REFRAO_BINDING"))return {};
    QFile audio(path);
    if(!audio.open(QIODevice::ReadOnly))return {};
    const auto header=audio.read(12);
    if(header.size()!=12||header.left(4)!="RIFF"||header.mid(8,4)!="WAVE")return {};
    if(hashAudio){
        if(!audio.seek(0))return {};
        QCryptographicHash hash(QCryptographicHash::Sha256);
        if(!hash.addData(&audio)||QString::fromLatin1(hash.result().toHex())!=sha)return {};
    }
    return {{"path",path},{"id",id},{"code",code},{"day",day},{"signature",signature},
            {"sha",sha},{"size",f.size()},{"modified",f.lastModified().toMSecsSinceEpoch()}};
}
// An already issued, ordinary first-generation job. Never invent context,
// regenerate a stale hour/refrain, or overwrite an existing audio revision.
inline bool jobMatches(const QString& path,const QString& id,const QString& code,const QString& day,const QString& signature){
    if(id.isEmpty()||!QDir::isAbsolutePath(path)||!path.endsWith(".wav",Qt::CaseInsensitive)||
       path.endsWith(".manual.wav",Qt::CaseInsensitive)||!code.startsWith("TTS_",Qt::CaseInsensitive)||signature.size()!=64)return false;
    const QFileInfo info(path+".job.json");
    if(info.isSymLink())return false;
    const auto j=readObject(path+".job.json");
    return j.value("occurrenceId").toString()==id&&j.value("code").toString()==code&&
        QDir::cleanPath(j.value("outputPath").toString())==QDir::cleanPath(path)&&
        j.value("signature").toString()==signature&&j.value("isHour").isBool()&&!j.value("isHour").toBool()&&
        j.value("dataReferencia").toString()==day&&
        (j.value("validadeAudio").toString()=="diario"||j.value("validadeAudio").toString()=="permanente")&&
        !j.value("context").toObject().contains("REFRAO_BINDING")&&
        !j.value("commandId").toString().isEmpty()&&QDir::isAbsolutePath(j.value("catalogPath").toString());
}
inline bool matches(const QJsonObject& p,const QString& day,bool hashAudio){
    return !p.isEmpty()&&p.value("day").toString()==day&&
        proof(p.value("path").toString(),p.value("id").toString(),p.value("code").toString(),day,hashAudio)==p;
}
}
