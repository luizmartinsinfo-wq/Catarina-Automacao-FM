#pragma once
// Variaveis institucionais compartilhadas pela producao e pelo gerador da GRADE.
// O cadastro da radio e equipe fica no campo "config" do JSON existente.
#include <QJsonObject>
#include <QJsonArray>
#include <QString>
#include <QStringList>
#include <QDateTime>

inline QString catarinaStationExpand(QString text,const QJsonObject& config,
                                      const QJsonObject& program=QJsonObject{}) {
    const QJsonObject radio=config.value("dadosRadio").toObject();
    const QJsonArray staff=config.value("equipeRadio").toArray();
    const auto radioValue=[&](const QString& key,const QString& fallback={}){
        const QString entry=radio.value(key).toString().trimmed();
        return entry.isEmpty()?fallback:entry;
    };
    QJsonObject currentPresenter;
    QStringList people;
    for(const QJsonValue& value:staff){
        const QJsonObject person=value.toObject();
        const QString personName=person.value("nome").toString().trimmed();
        if(!personName.isEmpty()) people<<personName;
        if(!program.value("apresentadorId").toString().isEmpty() &&
           program.value("apresentadorId").toString()==person.value("id").toString())currentPresenter=person;
    }
    const QString name=radioValue("nome","Catarina FM");
    const QString frequency=radioValue("frequencia","87.9");
    const QString slogan=radioValue("slogan","A radio da nossa terra");
    const QStringList variations={name,name+" "+frequency,"Catarina","aqui na Radio Catarina",slogan};
    const int variant=int((QDateTime::currentSecsSinceEpoch()/60)%variations.size());
    const QList<QPair<QString,QString>> fields={
        {"NOME_RADIO",name},{"FREQUENCIA_RADIO",frequency},{"SLOGAN_RADIO",slogan},
        {"CHAMADA_RADIO",variations.at(variant)},
        {"WHATSAPP_RADIO",radioValue("whatsapp","WhatsApp nao cadastrado")},
        {"TELEFONE_RADIO",radioValue("telefone","telefone nao cadastrado")},
        {"ENDERECO_RADIO",radioValue("endereco","endereco nao cadastrado")},
        {"SITE_RADIO",radioValue("site","catarinafm.com.br")},
        {"INSTAGRAM_RADIO",radioValue("instagram","@RadioCatarinaFM")},
        {"REDES_SOCIAIS_RADIO",radioValue("redes","redes sociais nao cadastradas")},
        {"EQUIPE_RADIO",people.isEmpty()?QString("equipe nao cadastrada"):people.join(", ")},
        {"APRESENTADOR_PROGRAMA",currentPresenter.value("nome").toString("apresentador nao selecionado")},
        {"FUNCAO_APRESENTADOR",currentPresenter.value("funcao").toString("funcao nao cadastrada")},
        {"PERFIL_APRESENTADOR",currentPresenter.value("perfil").toString("perfil nao cadastrado")}
    };
    for(const auto& entry:fields)text.replace("{"+entry.first+"}",entry.second,Qt::CaseInsensitive);
    return text;
}
