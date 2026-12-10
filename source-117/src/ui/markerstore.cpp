#include "markerstore.hpp"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QSet>
#include <QByteArray>
#include <limits>
#include <cmath>
#include <algorithm>

namespace {
QString qt(const std::string& text){return QString::fromUtf8(text.data(),qsizetype(text.size()));}
std::string utf8(const QString& text){const QByteArray b=text.toUtf8();return std::string(b.constData(),size_t(b.size()));}
// Qt JSON armazena numeros como double: evitar valores fora da faixa exata.
bool number(const QJsonValue& value,qint64& n){
    if(!value.isDouble())return false;
    const double d=value.toDouble();
    if(!std::isfinite(d)||d<0||d>9007199254740991.0||std::floor(d)!=d)return false;
    n=qint64(d);return true;
}
}
QString MarkerStore::path(){
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation))
        .filePath("marcadores_acervo_v1.json");
}
bool MarkerStore::load(const QString& file,Records& out,QString& error){
    error.clear();out.clear();
    if(!QFileInfo::exists(file))return true;
    QFile f(file);
    if(!f.open(QIODevice::ReadOnly)){error="Nao foi possivel ler o arquivo de marcadores.";return false;}
    if(f.size()>16*1024*1024){error="Arquivo de marcadores excessivamente grande.";return false;}
    QJsonParseError parse;
    const auto doc=QJsonDocument::fromJson(f.readAll(),&parse);
    if(parse.error!=QJsonParseError::NoError||!doc.isObject()){
        error="Marcadores em JSON invalido: cadastro preservado, nao sera sobrescrito.";return false;
    }
    const auto root=doc.object();
    if(!root.value("schema").isDouble()||root.value("schema").toInt(-1)!=1
       ||!root.value("items").isArray()){
        error="Formato de marcadores desconhecido: arquivo preservado.";return false;
    }
    Records staged;
    for(const auto& value:root.value("items").toArray()){
        if(!value.isObject()){error="Entrada de marcador invalida.";return false;}
        const auto o=value.toObject();
        const auto key=o.value("recordId");
        if(!key.isString()||key.toString().isEmpty()||staged.contains(key.toString())){
            error="ID vazio ou duplicado nos marcadores.";return false;
        }
        qint64 start=0,end=0,mix=0,mixIn=0,introEnd=0;
        if(!number(o.value("startMs"),start)){
            error="Inicio de marcador invalido.";return false;
        }
        catarina::AudioMarkers m;
        m.recordId=utf8(key.toString());m.usefulStartMs=start;
        if(o.contains("endMs")){
            if(!number(o.value("endMs"),end)){error="Fim de marcador invalido.";return false;}
            m.usefulEndMs=end;
        }
        if(o.contains("mixMs")){
            if(!number(o.value("mixMs"),mix)){error="Ponto de mixagem invalido.";return false;}
            m.mixPointMs=mix;
        }
        if(o.contains("mixInDurationMs")){
            if(!number(o.value("mixInDurationMs"),mixIn)){
                error="Duracao da mixagem de entrada invalida.";return false;
            }
            m.mixInDurationMs=mixIn;
        }
        if(o.contains("introEndMs")){
            if(!number(o.value("introEndMs"),introEnd)){
                error="Fim de introducao invalido.";return false;
            }
            m.introEndMs=introEnd;
        }
        std::string reason;
        if(!catarina::validateMarkers(m,std::nullopt,reason)){
            error="Marcador inconsistente: "+qt(reason);return false;
        }
        staged.insert(key.toString(),std::move(m));
    }
    out=std::move(staged);return true;
}
bool MarkerStore::save(const QString& file,const Records& records,QString& error){
    error.clear();
    QJsonArray entries;
    auto keys=records.keys();std::sort(keys.begin(),keys.end());
    for(const auto& key:keys){
        const auto& m=records[key];
        if(key!=qt(m.recordId)){
            error="ID do acervo nao corresponde ao marcador.";return false;
        }
        std::string reason;
        if(!catarina::validateMarkers(m,std::nullopt,reason)){
            error="Marcador invalido: "+qt(reason);return false;
        }
        QJsonObject obj;
        obj["recordId"]=key;
        obj["startMs"]=double(m.usefulStartMs);
        if(m.usefulEndMs)obj["endMs"]=double(*m.usefulEndMs);
        if(m.mixPointMs)obj["mixMs"]=double(*m.mixPointMs);
        if(m.mixInDurationMs)obj["mixInDurationMs"]=double(*m.mixInDurationMs);
        if(m.introEndMs)obj["introEndMs"]=double(*m.introEndMs);
        entries.append(obj);
    }
    QJsonObject root;root["schema"]=1;root["items"]=entries;
    if(!QDir().mkpath(QFileInfo(file).absolutePath())){
        error="Nao foi possivel criar a pasta dos marcadores.";return false;
    }
    QSaveFile f(file);
    if(!f.open(QIODevice::WriteOnly)){
        error="Nao foi possivel abrir salvamento atomico de marcadores.";return false;
    }
    const auto bytes=QJsonDocument(root).toJson(QJsonDocument::Indented);
    if(f.write(bytes)!=bytes.size()||!f.commit()){
        f.cancelWriting();error="Falha ao gravar marcadores. Original preservado.";return false;
    }
    return true;
}
bool MarkerStore::update(const QString& file,const catarina::AudioMarkers& marker,QString& error){
    Records entries;
    if(!load(file,entries,error))return false; // jamais sobrescrever JSON corrompido
    const QString key=qt(marker.recordId);
    if(key.isEmpty()){error="Audio sem identidade permanente.";return false;}
    entries.insert(key,marker);
    return save(file,entries,error);
}
