#include "fixojournal.hpp"

#include <QDate>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QLockFile>
#include <QSaveFile>

namespace {
constexpr qint64 kMaxJournalBytes=16*1024*1024;

bool validSlot(const QString& slot) {
    const auto bar=slot.indexOf('|');
    if(bar!=10 || slot.size()<12)return false;
    const auto date=QDate::fromString(slot.left(10),"yyyy-MM-dd");
    if(!date.isValid() || date.toString("yyyy-MM-dd")!=slot.left(10))return false;
    bool ok=false;
    const auto minute=slot.mid(11).toInt(&ok);
    return ok && minute>=0 && minute<1440 && QString::number(minute)==slot.mid(11);
}

bool read(const QString& path,QJsonArray& events,std::set<std::string>& registeredSlots,QString& error) {
    events=QJsonArray{};
    registeredSlots.clear();
    QFile input(path);
    if(!input.exists())return true;
    if(!input.open(QIODevice::ReadOnly)) {
        error="Sem acesso ao arquivo de registro dos FIXOS.";return false;
    }
    if(input.size()>kMaxJournalBytes) {
        error="Registro dos FIXOS acima do limite. Preserve o arquivo e solicite revisao.";
        return false;
    }
    QJsonParseError parse;
    const auto doc=QJsonDocument::fromJson(input.readAll(),&parse);
    if(parse.error!=QJsonParseError::NoError || !doc.isObject() ||
       doc.object().value("schema").toInt()!=1 ||
       !doc.object().value("events").isArray()) {
        error="Registro dos FIXOS invalido. O arquivo nao foi modificado.";
        return false;
    }
    events=doc.object().value("events").toArray();
    for(const auto& value:events) {
        if(!value.isObject() || !value.toObject().value("slot").isString()) {
            error="Registro com evento invalido. O arquivo nao foi modificado.";
            return false;
        }
        const auto slot=value.toObject().value("slot").toString();
        if(!validSlot(slot) || !registeredSlots.insert(slot.toStdString()).second) {
            error="Registro com horario FIXO invalido ou duplicado. O arquivo nao foi modificado.";
            return false;
        }
    }
    return true;
}
}

bool FixoJournal::load(const QString& file,std::set<std::string>& registeredSlots,QString& error) {
    QJsonArray records;
    return read(file,records,registeredSlots,error);
}

bool FixoJournal::matchesReservation(const QString& file,const QString& slot,
        const QString& blockId,const QString& reason,QString& error){
    QJsonArray records;std::set<std::string> reservedSlots;
    if(!read(file,records,reservedSlots,error))return false;
    for(const auto& value:records){
        const auto r=value.toObject();
        if(r.value("slot").toString()!=slot)continue;
        if(r.value("blockId").toString()==blockId&&r.value("reason").toString()==reason&&
           r.value("state").toString()=="RESERVADO_ANTES_DO_DISPARO")return true;
        break;
    }
    error="Reserva do motor FIXO nao corresponde ao bloco.";return false;
}

bool FixoJournal::reserve(const QString& file,const QString& slot,
                          const QString& blockId,const QString& reason,
                          std::set<std::string>& registeredSlots,QString& error) {
    if(!validSlot(slot)) {error="Horario FIXO invalido.";return false;}
    // Uma instancia por vez grava. Travamento evita perder evento simultaneo.
    QLockFile lock(file+".lock");
    lock.setStaleLockTime(60000);
    if(!lock.tryLock(100)) {
        error="Registro de FIXO em uso por outra instancia.";return false;
    }
    QJsonArray records;
    std::set<std::string> diskSlots;
    if(!read(file,records,diskSlots,error))return false;
    registeredSlots.insert(diskSlots.begin(),diskSlots.end());
    if(diskSlots.contains(slot.toStdString())) {
        error="FIXO ja reservado em outra instancia; nenhum novo disparo permitido.";
        return false;
    }
    records.append(QJsonObject{
        {"slot",slot}, {"blockId",blockId},{"reason",reason},
        {"recordedAt",QDateTime::currentDateTime().toString(Qt::ISODateWithMs)},
        {"state","RESERVADO_ANTES_DO_DISPARO"}
    });
    const auto bytes=QJsonDocument(QJsonObject{{"schema",1},{"events",records}})
        .toJson(QJsonDocument::Indented);
    if(bytes.size()>kMaxJournalBytes) {
        error="Registro dos FIXOS atingiu tamanho maximo. Necessaria revisao.";
        return false;
    }
    QSaveFile output(file);
    if(!output.open(QIODevice::WriteOnly)) {
        error="Nao foi possivel abrir registro dos FIXOS para salvar.";return false;
    }
    if(output.write(bytes)!=bytes.size() || !output.commit()) {
        error="Falha de gravacao do registro FIXO. Audio em execucao preservado.";
        return false;
    }
    registeredSlots.insert(slot.toStdString());
    return true;
}
