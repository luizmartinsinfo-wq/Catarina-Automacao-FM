#pragma once
#include <QCryptographicHash>
#include <QSettings>
#include <QStringList>
#include <QUrl>
namespace catarina::streamsources {
inline QString key(const QString& url){return "streaming/per_source/"+QString::fromLatin1(QCryptographicHash::hash(QUrl(url).toEncoded(),QCryptographicHash::Sha256).toHex())+"/";}
inline QStringList urls(const QSettings& s){auto list=s.value("streaming/fontes").toStringList();const auto last=s.value("streaming/url").toString();if(!last.isEmpty()&&!list.contains(last))list.append(last);list.removeAll(QString());list.removeDuplicates();return list;}
inline QString name(const QSettings& s,const QString& u){return s.value(key(u)+"name",u==s.value("streaming/url").toString()?s.value("streaming/nome","A Voz do Brasil").toString():u).toString();}
inline int minutes(const QSettings& s,const QString& u){return qBound(1,s.value(key(u)+"minutes",u==s.value("streaming/url").toString()?s.value("streaming/minutos",60).toInt():60).toInt(),1440);}
}
