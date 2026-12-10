#include "mixstore.hpp"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <algorithm>
#include <cmath>

namespace {
using catarina::mix::Profile;
using catarina::mix::Style;
using catarina::mix::Globals;
bool intValue(const QJsonValue& v,int min,int max,int& value){
    if(!v.isDouble())return false;
    const auto x=v.toDouble();
    if(!std::isfinite(x)||x<min||x>max||std::floor(x)!=x)return false;
    value=int(x);return true;
}
bool parseProfile(const QJsonValue& v,Profile& out,QString& err){
    if(!v.isObject()){err="Perfil de mixagem nao e um objeto JSON.";return false;}
    const auto o=v.toObject();int style=0,overlap=0,duck=0,fadeIn=0,fadeOut=0;
    if(!intValue(o.value("mode"),0,3,style)||
       !intValue(o.value("overlapMs"),0,3600000,overlap)||
       !intValue(o.value("duckDb"),0,36,duck)||
       !intValue(o.value("fadeInMs"),0,3600000,fadeIn)||
       !intValue(o.value("fadeOutMs"),0,3600000,fadeOut)){
        err="Campo numerico de mixagem invalido ou ausente.";return false;
    }
    const Profile p{Style(style),overlap,duck,fadeIn,fadeOut};
    std::string cause;
    if(!catarina::mix::validProfile(p,cause)){err=QString::fromStdString(cause);return false;}
    out=p;return true;
}
QJsonObject toObject(const Profile& p){
    return {{"mode",int(p.style)},{"overlapMs",double(p.overlapMs)},
            {"duckDb",p.duckDb},{"fadeInMs",double(p.fadeInMs)},
            {"fadeOutMs",double(p.fadeOutMs)}};
}
}
QString MixStore::path(){
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation))
        .filePath("mixagem_global_v1.json");
}
bool MixStore::load(const QString& file,State& out,QString& err){
    err.clear();
    if(!QFileInfo::exists(file)){out=State{};return true;}
    QFile f(file);
    if(!f.open(QIODevice::ReadOnly)){err="Nao foi possivel ler a central de mixagem.";return false;}
    if(f.size()>16*1024*1024){err="Arquivo de mixagem excessivamente grande.";return false;}
    QJsonParseError parse;
    const auto doc=QJsonDocument::fromJson(f.readAll(),&parse);
    if(parse.error!=QJsonParseError::NoError||!doc.isObject()){
        err="JSON de mixagem corrompido. Preservado, nao sera sobrescrito.";return false;
    }
    const auto root=doc.object();
    const int schema=root.value("schema").toInt(-1);
    if(!root.value("schema").isDouble()||(schema!=1&&schema!=2)||
       !root.value("profiles").isObject()||!root.value("overrides").isArray()){
        err="Formato de mixagem nao reconhecido. Original preservado.";return false;
    }
    State staged;
    const auto profiles=root.value("profiles").toObject();
    if(!parseProfile(profiles.value("music"),staged.globals.music,err)||
       !parseProfile(profiles.value("vinheta"),staged.globals.vinheta,err)||
       !parseProfile(profiles.value("commercial"),staged.globals.commercial,err)||
       !parseProfile(profiles.value("other"),staged.globals.other,err))return false;
    // R21Z18A e anteriores nao tinham as duas abas. Ausencia usa os
    // padroes da R21Z18B sem regravar ou corromper o JSON herdado.
    if(profiles.contains("locucao") &&
       !parseProfile(profiles.value("locucao"),staged.globals.locucao,err))return false;
    if(profiles.contains("horaCerta") &&
       !parseProfile(profiles.value("horaCerta"),staged.globals.horaCerta,err))return false;
    for(const auto& val:root.value("overrides").toArray()){
        if(!val.isObject()){err="Override individual invalido.";return false;}
        const auto obj=val.toObject();const auto key=obj.value("recordId");
        if(!key.isString()||key.toString().trimmed().isEmpty()||staged.overrides.contains(key.toString())){
            err="ID individual vazio ou duplicado.";return false;
        }
        Profile p;
        if(!parseProfile(obj.value("profile"),p,err))return false;
        staged.overrides.insert(key.toString(),p);
    }
    // Primeira leitura da configuracao antiga (schema 1): antes da R12,
    // Crossfade podia ser herdado automaticamente. NUNCA ativar fade sem
    // escolha feita no novo editor. A copia original continua preservada.
    if(schema==1){
        const auto toDry=[](Profile& p){
            if(p.style==Style::Crossfade){
                p.style=Style::DryOverlap;
                p.fadeInMs=0;p.fadeOutMs=0;p.duckDb=0;
            }
        };
        toDry(staged.globals.music);toDry(staged.globals.vinheta);
        toDry(staged.globals.commercial);toDry(staged.globals.other);
        for(auto it=staged.overrides.begin();it!=staged.overrides.end();++it)
            toDry(it.value());
    }
    out=std::move(staged);return true;
}
bool MixStore::save(const QString& file,const State& state,QString& err){
    err.clear();
    const auto validate=[&](const Profile& p){std::string reason;
        if(catarina::mix::validProfile(p,reason))return true;
        err=QString::fromStdString(reason);return false;};
    if(!validate(state.globals.music)||!validate(state.globals.vinheta)||
       !validate(state.globals.commercial)||!validate(state.globals.other)||
       !validate(state.globals.locucao)||!validate(state.globals.horaCerta))return false;
    QJsonArray entries;
    auto keys=state.overrides.keys();std::sort(keys.begin(),keys.end());
    for(const auto& id:keys){
        if(id.trimmed().isEmpty()||!validate(state.overrides[id])){
            if(err.isEmpty()) err="ID individual invalido.";
            return false;
        }
        entries.append(QJsonObject{{"recordId",id},{"profile",toObject(state.overrides[id])}});
    }
    const QJsonObject profiles{{"music",toObject(state.globals.music)},
        {"vinheta",toObject(state.globals.vinheta)},
        {"commercial",toObject(state.globals.commercial)},
        {"other",toObject(state.globals.other)},
        {"locucao",toObject(state.globals.locucao)},
        {"horaCerta",toObject(state.globals.horaCerta)}};
    const QJsonObject root{{"schema",2},{"profiles",profiles},{"overrides",entries}};
    if(!QDir().mkpath(QFileInfo(file).absolutePath())){
        err="Nao foi possivel criar pasta de mixagem.";return false;
    }
    QSaveFile target(file);
    if(!target.open(QIODevice::WriteOnly)){err="Nao foi possivel abrir a gravacao atomica.";return false;}
    const auto data=QJsonDocument(root).toJson(QJsonDocument::Indented);
    if(target.write(data)!=data.size()||!target.commit()){
        target.cancelWriting();err="Falha no salvamento: configuracao anterior preservada.";return false;
    }
    return true;
}
catarina::mix::Profile MixStore::effective(const State& s,const QString& id,
                                            catarina::ItemType type){
    const auto it=s.overrides.constFind(id);
    if(it!=s.overrides.cend())return it.value();
    return catarina::mix::category(s.globals,type);
}
