#pragma once
#include "file_preferences.hpp"
#include "mix_policy.hpp"
#include "audio_markers.hpp"
#include <QStringList>
#include <optional>
#include <atomic>
namespace catarina::speech {
inline std::atomic<quint64>& revision(){static std::atomic<quint64> n{0};return n;}
inline QString fold(QString s){s=s.normalized(QString::NormalizationForm_D).toCaseFolded();QString out;for(const auto c:s)if(c.category()!=QChar::Mark_NonSpacing)out+=c;return out;}
inline bool voiceLabel(const QString& s){const auto t=fold(s);return t.contains("locuc")||t.contains("notici")||t.contains("jornal")||t.contains("previsao")||t.contains("comentario")||t.contains("boletim")||t=="tts"||t=="tts_gerados";}
inline bool pathVoice(const QString& path){for(const auto& part:QDir::fromNativeSeparators(QFileInfo(path).absolutePath()).split('/'))if(voiceLabel(part))return true;return false;}
inline QString folderKey(const QString& p){return fileprefs::key(p)+"speech_protection";}
inline bool enabled(const QString& path,bool classified,const QSettings& s){
    if(path.isEmpty())return classified;
    const auto individual=s.value(fileprefs::key(path)+"speech_protection","inherit").toString();
    if(individual=="on"||individual=="off")return individual=="on";
    QString dir=QFileInfo(path).absolutePath();
    for(int i=0;i<64;++i){const auto mode=s.value(folderKey(dir),"inherit").toString();if(mode=="on"||mode=="off")return mode=="on";const auto parent=QFileInfo(dir).absolutePath();if(parent==dir||parent.isEmpty())break;dir=parent;}
    return classified||pathVoice(path);
}
inline std::optional<AudioMarkers> markers(std::optional<AudioMarkers> m,bool protect){return protect?std::nullopt:m;}
}
