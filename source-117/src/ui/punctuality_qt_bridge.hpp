#pragma once
// Camada Qt SOMENTE LEITURA. Sem dependencias do motor de audio/AR.
#include "program_punctuality.hpp"
#include "forecast_timeline_adapter.hpp"
#include <QDateTime>
#include <QTime>
#include <QString>
#include <QSettings>
#include <vector>
#include <unordered_map>

namespace catarina::punctuality {
struct ProgramSchedule {
    QString id;
    QString name;
    QTime startTime;
    // bit 0 = segunda-feira, ... bit 6 = domingo; 0x7f = todos os dias.
    int weekdaysMask=0x7f;
    bool monitored=true;
    int toleranceMinutes=2;
    // Opcional, apontando para uma ocorrencia na Playlist atual (nao codigo).
    QString explicitItemId;
    QString openingAudioPath; // arquivo completo de abertura padrao deste programa
};
class QtBridge final {
public:
    static int readHorizon(const QSettings& s);
    static void writeHorizon(QSettings& s,int hours);
    static std::vector<ProgramSchedule> applyPreferences(
        const std::vector<ProgramSchedule>& registeredPrograms,const QSettings& s);
    static void setMonitoring(QSettings& s,const QString& programId,bool enabled,int toleranceMinutes);
    static void setOpeningAudio(QSettings& s,const QString& programId,const QString& fullPath);
    static QString markerKey(const QString& programId,const QString& date);
    static void setExplicitMarker(QSettings& s,const QString& programId,
                                  const QString& date,const QString& itemId);
    static std::vector<ProgramOccurrence> occurrences(
        const std::vector<ProgramSchedule>& programs,const QDateTime& now,int hours);
    static Dashboard fromLiveTimeline(const Timeline& timeline,
        const QDateTime& now,int horizonHours,
        const std::vector<ProgramSchedule>& registeredPrograms,
        std::optional<std::int64_t> currentRemainingMs,
        const std::unordered_map<std::string,std::int64_t>& durationsMs,
        const std::unordered_map<std::string,std::int64_t>& outgoingLeadMs,
        std::optional<std::int64_t> nextCueInMs={},bool arSuspended=false);
};
} // namespace catarina::punctuality
