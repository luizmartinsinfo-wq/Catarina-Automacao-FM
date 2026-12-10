#pragma once

#include <QDir>
#include <QFileInfo>
#include <QFileInfoList>
#include <QStringList>

// Fonte única de arquivos na Biblioteca e no sorteio de pastas.
// Filtra somente a pasta escolhida: não atravessa subpastas automaticamente.
namespace catarina::libraryui {
inline const QStringList& audioNameFilters(){
    static const QStringList filters={
        "*.mp3","*.wav","*.flac","*.ogg","*.aac","*.m4a","*.wma","*.txt"
    };
    return filters;
}

inline QFileInfoList folderAudioFiles(const QString& path){
    const QDir dir(path);
    if(!dir.exists())return {};
    // A lista completa é o resultado desejado: uma única enumeração do disco.
    return dir.entryInfoList(audioNameFilters(),
        QDir::Files|QDir::Readable|QDir::NoSymLinks|QDir::Hidden|QDir::System,
        QDir::Name);
}
}
