#pragma once
#include "music_rules.hpp"
#include "timeline.hpp"
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSettings>
#include <QStringList>
#include <algorithm>
namespace catarina::rules::qt {
inline QString normalized(QString s){
    QString out;
    for(QChar c:s.normalized(QString::NormalizationForm_D).toCaseFolded()){
        if(c.category()==QChar::Mark_NonSpacing||c.category()==QChar::Mark_SpacingCombining||c.category()==QChar::Mark_Enclosing)continue;
        out.append(c.isLetterOrNumber()?c:QChar(' '));
    }
    return out.simplified();
}
inline std::vector<Key> keys(const Item& item){
    std::vector<Key> out;
    auto add=[&](Kind k,const QString& v){if(!v.isEmpty()&&std::none_of(out.begin(),out.end(),[&](const Key& x){return x.kind==k&&x.value==v.toStdString();}))out.push_back({k,v.toStdString()});};
    if(item.type!=ItemType::Music&&item.type!=ItemType::Vinheta)return out;
    const auto path=QString::fromStdString(item.path);
    if(path.isEmpty())return out;
    const auto clean=QDir::cleanPath(QDir::fromNativeSeparators(path)).toCaseFolded();
    if(item.type==ItemType::Vinheta){add(Kind::Vinheta,clean);return out;}
    add(Kind::Track,"path:"+clean);
    if(!item.code.empty())add(Kind::Track,"code:"+QString::fromStdString(item.code).toCaseFolded());
    add(Kind::Folder,clean.section('/',0,-2));
    QString title=QString::fromStdString(item.title);
    static const QRegularExpression dash(QStringLiteral("\\s+[-–—]\\s+"));
    const auto match=dash.match(title);
    if(!match.hasMatch())return out; // no guessing artist from bare title
    const auto artist=title.left(match.capturedStart()).trimmed();
    auto song=title.mid(match.capturedEnd()).trimmed();
    static const QRegularExpression feat(QStringLiteral("\\s*(?:\\(|\\[)?(?:feat\\.?|ft\\.?|part\\.?|participa(?:ção|cao))\\s+"),QRegularExpression::CaseInsensitiveOption);
    auto featuring=feat.match(song);
    QString participants=artist;
    if(featuring.hasMatch()){
        participants+=" feat. "+song.mid(featuring.capturedEnd()).remove(QRegularExpression(QStringLiteral("[)\\]]+$")));
        song=song.left(featuring.capturedStart()).trimmed();
    }
    const auto parts=participants.split(feat,Qt::SkipEmptyParts);
    for(const auto& p:parts)add(Kind::Artist,normalized(p)); // preserve duos: Jorge e Mateus
    if(!parts.isEmpty()&&!normalized(parts.first()).isEmpty()&&!normalized(song).isEmpty())
        add(Kind::Track,"name:"+normalized(parts.first())+"|"+normalized(song));
    return out;
}
inline QString historyKey(const Key& k){
    const QByteArray raw=QByteArray::number(int(k.kind))+":"+QByteArray::fromStdString(k.value);
    return "regras_musicais/historico_v1/"+QString::fromLatin1(QCryptographicHash::hash(raw,QCryptographicHash::Sha256).toHex());
}
inline Policy policy(const QSettings& s){
    auto minutes=[&](const char* key,int fallback){return std::clamp(s.value(QString("regras_musicais/")+key,fallback).toInt(),0,1440);};
    return {minutes("musica",180),minutes("artista",60),minutes("pasta",0),minutes("vinheta",0),s.value("regras_musicais/historico",true).toBool(),s.value("regras_musicais/futuro",true).toBool()};
}
inline QString kindName(Kind k){switch(k){case Kind::Track:return "Mesma música";case Kind::Artist:return "Mesmo artista / dupla / banda";case Kind::Folder:return "Mesma pasta musical";case Kind::Vinheta:return "Mesma vinheta";}return {};}
}
