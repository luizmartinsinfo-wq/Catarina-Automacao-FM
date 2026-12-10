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
inline bool matches(const QJsonObject& p,const QString& day,bool hashAudio){
    return !p.isEmpty()&&p.value("day").toString()==day&&
        proof(p.value("path").toString(),p.value("id").toString(),p.value("code").toString(),day,hashAudio)==p;
}
}
