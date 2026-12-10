#include "dailyrepository.hpp"
#include "daily_contract.hpp"
#include "day_preparation_cache.hpp"
#include "daily_manifest_refs.hpp"
#include "parallel_day_check.hpp"

#include <QCryptographicHash>
#include <QByteArrayView>
#include <QDate>
#include <QDateTime>
#include <QElapsedTimer>
#include <QHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QLockFile>
#include <QMap>
#include <QSaveFile>
#include <QUuid>
#include <algorithm>
#include <utility>
#include <set>

namespace {
QString qt(const std::string& text) { return QString::fromStdString(text); }
std::string stdstr(const QString& text) { return text.toStdString(); }
QString digest(const QByteArray& bytes) {
    return QString::fromLatin1(QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex());
}
QString home(const QString& dataDirectory) {
    return QDir(dataDirectory).filePath("programacao_diaria");
}
bool validDate(const QString& date) {
    return date.size()==10 && QDate::fromString(date,"yyyy-MM-dd").isValid() &&
           QDate::fromString(date,"yyyy-MM-dd").toString("yyyy-MM-dd")==date;
}
QJsonArray idsInDay(const QSet<QString>& chosen, const QSet<QString>& available) {
    QStringList names;
    const auto& smaller=chosen.size()<available.size()?chosen:available;
    const auto& larger=chosen.size()<available.size()?available:chosen;
    for(const auto& id:smaller)if(larger.contains(id))names<<id;
    names.sort();
    QJsonArray ids;
    for(const auto& id:names)ids.append(id);
    return ids;
}
// Build the index once; the last entry in the original ordered map wins
// if different invalid UTF-8 keys happen to convert to the same QString.
using SourceIndex=QHash<QString,const std::vector<std::string>*>;
QJsonObject sourcesInDay(const SourceIndex& baseline,const QSet<QString>& available) {
    QJsonObject out;
    for(const auto& id:available){
        const auto found=baseline.constFind(id);
        if(found==baseline.cend())continue;
        QJsonArray arr;
        for(const auto& value:*found.value())arr.append(qt(value));
        out.insert(id,arr);
    }
    return out;
}
QJsonObject serializeItem(const catarina::Item& item) {
    return {{"id",qt(item.id)},{"code",qt(item.code)},{"title",qt(item.title)},
            {"path",qt(item.path)},{"type",static_cast<int>(item.type)},
            {"duration",item.durationSeconds}};
}
QJsonObject serializeBlock(const catarina::Block& block) {
    QJsonArray items;
    for(const auto& item:block.items)items.append(serializeItem(item));
    return {{"id",qt(block.id)},{"date",qt(block.date)},
            {"minute",block.minuteOfDay},{"type",static_cast<int>(block.type)},
            {"label",qt(block.label)},{"hardStart",block.hardStart},{"flexibleStart",block.flexibleStart},{"fixedWaitSeconds",block.fixedWaitSeconds},{"fixedOverride",block.fixedOverride},
            {"items",items}};
}
bool atomicWrite(const QString& file, const QByteArray& bytes, QString& error) {
    QSaveFile output(file);
    if(!output.open(QIODevice::WriteOnly)) {
        error="Nao abriu "+file+": "+output.errorString();return false;
    }
    if(output.write(bytes)!=bytes.size() || !output.commit()) {
        error="Falha na escrita atomica de "+file+": "+output.errorString();return false;
    }
    return true;
}
bool readLimited(const QString& path, qint64 maxSize, QByteArray& bytes, QString& error) {
    QFileInfo info(path);
    if(!info.isFile() || info.isSymLink() || info.size()<0 || info.size()>maxSize) {
        error="Arquivo ausente, link ou tamanho excedido: "+path;return false;
    }
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly)) {error="Falha ao ler "+path;return false;}
    bytes=file.readAll();
    if(file.error()!=QFile::NoError || bytes.size()!=info.size()) {
        error="Leitura incompleta: "+path;return false;
    }
    return true;
}
// Read and hash in bounded chunks; retain all original path and size checks.
bool verifyDayDigest(const QString& path,const QString& expected,QString& error){
    constexpr qint64 limit=32*1024*1024;
    const QFileInfo info(path);
    if(!info.isFile() || info.isSymLink() || info.size()<0 || info.size()>limit){
        error="Arquivo ausente, link ou tamanho excedido: "+path;return false;
    }
    const auto size=info.size();
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly)){error="Falha ao ler "+path;return false;}
    QCryptographicHash hash(QCryptographicHash::Sha256);
    QByteArray buffer;buffer.resize(256*1024);
    qint64 total=0;
    while(true){
        const auto n=file.read(buffer.data(),buffer.size());
        if(n<0 || n>size-total){error="Leitura incompleta ou alterada: "+path;return false;}
        if(n==0)break;
        hash.addData(QByteArrayView(buffer.constData(),n));total+=n;
    }
    if(file.error()!=QFile::NoError || total!=size){error="Leitura incompleta: "+path;return false;}
    if(QString::fromLatin1(hash.result().toHex())!=expected){
        error="Arquivo modificado fora do protocolo. Nao carregar: "+path;return false;
    }
    return true;
}
bool parseDocument(const QByteArray& bytes,QJsonObject& root,QString& error) {
    QJsonParseError parseError;
    const auto doc=QJsonDocument::fromJson(bytes,&parseError);
    if(parseError.error!=QJsonParseError::NoError || !doc.isObject()) {
        error="JSON invalido: "+parseError.errorString();return false;
    }
    root=doc.object();return true;
}
// Uma geracao publicada por este processo (ou carregada e validada) pode
// dispensar a reconstrucao de milhares de itens. A leitura e SHA-256 de
// TODOS os dias continuam obrigatorias: o cache nunca aceita corrupcao.
struct VerifiedManifest { QString base; QByteArray bytes; QMap<QString,QJsonObject> canonicalDays; };
thread_local VerifiedManifest verifiedManifest;
thread_local catarina::DayPreparationCache<QJsonObject> dayPreparationCache;
thread_local QString serializationBase;
bool verifyKnownDays(const QString& base,const QJsonObject& manifest,QString& error){
    const auto hashes=manifest.value("sha256").toObject();
    if(!CatarinaDailyRefs::valid(manifest)){error="Referencias diarias invalidas";return false;}
    struct DayCheck {QString date,path,expected,error;};
    std::vector<DayCheck> days;
    for(const auto& value:manifest.value("dates").toArray()){
        const auto date=value.toString();
        const auto generation=CatarinaDailyRefs::forDay(manifest,date);
        days.push_back({date,base+"/geracoes/"+generation+"/"+date+".json",hashes.value(date).toString(),{}});
    }
    const auto failed=catarina::firstFailedDay(days.size(),[&](std::size_t i){
        auto& day=days[i];
        return verifyDayDigest(day.path,day.expected,day.error);
    });
    if(failed!=days.size()){
        error=days[failed].error.isEmpty()?QString("Falha na verificacao do dia ")+days[failed].date:days[failed].error;
        return false;
    }
    return true;
}
// So marcar como previamente validada uma geracao produzida de entradas
// aceitas pelo mesmo contrato usado no load(). Qualquer caso excepcional
// cai na verificacao completa, como nas versoes anteriores.
bool validUtf8Id(const std::string& id){
    // IDs normally contain ASCII dates, UUIDs and codes; avoid a Qt round trip.
    return std::all_of(id.begin(),id.end(),[](unsigned char c){return c<128;}) || stdstr(qt(id))==id;
}
bool canRememberGenerated(const catarina::Timeline& timeline,
    const catarina::Timeline::SourceBaselines& baselines,const QByteArray& fingerprint,int days){
    if(days>366||fingerprint.size()>64)return false;
    for(const auto& b:timeline.blocks()){
        if(!validUtf8Id(b.id) || (b.type!=catarina::BlockType::Musical && b.type!=catarina::BlockType::Commercial))return false;
        for(const auto& item:b.items)
            if(!validUtf8Id(item.id)||item.durationSeconds<0||item.type<catarina::ItemType::Music||item.type>catarina::ItemType::Track)return false;
    }
    for(const auto& [id,signatures]:baselines){
        if(!validUtf8Id(id)||signatures.size()>10000)return false;
        for(const auto& h:signatures)
            if(h.size()!=16||!std::all_of(h.begin(),h.end(),[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');}))return false;
    }
    return true;
}
} // namespace

QJsonArray DailyRepository::legacyBlocks(const catarina::Timeline& timeline){
    QJsonArray blocks;
    for(const auto& block:timeline.blocks())blocks.append(serializeBlock(block));
    return blocks;
}

bool DailyRepository::commit(const QString& dataDirectory,
                             const catarina::Timeline& timeline,
                             const QSet<QString>& manualBlocks,
                             const QSet<QString>& sealedBlocks,
                             const catarina::Timeline::SourceBaselines& sourceBaselines,
                             bool syncManaged,
                             const QByteArray& sourceFingerprint,
                             const QString& expectedGeneration,
                             QString& committedGeneration,
                             QString& error, int lockTimeoutMs,QJsonArray* serializedBlocks,CommitTimings* timings,QList<QJsonArray>* serializedDays) {
    QElapsedTimer elapsed;elapsed.start();
    if(timings)*timings={};
    error.clear();
    committedGeneration.clear();
    const QString base=home(dataDirectory);
    if(!QDir().mkpath(base)) {error="Nao foi possivel criar a pasta diaria";return false;}
    // Bloqueio entre processos: Maker, Comercial e player nao devem publicar
    // duas geracoes sobre o mesmo manifesto ao mesmo tempo.
    QLockFile lock(base+"/write.lock");
    lock.setStaleLockTime(60000);
    if(!lock.tryLock(lockTimeoutMs)) {error="Programacao sendo salva por outro programa";return false;}

    if(serializedBlocks)*serializedBlocks=QJsonArray{};
    if(serializedDays)serializedDays->clear();
    std::string contractError;
    if(!catarina::daily::validate(timeline,contractError)) {
        error="Estrutura diaria invalida: "+QString::fromStdString(contractError);
        return false;
    }
    if(!canRememberGenerated(timeline,sourceBaselines,sourceFingerprint,0)){error="Estado diario fora do contrato";return false;}
    if(serializationBase!=base){dayPreparationCache.clear();serializationBase=base;}
    const auto& blocks=timeline.blocks();
    dayPreparationCache.begin(blocks,sourceBaselines);
    QMap<QString,QJsonObject> canonicalDays;
    int prepared=0,cached=0;
    std::vector<catarina::DayBlockMetadata> metadata;
    for(std::size_t first=0;first<blocks.size();){
        std::size_t last=first+1;
        while(last<blocks.size()&&blocks[last].date==blocks[first].date)++last;
        const auto date=qt(blocks[first].date);
        if(!validDate(date)){error="Data invalida na playlist: "+date;return false;}
        if(canonicalDays.size()>=366){error="Estado diario fora do contrato";return false;}
        const auto day=std::span<const catarina::Block>(blocks).subspan(first,last-first);
        metadata.clear();metadata.reserve(day.size());
        for(const auto& b:day){
            const auto id=qt(b.id);
            const auto source=sourceBaselines.find(b.id);
            metadata.push_back({manualBlocks.contains(id),sealedBlocks.contains(id),source==sourceBaselines.end()?nullptr:&source->second});
        }
        bool hit=false;
        const auto canonical=dayPreparationCache.get(day,metadata,[&]{
            QJsonArray items;QJsonObject sources;QStringList manual,sealed;
            for(std::size_t i=0;i<day.size();++i){
                const auto& b=day[i];const auto m=metadata[i];const auto id=qt(b.id);
                items.append(serializeBlock(b));
                if(m.manual)manual<<id;
                if(m.sealed)sealed<<id;
                if(m.source){QJsonArray signatures;for(const auto& value:*m.source)signatures.append(qt(value));sources.insert(id,signatures);}
            }
            manual.sort();sealed.sort();QJsonArray manualIds,sealedIds;
            for(const auto& id:manual)manualIds.append(id);
            for(const auto& id:sealed)sealedIds.append(id);
            return QJsonObject{{"date",date},{"blocks",items},{"manualBlocks",manualIds},{"sealedBlocks",sealedIds},{"sourceBaselines",sources}};
        },hit);
        if(hit)++cached;else ++prepared;
        canonicalDays.insert(date,canonical);
        if(serializedBlocks||serializedDays){
            const auto items=canonical.value("blocks").toArray();
            if(serializedDays)serializedDays->append(items);
            if(serializedBlocks)for(const auto& item:items)serializedBlocks->append(item);
        }
        first=last;
    }
    dayPreparationCache.end();
    const QString fingerprint=QString::fromLatin1(sourceFingerprint.toHex());
    if(timings){timings->daysPrepared=prepared;timings->daysCached=cached;}
    if(timings)timings->prepareMs=elapsed.elapsed();
    const QString manifestFile=base+"/manifest.json";
    QByteArray previousBytes;
    QJsonObject previous;
    if(QFileInfo::exists(manifestFile)) {
        if(!readLimited(manifestFile,1024*1024,previousBytes,error))return false;
        if(!parseDocument(previousBytes,previous,error) || !CatarinaDailyRefs::valid(previous)) {
            error="Manifesto existente invalido. Salvamento bloqueado para preservar o estado anterior.";
            return false;
        }
        // Nunca publicar uma geracao nova por cima de um manifesto cuja
        // geracao ativa esteja incompleta: o operador precisa reconciliar.
        QString verificationError;
        bool valid=false;
        if(verifiedManifest.base==base && verifiedManifest.bytes==previousBytes)
            valid=verifyKnownDays(base,previous,verificationError);
        else {
            DailyRepository::State verified;
            valid=DailyRepository::load(dataDirectory,verified,verificationError)==DailyRepository::Status::Loaded;
        }
        if(!valid){
            verifiedManifest={};
            error="Geracao anterior invalida. Salvamento bloqueado: "+verificationError;
            return false;
        }
        if(previous.value("generation").toString()!=expectedGeneration) {
            error="Conflito: outra instancia alterou o JSON diario. Recarregue antes de salvar.";
            return false;
        }
        if(verifiedManifest.canonicalDays==canonicalDays &&
           previous.value("syncManaged").toBool(false)==syncManaged &&
           previous.value("sourceFingerprint").toString()==fingerprint) {
            committedGeneration=expectedGeneration;
            if(timings){timings->verifyMs=elapsed.elapsed()-timings->prepareMs;timings->unchanged=true;timings->daysReused=int(canonicalDays.size());}
            return true;
        }
    } else if(!expectedGeneration.isEmpty()) {
        error="Conflito: manifesto oficial desapareceu. Nao recriar silenciosamente.";
        return false;
    }

    if(timings)timings->verifyMs=elapsed.elapsed()-timings->prepareMs;
    const QString generation=QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString generated=base+"/geracoes/"+generation;
    QJsonObject hashes,refs;
    QJsonArray dates;
    int written=0,reused=0;
    // A geracao do manifesto e a revisao da transacao. Cada dia imutavel
    // pode apontar para uma geracao anterior, validada acima. Dias schema 3
    // sao reescritos: o novo manifesto usa exclusivamente documentos schema 4.
    const auto previousHashes=previous.value("sha256").toObject();
    for(auto it=canonicalDays.cbegin();it!=canonicalDays.cend();++it) {
        const QString date=it.key();
        dates.append(date);
        const auto old=verifiedManifest.canonicalDays.constFind(date);
        if(previous.value("schema").toInt()>=4 && previousHashes.contains(date) &&
           old!=verifiedManifest.canonicalDays.cend() && old.value()==it.value()){
            refs[date]=CatarinaDailyRefs::forDay(previous,date);
            hashes[date]=previousHashes.value(date);
            ++reused;continue;
        }
        QJsonObject document=it.value();
        document.insert("schema",4);
        document.insert("generation",generation);
        const QByteArray bytes=QJsonDocument(document).toJson(QJsonDocument::Compact);
        if(bytes.size()>32*1024*1024) {error="Programacao do dia excede o limite: "+date;return false;}
        if(!written&&!QDir().mkpath(generated)){error="Falha ao preparar nova geracao";return false;}
        if(!atomicWrite(generated+"/"+date+".json",bytes,error))return false;
        hashes[date]=digest(bytes);refs[date]=generation;++written;
    }
    QJsonObject manifest{{"schema",5},{"generation",generation},
        {"dates",dates},{"sha256",hashes},{"dayGenerations",refs},
        {"syncManaged",syncManaged},{"sourceFingerprint",fingerprint},
        {"committedAtUtc",QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)}};
    manifest.insert("stateHash",CatarinaDailyRefs::stateHash(manifest));
    const QByteArray manifestBytes=QJsonDocument(manifest).toJson(QJsonDocument::Indented);
    // Conserva o ultimo manifesto legivel por versoes anteriores antes da primeira migracao.
    // Os dias antigos sao imutaveis e continuam no disco.
    if(!previousBytes.isEmpty() && previous.value("schema").toInt()<5 &&
       !QFileInfo::exists(base+"/manifest.pre_rev6143.json") &&
       !atomicWrite(base+"/manifest.pre_rev6143.json",previousBytes,error))return false;
    // Copia do ultimo manifesto ANTES do commit; geracoes anteriores nao
    // sao modificadas. Uma falha aqui cancela, nunca publica meia operacao.
    if(!previousBytes.isEmpty() &&
       !atomicWrite(base+"/manifest.anterior.json",previousBytes,error))return false;
    // Ponteiro oficial publicado por ULTIMO: ate aqui a versao anterior
    // permanece integral e identificavel, mesmo em queda de energia.
    if(!atomicWrite(manifestFile,manifestBytes,error))return false;
    committedGeneration=generation;
    if(timings){timings->writeMs=elapsed.elapsed()-timings->prepareMs-timings->verifyMs;timings->daysWritten=written;timings->daysReused=reused;}
    verifiedManifest={base,manifestBytes,std::move(canonicalDays)};
    return true;
}

DailyRepository::Status DailyRepository::load(const QString& dataDirectory,
                                               State& result,QString& error) {
    error.clear();
    const QString base=home(dataDirectory);
    const QString path=base+"/manifest.json";
    if(!QFileInfo::exists(path))return Status::Missing;
    QByteArray manifestBytes;
    if(!readLimited(path,1024*1024,manifestBytes,error))return Status::Invalid;
    QJsonObject manifest;
    if(!parseDocument(manifestBytes,manifest,error))return Status::Invalid;
    const QString generation=manifest.value("generation").toString();
    const auto dates=manifest.value("dates").toArray();
    const QJsonObject hashes=manifest.value("sha256").toObject();
    const int schema=manifest.value("schema").toInt();
    if(!CatarinaDailyRefs::valid(manifest)) {
        error="Manifesto diario incompleto ou estrutura invalida";return Status::Invalid;
    }
    State loaded;
    std::vector<catarina::Block> parsedBlocks;
    QString previousDate;
    for(const auto& dateVal:dates) {
        if(!dateVal.isString()) {error="Data nao textual no manifesto";return Status::Invalid;}
        const QString date=dateVal.toString();
        if(!validDate(date) || (!previousDate.isEmpty() && date<=previousDate)) {
            error="Datas invalidas ou fora de ordem no manifesto";return Status::Invalid;
        }
        previousDate=date;
        QByteArray bytes;
        const QString dayGeneration=CatarinaDailyRefs::forDay(manifest,date);
        if(!readLimited(base+"/geracoes/"+dayGeneration+"/"+date+".json",
                        32*1024*1024,bytes,error))return Status::Invalid;
        if(digest(bytes)!=hashes.value(date).toString()) {
            error="Arquivo de " +date+" foi modificado fora do protocolo. Nao carregar.";
            return Status::Invalid;
        }
        QJsonObject day;
        if(!parseDocument(bytes,day,error))return Status::Invalid;
        if(day.value("schema").toInt()!=(schema==5?4:schema) || day.value("date").toString()!=date ||
           day.value("generation").toString()!=dayGeneration || !day.value("blocks").isArray() ||
           !day.value("manualBlocks").isArray() || !day.value("sealedBlocks").isArray()) {
            error="Dia "+date+" com estrutura invalida";return Status::Invalid;
        }
        QSet<QString> dayIds;
        for(const auto& blockVal:day.value("blocks").toArray()) {
            if(!blockVal.isObject()) {error="Bloco nao e objeto";return Status::Invalid;}
            const QJsonObject obj=blockVal.toObject();
            catarina::Block block;
            block.id=stdstr(obj.value("id").toString());
            block.date=stdstr(obj.value("date").toString());
            block.minuteOfDay=obj.value("minute").toInt(-1);
            const int type=obj.value("type").toInt(-1);
            if(type<0 || type>1 || block.date!=stdstr(date) || !obj.value("items").isArray()) {
                error="Bloco fora da data ou tipo invalido: "+date;return Status::Invalid;
            }
            block.type=static_cast<catarina::BlockType>(type);
            block.label=stdstr(obj.value("label").toString());
            if(obj.contains("hardStart") && !obj.value("hardStart").isBool()) {
                error="Marcacao FIXO invalida: "+date;return Status::Invalid;
            }
            block.hardStart=obj.value("hardStart").toBool(false);
            block.flexibleStart=block.hardStart&&obj.value("flexibleStart").toBool(false);
            block.fixedWaitSeconds=std::clamp(obj.value("fixedWaitSeconds").toInt(-1),-1,3600);
            block.fixedOverride=obj.value("fixedOverride").toBool(false);
            for(const auto& itemVal:obj.value("items").toArray()) {
                if(!itemVal.isObject()) {error="Item invalido";return Status::Invalid;}
                const auto itemObj=itemVal.toObject();
                const int itemType=itemObj.value("type").toInt(-1);
                if(itemType<0 || itemType>static_cast<int>(catarina::ItemType::Track)) {
                    error="Tipo de item invalido";return Status::Invalid;
                }
                catarina::Item item;
                item.id=stdstr(itemObj.value("id").toString());
                item.code=stdstr(itemObj.value("code").toString());
                item.title=stdstr(itemObj.value("title").toString());
                item.path=stdstr(itemObj.value("path").toString());
                item.type=static_cast<catarina::ItemType>(itemType);
                item.durationSeconds=itemObj.value("duration").toInt(-1);
                block.items.push_back(std::move(item));
            }
            dayIds.insert(qt(block.id));
            parsedBlocks.push_back(std::move(block));
        }
        // Schema 4 inclui fotografia compacta de cada comando vindo do
        // TXT. Sem ela nao se decide quem editou primeiro (operador/fonte).
        if(schema>=4) {
            if(!day.value("sourceBaselines").isObject()) {
                error="Assinaturas TXT ausentes: "+date;return Status::Invalid;
            }
            const auto sources=day.value("sourceBaselines").toObject();
            for(auto it=sources.begin();it!=sources.end();++it) {
                if(!dayIds.contains(it.key()) || !it.value().isArray()) {
                    error="Fonte TXT aponta bloco inexistente";return Status::Invalid;
                }
                const auto hashes=it.value().toArray();
                if(hashes.size()>10000) {error="Excesso de assinaturas TXT";return Status::Invalid;}
                std::vector<std::string> values;
                for(const auto& h:hashes) {
                    const QString txt=h.toString();
                    if(!h.isString() || txt.size()!=16 ||
                       !std::all_of(txt.cbegin(),txt.cend(),[](QChar c){
                           return (c>='0' && c<='9') || (c>='a' && c<='f');})) {
                        error="Assinatura TXT invalida em "+date;return Status::Invalid;
                    }
                    values.push_back(stdstr(txt));
                }
                loaded.sourceBaselines.emplace(stdstr(it.key()),std::move(values));
            }
        }
        for(const auto& key:{QStringLiteral("manualBlocks"),QStringLiteral("sealedBlocks")}) {
            for(const auto& idValue:day.value(key).toArray()) {
                if(!idValue.isString() || !dayIds.contains(idValue.toString())) {
                    error="Protecao aponta bloco inexistente em "+date;
                    return Status::Invalid;
                }
                if(key=="manualBlocks")loaded.manualBlocks.insert(idValue.toString());
                else loaded.sealedBlocks.insert(idValue.toString());
            }
        }
    }
    if(!loaded.timeline.loadEmptySnapshot(std::move(parsedBlocks))) {
        error="ID duplicado, bloco ou item invalido na programacao diaria";return Status::Invalid;
    }
    const QString fingerprint=manifest.value("sourceFingerprint").toString();
    if(fingerprint.size()>128 || fingerprint.size()%2!=0 ||
       !std::all_of(fingerprint.cbegin(),fingerprint.cend(),[](QChar c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');})) {
        error="Assinatura de fonte invalida";return Status::Invalid;
    }
    loaded.sourceFingerprint=QByteArray::fromHex(fingerprint.toLatin1());
    loaded.syncManaged=manifest.value("syncManaged").toBool(false);
    // A assinatura do estado abrange TODOS os blocos, ausencias, protecoes
    // e as opcoes de sincronizacao, nao apenas o conteudo individual dos dias.
    QMap<QString,QJsonArray> reconstructed;
    QMap<QString,QSet<QString>> foundIds;
    for(const auto& block:loaded.timeline.blocks()) {
        const QString date=qt(block.date);
        reconstructed[date].append(serializeBlock(block));
        foundIds[date].insert(qt(block.id));
    }
    SourceIndex loadedSourceIndex;loadedSourceIndex.reserve(qsizetype(loaded.sourceBaselines.size()));
    for(const auto& [id,signatures]:loaded.sourceBaselines)loadedSourceIndex.insert(qt(id),&signatures);
    QJsonArray canonicalDays;
    QMap<QString,QJsonObject> cacheDays;
    for(auto it=reconstructed.cbegin();it!=reconstructed.cend();++it) {
        QJsonObject canonical{{"date",it.key()},{"blocks",it.value()},
            {"manualBlocks",idsInDay(loaded.manualBlocks,foundIds[it.key()])},
            {"sealedBlocks",idsInDay(loaded.sealedBlocks,foundIds[it.key()])}};
        if(schema>=4)
            canonical.insert("sourceBaselines",sourcesInDay(loadedSourceIndex,foundIds[it.key()]));
        if(schema<5)canonicalDays.append(canonical);
        cacheDays.insert(it.key(),canonical);
    }
    const QJsonObject state{{"days",canonicalDays},{"syncManaged",loaded.syncManaged},
        {"sourceFingerprint",fingerprint}};
    const QString reconstructedHash=schema==5?CatarinaDailyRefs::stateHash(manifest):digest(QJsonDocument(state).toJson(QJsonDocument::Compact));
    if(reconstructedHash!=manifest.value("stateHash").toString()) {
        error="Assinatura geral da programacao nao confere: nao carregar estado parcial";
        return Status::Invalid;
    }
    loaded.generation=generation;
    result=std::move(loaded);
    verifiedManifest={base,manifestBytes,std::move(cacheDays)};
    return Status::Loaded;
}
