#include "legacy_mirror_writer.hpp"
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>
LegacyMirrorResult writeLegacyMirror(const LegacyMirrorSnapshot& snapshot){
    QElapsedTimer timer;timer.start();
    auto result=[&](bool ok,const QString& error=QString()){return LegacyMirrorResult{ok,error,static_cast<double>(timer.elapsed())};};
    const QString manifest=QDir(QFileInfo(snapshot.path).absolutePath()).filePath("programacao_diaria/manifest.json");
    auto stillOfficial=[&]{QFile file(manifest);if(!file.open(QIODevice::ReadOnly)||file.size()>1024*1024)return false;
        const auto doc=QJsonDocument::fromJson(file.readAll());return doc.isObject()&&!snapshot.generation.isEmpty()&&doc.object().value("generation").toString()==snapshot.generation;};
    if(!stillOfficial())return result(false,"Geracao oficial mudou antes do espelho.");
    auto contents=snapshot.contents;
    if(!snapshot.days.isEmpty()){QJsonArray blocks;for(const auto& day:snapshot.days)for(const auto& block:day)blocks.append(block);contents.insert("blocks",blocks);}
    const auto bytes=QJsonDocument(contents).toJson(QJsonDocument::Compact);QSaveFile output(snapshot.path);
    if(!output.open(QIODevice::WriteOnly)||output.write(bytes)!=bytes.size())return result(false,"Escrita do espelho falhou: "+output.errorString());
    if(!stillOfficial()){output.cancelWriting();return result(false,"Geracao oficial mudou durante o espelho.");}
    if(!output.commit())return result(false,"Publicacao do espelho falhou: "+output.errorString());
    return result(true);
}
