#pragma once
#include <QJsonObject>
#include <QDateTime>
#include <QSettings>
#include <QStringList>
namespace CatarinaWeatherPrompt {
inline QJsonObject values;
inline QDateTime forecastTime, receivedTime;
inline QString meteoredHash;
inline QStringList keys(){return {"TEMPERATURA","TEMPO_ATUAL","UMIDADE","VENTO","FONTE_TEMPO","HORARIO_PREVISAO","CIDADE_PREVISAO","SENSACAO_TERMICA","TEMPERATURA_MINIMA","TEMPERATURA_MAXIMA","CHANCE_CHUVA","CHANCE_CHUVA_HOJE","VOLUME_CHUVA","RAJADAS","PRESSAO","INDICE_UV","NASCER_SOL","POR_SOL","FASE_LUA","PREVISAO_HOJE","PREVISAO_AMANHA","NEBULOSIDADE","DIRECAO_VENTO","ILUMINACAO_LUA"};}
inline QJsonObject snapshot(){
    const QSettings s;
    const auto now=QDateTime::currentDateTimeUtc();
    if(!s.value("studio/tempo_online",false).toBool()||
       values.value("FONTE_TEMPO").toString()!="Meteored"||
       !s.value("studio/meteored_terms",false).toBool()||
       meteoredHash!=s.value("studio/meteored_hash").toString().trimmed()||!forecastTime.isValid()||!receivedTime.isValid()||
       now.secsTo(forecastTime)< -60||now.secsTo(forecastTime)>7200||receivedTime.secsTo(now)<0||receivedTime.secsTo(now)>7200)return {};
    return values;
}
inline QString expand(QString text,const QJsonObject& context){
    for(const auto& key:keys()){
        const QString value=context.value(key).toString().trimmed();
        text.replace("{"+key+"}",value.isEmpty()?QString("dado meteorologico indisponivel (nao inventar)"):value,Qt::CaseInsensitive);
    }
    return text;
}
}
