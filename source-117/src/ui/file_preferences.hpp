#pragma once
#include "file_volume.hpp"
#include <QDir>
#include <QFileInfo>
#include <QCryptographicHash>
#include <QSettings>
namespace catarina::fileprefs {
inline QString key(QString path){
    path=QDir::cleanPath(QFileInfo(path).absoluteFilePath());
#ifdef Q_OS_WIN
    path=path.toCaseFolded();
#endif
    return "audio_individual/"+QString::fromLatin1(QCryptographicHash::hash(path.toUtf8(),QCryptographicHash::Sha256).toHex())+"/";
}
inline int volumePercent(const QString& path,const QSettings& settings){
    if(path.isEmpty())return 100;
    bool ok=false;const int value=settings.value(key(path)+"volume_percent",100).toInt(&ok);
    return ok?catarina::filevolume::percent(value):100;
}
inline int volumePercent(const QString& path){return volumePercent(path,QSettings{});}
}
