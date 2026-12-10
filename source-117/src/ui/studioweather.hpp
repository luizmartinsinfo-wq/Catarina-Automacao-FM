#pragma once
#include <QObject>
#include <QString>
#include <QByteArray>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <functional>
#include <limits>
#include <cmath>

class QNetworkAccessManager;
class QTimer;

// R21L: previsao meteorologica para cidade configurada; nao mede estacao local.
// Meteored: requer opt-in dos termos e respeita o intervalo de consultas.
class StudioWeather final : public QObject {
public:
    explicit StudioWeather(QObject* parent=nullptr);
    std::function<void(const QString&,const QString&)> onUpdate;
    void refresh(bool force=false);
    void searchLocations(const QString& text, QObject* context,
                         std::function<void(const QJsonArray&,const QString&)> done);
    void locationChanged();
    static bool saveMeteoredKey(const QByteArray& key);
    static QByteArray meteoredKey();
    bool hasReading() const { return std::isfinite(temperature_) && forecastTimeUtc_.isValid() && qAbs(forecastTimeUtc_.secsTo(QDateTime::currentDateTimeUtc()))<=3*3600; }
    bool hasLastReading() const;
    bool hasDisplayForecast() const;
    QJsonObject displayValues() const;
    bool displayFromOlderCache() const;
    QString status() const {return status_;}
    double celsius() const { return temperature_; }
    QString condition() const { return condition_; }
    QString symbolCode() const { return symbolCode_; }
    QDateTime forecastTimeUtc() const { return forecastTimeUtc_; }
    QString weatherDetails() const { return details_; }
private:
    void resetReading();
    void refreshMeteored();
    bool applyForecast(const QJsonObject& h,const QJsonObject& d,const QString& hash,const QDateTime& received);
    void report(const QString& status);
    void finishForecast(const QJsonObject& hourly,const QJsonObject& daily,const QString& hash,
                        bool dailyOk,int dailyStatus);
    QDateTime cachedHourlyUntil_,dailyNext_;
    QString dailyRequestHash_;
    QJsonObject cachedHourly_,cachedDaily_;
    QDateTime cachedReceived_;
    QString status_,cachedHash_,readingHash_;
    QDateTime meteoredNext_, rateLimitUntil_;
    bool searchPending_=false;
    QString meteoredRequestHash_;
    QNetworkAccessManager* manager_=nullptr;
    QTimer* refreshTimer_=nullptr;
    bool pending_=false;
    double temperature_=std::numeric_limits<double>::quiet_NaN();
    QString condition_,symbolCode_,details_;
    QDateTime forecastTimeUtc_;
};
