#pragma once
#include <QSettings>
#include <QString>
#include <QFileInfo>
#include <algorithm>

namespace catarina::ttsbed {
struct Profile {
    QString mode = "inherit";
    QString path;
    int db = -10;
    int duck = 0;
};
inline QString key(const QString& scope,const QString& id) {
    return QStringLiteral("tts_fx/bed_profiles/")+scope+"/"+id+"/";
}
inline Profile read(const QSettings& s,const QString& scope,const QString& id) {
    if(id.isEmpty())return {};
    const auto k=key(scope,id);
    Profile p;
    p.mode=s.value(k+"mode","inherit").toString();
    if(p.mode!="custom"&&p.mode!="off")p.mode="inherit";
    p.path=s.value(k+"path").toString().trimmed();
    p.db=std::clamp(s.value(k+"db",-10).toInt(),-42,0);
    p.duck=std::clamp(s.value(k+"duck",0).toInt(),0,30);
    return p;
}
inline Profile global(const QSettings& s) {
    return {"custom",s.value("tts_fx/bed_path").toString().trimmed(),
        std::clamp(s.value("tts_fx/bed_db_v2",-10).toInt(),-42,0),
        std::clamp(s.value("tts_fx/duck_db_v2",0).toInt(),0,30)};
}
inline Profile resolve(const QSettings& s,const QString& programId,const QString& blockId) {
    const auto block=read(s,"block",blockId);
    if(block.mode!="inherit")return block;
    const auto program=read(s,"program",programId);
    if(program.mode!="inherit")return program;
    return global(s);
}
inline void save(QSettings& s,const QString& scope,const QString& id,const Profile& p) {
    if(id.isEmpty())return;
    const auto k=key(scope,id);
    s.setValue(k+"mode",p.mode);s.setValue(k+"path",p.path);
    s.setValue(k+"db",p.db);s.setValue(k+"duck",p.duck);
    s.sync();
}
inline QString describe(const Profile& p) {
    if(p.mode=="off"||p.path.isEmpty())return QStringLiteral("Sem trilha");
    return QFileInfo(p.path).fileName()+QStringLiteral(" | %1 dB | ducking %2 dB").arg(p.db).arg(p.duck);
}
}
