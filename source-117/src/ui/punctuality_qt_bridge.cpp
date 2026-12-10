#include "punctuality_qt_bridge.hpp"
#include <QDate>
#include <QDir>
#include <QTimeZone>
#include <algorithm>

namespace catarina::punctuality {
namespace {
int normalizedHorizon(int h){return h==12||h==24||h==48||h==72?h:24;}
// QSettings key must not embed arbitrary path separators supplied as program ID.
QString keyId(const QString& uid){
    return QString::fromLatin1(uid.toUtf8().toHex());
}
}
int QtBridge::readHorizon(const QSettings& s){
    return normalizedHorizon(s.value("pontualidade/horizonte_horas",24).toInt());
}
void QtBridge::writeHorizon(QSettings& s,int hours){
    s.setValue("pontualidade/horizonte_horas",normalizedHorizon(hours));
}
std::vector<ProgramSchedule> QtBridge::applyPreferences(
        const std::vector<ProgramSchedule>& registered,const QSettings& s){
    Q_UNUSED(s);
    // A configuração oficial é radio_programas/lista_json, que já contém
    // monitoramento, tolerância e vinheta. Não sobrescrever com preferências
    // antigas salvas no painel de Pontualidade.
    return registered;
}
void QtBridge::setMonitoring(QSettings& s,const QString& programId,bool enabled,int toleranceMinutes){
    const QString root="pontualidade/programas/"+keyId(programId)+"/";
    s.setValue(root+"monitorar",enabled);
    s.setValue(root+"tolerancia_min",std::clamp(toleranceMinutes,0,120));
}
void QtBridge::setOpeningAudio(QSettings& s,const QString& programId,const QString& fullPath){
    const QString key="pontualidade/programas/"+keyId(programId)+"/abertura_audio";
    const QString normalized=QDir::cleanPath(fullPath.trimmed());
    if(fullPath.trimmed().isEmpty())s.remove(key);
    else s.setValue(key,normalized);
}
QString QtBridge::markerKey(const QString& programId,const QString& date){
    return "pontualidade/marcos/"+keyId(programId)+"/"+date;
}
void QtBridge::setExplicitMarker(QSettings& s,const QString& programId,
                                const QString& date,const QString& itemId){
    if(itemId.trimmed().isEmpty())s.remove(markerKey(programId,date));
    else s.setValue(markerKey(programId,date),itemId);
}
std::vector<ProgramOccurrence> QtBridge::occurrences(
        const std::vector<ProgramSchedule>& programs,const QDateTime& now,int hours){
    std::vector<ProgramOccurrence> out;
    const auto horizon=now.addSecs(normalizedHorizon(hours)*3600);
    // look behind up to two hours for a late program that has not started yet
    // (the core only chooses it if its marker remains in the FUTURE playlist).
    const auto earliest=now.addSecs(-7200);
    for(int day=-1;day<=4;day++){
        const auto date=now.date().addDays(day);
        const int weekday=date.dayOfWeek()-1; // Monday = 0
        for(const auto& program:programs){
            if(!program.monitored||program.id.trimmed().isEmpty()||
               !program.startTime.isValid()|| !(program.weekdaysMask & (1<<weekday)))continue;
            const auto target=QDateTime(date,program.startTime,now.timeZone());
            if(!target.isValid()||target<earliest||target>horizon)continue;
            ProgramOccurrence o;
            o.programId=program.id.toStdString();o.programName=program.name.toStdString();
            o.localDate=date.toString("yyyy-MM-dd").toStdString();
            o.startMinute=program.startTime.hour()*60+program.startTime.minute();
            o.scheduledUnixMs=target.toMSecsSinceEpoch();
            o.toleranceMinutes=program.toleranceMinutes;
            o.monitored=true;
            // Persistencia POR DIA: IDs de ocorrencia mudam ao regenerar
            // a GRADE; um marco apagado nunca pode ser associado a outra faixa.
            const QString key=markerKey(program.id,date.toString("yyyy-MM-dd"));
            o.explicitItemId=QSettings().value(key,program.explicitItemId).toString().toStdString();
            o.openingAudioPath=program.openingAudioPath.toStdString();
            out.push_back(std::move(o));
        }
    }
    std::sort(out.begin(),out.end(),[](const auto& a,const auto& b){
        return a.scheduledUnixMs<b.scheduledUnixMs;
    });
    return out;
}
Dashboard QtBridge::fromLiveTimeline(const Timeline& timeline,
        const QDateTime& now,int horizonHours,
        const std::vector<ProgramSchedule>& registeredPrograms,
        std::optional<std::int64_t> currentRemainingMs,
        const std::unordered_map<std::string,std::int64_t>& durationsMs,
        const std::unordered_map<std::string,std::int64_t>& outgoingLeadMs,
        std::optional<std::int64_t> nextCueInMs,bool arSuspended){
    const auto scheduled=occurrences(applyPreferences(registeredPrograms,QSettings()),now,horizonHours);
    long_forecast::FixedClock clock;
    clock.localDate=now.date().toString("yyyy-MM-dd").toStdString();
    clock.millisOfDay=now.time().msecsSinceStartOfDay();
    clock.defaultWaitSeconds=QSettings().value("fixed/waitSeconds",120).toInt();
    clock.overridesStops=QSettings().value("fixed/programmedPause",true).toBool();
    auto input=long_forecast::fromTimeline(timeline,now.toMSecsSinceEpoch(),currentRemainingMs,
                                          durationsMs,outgoingLeadMs,{},nextCueInMs,arSuspended,clock);
    long_forecast::Config config;
    config.horizonHours=normalizedHorizon(horizonHours);
    return calculate(timeline,std::move(input),scheduled,config);
}
}
