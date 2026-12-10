#pragma once
#include "audio_markers.hpp"
#include <QHash>
#include <QString>

// Persistencia isolada dos marcadores por ID estavel do acervo.
// Nada desta classe altera MP3/WAV, playlist ou player AR.
class MarkerStore {
public:
    using Records=QHash<QString,catarina::AudioMarkers>;
    static QString path();
    static bool load(const QString& file,Records& out,QString& error);
    static bool save(const QString& file,const Records& records,QString& error);
    static bool update(const QString& file,const catarina::AudioMarkers& marker,QString& error);
};
