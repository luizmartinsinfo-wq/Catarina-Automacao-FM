#pragma once
#include <QCryptographicHash>
#include <QDate>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>

// Schema 5: a revisao oficial e independente da geracao de cada dia.
// Schema 3/4 continuam legiveis. Nunca aceitar caminhos arbitrarios.
namespace CatarinaDailyRefs {
inline bool validGeneration(const QString& g){
    if(g.isEmpty()||g.size()>64)return false;
    for(const QChar c:g)if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')||c=='-'))return false;
    return true;
}
inline QString forDay(const QJsonObject& m,const QString& date){
    return m.value("schema").toInt()==5?m.value("dayGenerations").toObject().value(date).toString():m.value("generation").toString();
}
inline bool valid(const QJsonObject& m){
    const int schema=m.value("schema").toInt();
    if((schema!=3&&schema!=4&&schema!=5)||!validGeneration(m.value("generation").toString())||!m.value("dates").isArray()||!m.value("sha256").isObject())return false;
    const auto dates=m.value("dates").toArray();const auto hashes=m.value("sha256").toObject();
    if(dates.size()>366||dates.size()!=hashes.size())return false;
    if(schema==5&&(!m.value("dayGenerations").isObject()||m.value("dayGenerations").toObject().size()!=dates.size()))return false;
    QString last;
    for(const auto& value:dates){
        const auto date=value.toString();const auto hash=hashes.value(date).toString();
        if(!value.isString()||date.size()!=10||date<=last||QDate::fromString(date,"yyyy-MM-dd").toString("yyyy-MM-dd")!=date||!validGeneration(forDay(m,date))||hash.size()!=64)return false;
        for(const QChar c:hash)if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')))return false;
        last=date;
    }
    return true;
}
inline QString stateHash(const QJsonObject& m){
    const QJsonObject state{{"dates",m.value("dates")},{"sha256",m.value("sha256")},{"dayGenerations",m.value("dayGenerations")},{"syncManaged",m.value("syncManaged")},{"sourceFingerprint",m.value("sourceFingerprint")}};
    return QString::fromLatin1(QCryptographicHash::hash(QJsonDocument(state).toJson(QJsonDocument::Compact),QCryptographicHash::Sha256).toHex());
}
}
