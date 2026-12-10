#include "studioweather.hpp"
#include "weather_prompt.hpp"
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QPointer>
#include <QSettings>
#include <QUrl>
#include <QUrlQuery>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QDateTime>
#include <QTimeZone>
#include <QString>
#include <cmath>
#include <limits>
#include <algorithm>
#ifdef Q_OS_WIN
#include <windows.h>
#include <wincred.h>
#endif

StudioWeather::StudioWeather(QObject* parent):QObject(parent){
    manager_=new QNetworkAccessManager(this);
    refreshTimer_=new QTimer(this);
    // Verificar o cache periodicamente; a consulta respeita o intervalo da Meteored.
    refreshTimer_->setInterval(60*1000);
    connect(refreshTimer_,&QTimer::timeout,this,[this]{refresh();});
    refreshTimer_->start();
}
bool StudioWeather::hasLastReading() const {
    const QSettings s;
    const auto age=CatarinaWeatherPrompt::receivedTime.secsTo(QDateTime::currentDateTimeUtc());
    return s.value("studio/tempo_online",false).toBool()&&s.value("studio/meteored_terms",false).toBool()&&
        readingHash_==s.value("studio/meteored_hash").toString().trimmed()&&
        std::isfinite(temperature_)&&forecastTimeUtc_.isValid()&&CatarinaWeatherPrompt::receivedTime.isValid()&&age>=0&&(age<=6*3600||
        (cachedHash_==readingHash_&&cachedHourlyUntil_.isValid()&&QDateTime::currentDateTimeUtc()<=cachedHourlyUntil_));
}
bool StudioWeather::hasDisplayForecast() const {
    if(!hasLastReading()||!hasReading())return false;
    const auto now=QDateTime::currentDateTimeUtc();
    // A mesma resposta horaria pode abranger varias horas. Usar somente
    // o horario atual e a validade informada pelo provedor, sem fingir nova consulta.
    return !CatarinaWeatherPrompt::snapshot().isEmpty()||
        (cachedHash_==readingHash_&&cachedHourlyUntil_.isValid()&&now<=cachedHourlyUntil_&&
         now<=forecastTimeUtc_&&now.secsTo(forecastTimeUtc_)<=7200);
}
QJsonObject StudioWeather::displayValues() const {
    return hasDisplayForecast()?CatarinaWeatherPrompt::values:QJsonObject{};
}
bool StudioWeather::displayFromOlderCache() const {
    return hasDisplayForecast()&&CatarinaWeatherPrompt::snapshot().isEmpty();
}
void StudioWeather::report(const QString& status){
    status_=status;
    if(onUpdate)onUpdate(hasLastReading()?QString::number(temperature_,'f',0)+"°C":QString(),status);
}
void StudioWeather::resetReading(){
    readingHash_.clear();
    CatarinaWeatherPrompt::values={};
    CatarinaWeatherPrompt::meteoredHash.clear();
    CatarinaWeatherPrompt::forecastTime=QDateTime();
    CatarinaWeatherPrompt::receivedTime=QDateTime();
    temperature_=std::numeric_limits<double>::quiet_NaN();
    condition_.clear();symbolCode_.clear();details_.clear();forecastTimeUtc_=QDateTime();
}
QByteArray StudioWeather::meteoredKey(){
#ifdef Q_OS_WIN
    PCREDENTIALW c=nullptr;
    if(CredReadW(L"CATARINA_METEORED_API",CRED_TYPE_GENERIC,0,&c)&&c){
        QByteArray key(reinterpret_cast<const char*>(c->CredentialBlob),int(c->CredentialBlobSize));
        CredFree(c);return key.trimmed();
    }
#endif
    return {};
}
bool StudioWeather::saveMeteoredKey(const QByteArray& value){
#ifdef Q_OS_WIN
    auto key=value.trimmed();
    if(key.isEmpty()||key.contains('\n')||key.contains('\r')||key.contains('\0'))return false;
    CREDENTIALW c{};c.Type=CRED_TYPE_GENERIC;c.TargetName=const_cast<wchar_t*>(L"CATARINA_METEORED_API");
    c.CredentialBlobSize=DWORD(key.size());c.CredentialBlob=reinterpret_cast<LPBYTE>(key.data());
    c.Persist=CRED_PERSIST_LOCAL_MACHINE;c.UserName=const_cast<wchar_t*>(L"CatarinaFM");
    return CredWriteW(&c,0)&&meteoredKey()==key;
#else
    Q_UNUSED(value);return false;
#endif
}
namespace {
QDateTime apiTime(QJsonValue value){
    const auto n=value.toVariant().toLongLong();
    if(n<=0)return {};
    return n>100000000000LL?QDateTime::fromMSecsSinceEpoch(n,Qt::UTC):QDateTime::fromSecsSinceEpoch(n,Qt::UTC);
}
QString numeric(QJsonValue v,const QString& unit,int precision=0){
    return v.isDouble()&&std::isfinite(v.toDouble())?QString::number(v.toDouble(),'f',precision)+unit:QString();
}
void field(QJsonObject& out,const QString& k,QJsonValue v,const QString& unit,int precision=0){
    const auto text=numeric(v,unit,precision);if(!text.isEmpty())out[k]=text;
}
QString daySummary(const QJsonObject& d){
    if(d.isEmpty())return {};
    const auto t=d.value("temperature").toObject(),p=d.value("precipitation").toObject();
    QStringList parts;
    if(t.value("min").isDouble())parts<<"mínima "+numeric(t.value("min")," graus Celsius");
    if(t.value("max").isDouble())parts<<"máxima "+numeric(t.value("max")," graus Celsius");
    if(p.value("probability").isDouble())parts<<"chance de chuva "+numeric(p.value("probability")," por cento");
    return parts.join("; ");
}
}
void StudioWeather::searchLocations(const QString& text, QObject* context,
                                    std::function<void(const QJsonArray&,const QString&)> done){
    const auto query=text.trimmed();
    const auto key=meteoredKey();
    if(query.isEmpty()){done({},"Digite o nome da cidade.");return;}
    if(key.isEmpty()){done({},"Cadastre a chave da API Meteored primeiro.");return;}
    if(!QSettings().value("studio/meteored_terms",false).toBool()){
        done({},"Confirme os termos de uso da Meteored antes da pesquisa.");return;
    }
    if(searchPending_){done({},"Já existe uma pesquisa em andamento.");return;}
    if(rateLimitUntil_.isValid()&&QDateTime::currentDateTimeUtc()<rateLimitUntil_){
        done({},"Limite de consultas atingido. Tente novamente após "+rateLimitUntil_.toLocalTime().toString("dd/MM HH:mm")+".");return;
    }
    const QUrl url=QUrl::fromEncoded(QByteArray("https://api.meteored.com/api/location/v1/search/txt/")+QUrl::toPercentEncoding(query));
    QNetworkRequest req(url);
    req.setRawHeader("x-api-key",key);req.setRawHeader("Accept","application/json");
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
    req.setTransferTimeout(12000);
    searchPending_=true;
    auto* reply=manager_->get(req);
    const QPointer<QObject> guard(context);
    connect(reply,&QNetworkReply::finished,this,[this,reply,guard,done,key]{
        searchPending_=false;
        const int status=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const auto error=reply->error();
        const int retry=reply->rawHeader("Retry-After").toInt();
        QJsonParseError parseError;
        const auto root=QJsonDocument::fromJson(reply->readAll(),&parseError).object();
        reply->deleteLater();
        if(status==429)rateLimitUntil_=QDateTime::currentDateTimeUtc().addSecs(qMax(3600,retry));
        if(!guard)return;
        if(key!=meteoredKey()||!QSettings().value("studio/meteored_terms",false).toBool()){
            done({},"Chave ou autorização alterada. Pesquise novamente.");return;
        }
        if(status==401||status==403){done({},"Acesso negado pela Meteored. Confira a chave e o plano.");return;}
        if(status==429){done({},"Limite de consultas atingido. Aguarde antes de tentar novamente.");return;}
        if(error!=QNetworkReply::NoError||status!=200){
            done({},status?QString("Pesquisa não concluída (HTTP %1).").arg(status):QString("Falha de conexão com a Meteored. Confira a internet."));return;
        }
        const auto locations=root.value("data").toObject().value("locations");
        if(parseError.error!=QJsonParseError::NoError||!root.value("ok").toBool()||!locations.isArray()){
            done({},"Resposta de localização inválida da Meteored.");return;
        }
        done(locations.toArray(),{});
    });
}
void StudioWeather::locationChanged(){
    resetReading();cachedHourly_={};cachedDaily_={};cachedHash_.clear();cachedReceived_={};cachedHourlyUntil_={};dailyNext_={};dailyRequestHash_.clear();
    report("Meteored: localização alterada. Aguardando previsão.");
    refresh(true);
}
void StudioWeather::refresh(bool force){
    Q_UNUSED(force);
    const QSettings s;
    if(!s.value("studio/tempo_online",false).toBool()){
        resetReading();cachedHourly_={};cachedDaily_={};cachedHash_.clear();report("Consulta Meteored desativada.");return;
    }
    if(!s.value("studio/meteored_terms",false).toBool()){
        resetReading();cachedHourly_={};cachedDaily_={};cachedHash_.clear();report("Meteored: confirme os termos de uso em Ajustes.");return;
    }
    if(pending_)return;
    refreshMeteored();
}
void StudioWeather::refreshMeteored(){
    const QSettings s;const auto hash=s.value("studio/meteored_hash").toString().trimmed();
    const auto key=meteoredKey();const auto now=QDateTime::currentDateTimeUtc();
    if(hash.isEmpty()||key.isEmpty()){
        resetReading();cachedHourly_={};cachedDaily_={};cachedHash_.clear();report("Meteored: cadastre a chave e selecione uma cidade em Ajustes.");return;
    }
    if(readingHash_!=hash)resetReading();
    // Reutilizar a resposta horaria enquanto fresca; a passagem de uma hora
    // para outra nao exige nova chamada a API nem reinicia a idade dos dados.
    if(cachedHash_==hash&&cachedReceived_.isValid()&&cachedReceived_.secsTo(now)>=0&&
       (cachedReceived_.secsTo(now)<=7200||(cachedHourlyUntil_.isValid()&&now<=cachedHourlyUntil_))&&
       (!forecastTimeUtc_.isValid()||now>forecastTimeUtc_))
        applyForecast(cachedHourly_,dailyNext_.isValid()&&now<=dailyNext_?cachedDaily_:QJsonObject{},hash,cachedReceived_);
    if(rateLimitUntil_.isValid()&&now<rateLimitUntil_){
        report("Meteored: limite de consultas (HTTP 429). Nova tentativa após "+rateLimitUntil_.toLocalTime().toString("dd/MM HH:mm"));
        return;
    }
    if(meteoredNext_.isValid()&&now<meteoredNext_&&hash==meteoredRequestHash_){
        // Nao apagar uma leitura so porque a API ainda esta em cooldown.
        // O painel marca o dado vencido; o TTS continua usando snapshot estrito.
        report(status_.isEmpty()?QStringLiteral("Meteored: aguardando nova consulta"):status_);
        return;
    }
    meteoredRequestHash_=hash;meteoredNext_=now.addSecs(std::clamp(s.value("studio/meteored_minutes",60).toInt(),60,1440)*60);
    pending_=true;
    report("Meteored: consulta em andamento");
    // Both endpoints share one cycle. No credentials in URLs or logs.
    auto get=[this,key,hash](const QString& kind){
        QUrl url(QString("https://api.meteored.com/api/forecast/v2/%1/%2").arg(kind,QString::fromLatin1(QUrl::toPercentEncoding(hash))));
        QNetworkRequest req(url);req.setRawHeader("x-api-key",key);req.setRawHeader("Accept","application/json");
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
        req.setTransferTimeout(12000);return manager_->get(req);
    };
    auto* hourly=get("hourly");
    connect(hourly,&QNetworkReply::finished,this,[this,hourly,get,hash,key]{
        const auto status=hourly->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const auto h=QJsonDocument::fromJson(hourly->readAll()).object();
        const bool good=hourly->error()==QNetworkReply::NoError&&status==200&&h.value("ok").toBool();
        const int retry=hourly->rawHeader("Retry-After").toInt();hourly->deleteLater();
        if(status==429)rateLimitUntil_=QDateTime::currentDateTimeUtc().addSecs(qMax(3600,retry));
        const QSettings settings;
        if(!settings.value("studio/tempo_online",false).toBool()||!settings.value("studio/meteored_terms",false).toBool()||hash!=settings.value("studio/meteored_hash").toString().trimmed()||key!=meteoredKey()){
            pending_=false;refresh();return;
        }
        if(!good){pending_=false;
            const QString why=status==401||status==403?QStringLiteral("acesso negado; confira chave e plano"):
                status==429?QStringLiteral("limite de consultas"):status==0?QStringLiteral("conexão/timeout/SSL"):
                QStringLiteral("resposta indisponível ou inválida");
            report(QString("Meteored: %1 (HTTP %2). Próxima consulta após %3").arg(why).arg(status)
                .arg((rateLimitUntil_>meteoredNext_?rateLimitUntil_:meteoredNext_).toLocalTime().toString("dd/MM HH:mm")));return;}
        const auto now=QDateTime::currentDateTimeUtc();
        if(dailyRequestHash_==hash&&dailyNext_.isValid()&&now<dailyNext_){
            // Respeita a validade/intervalo diario sem impedir renovar a hora.
            finishForecast(h,cachedHash_==hash?cachedDaily_:QJsonObject{},hash,
                cachedHash_==hash&&!cachedDaily_.isEmpty(),0);
            return;
        }
        dailyRequestHash_=hash;
        dailyNext_=now.addSecs(std::clamp(settings.value("studio/meteored_minutes",60).toInt(),60,1440)*60);
        auto* daily=get("daily");
        connect(daily,&QNetworkReply::finished,this,[this,daily,h,hash,key]{
            const auto status=daily->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const auto d=QJsonDocument::fromJson(daily->readAll()).object();
            const bool dailyOk=daily->error()==QNetworkReply::NoError&&status==200&&d.value("ok").toBool();
            const int retry=daily->rawHeader("Retry-After").toInt();daily->deleteLater();pending_=false;
            if(status==429)rateLimitUntil_=QDateTime::currentDateTimeUtc().addSecs(qMax(3600,retry));
            QSettings s;
            if(!s.value("studio/tempo_online",false).toBool()||!s.value("studio/meteored_terms",false).toBool()||hash!=s.value("studio/meteored_hash").toString().trimmed()||key!=meteoredKey()){refresh();return;}
            if(dailyOk){const auto expiry=apiTime(d.value("expiracion"));if(expiry.isValid()&&expiry>dailyNext_)dailyNext_=expiry;}
            finishForecast(h,dailyOk?d:QJsonObject{},hash,dailyOk,status);
        });
    });
}

void StudioWeather::finishForecast(const QJsonObject& h,const QJsonObject& d,const QString& hash,bool dailyOk,int dailyStatus){
    pending_=false;
    const auto now=QDateTime::currentDateTimeUtc();
    if(!applyForecast(h,d,hash,now)){
        report("Meteored: resposta sem previsão válida para a hora/cidade atual.");return;
    }
    cachedHourly_=h;cachedDaily_=d;cachedHash_=hash;cachedReceived_=now;
    cachedHourlyUntil_=apiTime(h.value("expiracion"));
    if(cachedHourlyUntil_.isValid()&&cachedHourlyUntil_>meteoredNext_)meteoredNext_=cachedHourlyUntil_;
    report(dailyOk?QStringLiteral("Meteored: consulta concluída"):
        QString("Meteored: horário atualizado; previsão diária indisponível (HTTP %1)").arg(dailyStatus));
}
bool StudioWeather::applyForecast(const QJsonObject& h,const QJsonObject& d,const QString& hash,const QDateTime& received){
    const QSettings s;
    const auto now=QDateTime::currentDateTimeUtc();const auto data=h.value("data").toObject();
    if(data.value("hash").toString()!=hash){return false;}
    QJsonObject hour;QDateTime end; qint64 nearest=std::numeric_limits<qint64>::max();
    for(const auto item:data.value("hours").toArray()){
        const auto row=item.toObject();const auto time=apiTime(row.value("end"));if(!time.isValid())continue;
        const auto delta=now.secsTo(time);if(delta>=0&&delta<nearest){nearest=delta;hour=row;end=time;}
    }
    const auto t=hour.value("temperature").toObject();
    if(nearest>7200||!t.value("value").isDouble()||!std::isfinite(t.value("value").toDouble())){
        return false;
    }
    resetReading();readingHash_=hash;temperature_=t.value("value").toDouble();forecastTimeUtc_=end;
    QJsonObject v{{"FONTE_TEMPO","Meteored"},{"HORARIO_PREVISAO",end.toLocalTime().toString("dd/MM/yyyy HH:mm")}};
    if(!data.value("name").toString().trimmed().isEmpty())v["CIDADE_PREVISAO"]=data.value("name").toString().trimmed();
    field(v,"TEMPERATURA",t.value("value")," graus Celsius (estimativa meteorológica)");
    field(v,"SENSACAO_TERMICA",t.value("feels_like")," graus Celsius");
    field(v,"UMIDADE",hour.value("humidity")," por cento");field(v,"NEBULOSIDADE",hour.value("clouds")," por cento");
    field(v,"PRESSAO",hour.value("pressure")," milibares");
    const auto precip=hour.value("precipitation").toObject(),wind=hour.value("wind").toObject();
    field(v,"CHANCE_CHUVA",precip.value("probability")," por cento");
    // Wind and rain units require confirmation. Publish only when explicitly configured.
    const auto windUnit=s.value("studio/meteored_wind_unit").toString();
    if(!windUnit.isEmpty()){field(v,"VENTO",wind.value("speed")," "+windUnit,1);field(v,"RAJADAS",wind.value("gust")," "+windUnit,1);}
    if(wind.value("direction").isString())v["DIRECAO_VENTO"]=wind.value("direction");
    QJsonObject today,tomorrow;
    if(d.value("data").toObject().value("hash").toString()==hash){const auto dd=d.value("data").toObject();auto days=dd.value("days").toArray();if(days.isEmpty()&&dd.contains("temperature"))days.append(dd);
        for(const auto item:days){const auto row=item.toObject();const auto date=apiTime(row.value("start")).toLocalTime().date();
            if(date==now.toLocalTime().date())today=row;else if(date==now.toLocalTime().date().addDays(1))tomorrow=row;}
    }
    const auto dt=today.value("temperature").toObject(),dp=today.value("precipitation").toObject();
    field(v,"TEMPERATURA_MINIMA",dt.value("min")," graus Celsius");field(v,"TEMPERATURA_MAXIMA",dt.value("max")," graus Celsius");
    field(v,"CHANCE_CHUVA_HOJE",dp.value("probability")," por cento");
    const auto rainUnit=s.value("studio/meteored_rain_unit").toString();if(!rainUnit.isEmpty())field(v,"VOLUME_CHUVA",dp.value("rain")," "+rainUnit,1);
    field(v,"INDICE_UV",today.value("uv_index_max"),"",1);
    const auto sun=today.value("sun").toObject(),moon=today.value("moon").toObject();
    for(const auto& pair:{qMakePair(QString("NASCER_SOL"),QString("in")),qMakePair(QString("POR_SOL"),QString("out"))}){
        auto time=apiTime(sun.value(pair.second));if(time.isValid())v[pair.first]=time.toLocalTime().toString("HH:mm");}
    field(v,"ILUMINACAO_LUA",moon.value("illumination")," por cento");
    if(!today.isEmpty())v["PREVISAO_HOJE"]=daySummary(today);if(!tomorrow.isEmpty())v["PREVISAO_AMANHA"]=daySummary(tomorrow);
    // Symbol dictionary not supplied: never invent a weather condition or moon phase.
    condition_=t.value("feels_like").isDouble()?QString("Sensação %1").arg(numeric(t.value("feels_like"),"°C")):QString("Previsão horária");
    if(dp.value("probability").isDouble())condition_+=QString(" | Chuva %1").arg(numeric(dp.value("probability"),"%"));
    if(dt.value("min").isDouble()&&dt.value("max").isDouble())condition_+=QString("\nMín %1 / Máx %2").arg(numeric(dt.value("min"),"°C"),numeric(dt.value("max"),"°C"));
    QStringList detail;for(auto it=v.constBegin();it!=v.constEnd();++it)detail<<it.key()+": "+it.value().toString();details_=detail.join("\n");
    CatarinaWeatherPrompt::values=v;CatarinaWeatherPrompt::meteoredHash=hash;
    CatarinaWeatherPrompt::forecastTime=end;CatarinaWeatherPrompt::receivedTime=received;
    return true;
}
