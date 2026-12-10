#pragma once

#include <QWidget>
#include <QColor>
#include <QVector>
#include <QString>
#include <QElapsedTimer>
#include <QTimer>
#include <QPainterPath>
#include <QRect>
#include <QHash>
#include <QJsonArray>
#include <QStringList>
#include <QThread>
#include <QtGlobal>
#include <optional>

class StudioWaveDecodeWorker;

// R21L: somente monitor visual, sem seek ou manipulacao do motor de audio.
// Cursor continuo a 30 FPS, sincronizado com a telemetria do player e pausas.
class StudioWaveform final : public QWidget {
public:
    explicit StudioWaveform(QWidget* parent=nullptr);
    ~StudioWaveform() override;
    void prepareNext(const QString& path);
    void showFile(const QString& path,qint64 durationMs);
    void showCursor(qint64 positionMs,qint64 durationMs,bool playing);
    void showMarkers(qint64 usefulStart,std::optional<qint64> usefulEnd,
                     std::optional<qint64> mixOut,std::optional<qint64> introEnd);
    void setPanelHeight(int height);
    void applyAppearance();
    void setTrackTitle(const QString& title);
    void setStampRegions(const QJsonArray& regions){stampRegions_=regions;update();}
    QString currentFile() const {return file_;}
protected:
    void paintEvent(QPaintEvent*) override;
private:
    void resetPeaks();
    void updateAnimatedCursor();
    struct CachedWave { QVector<float> left,right; qint64 duration=0; };
    void queueDecode(const QString& path,const QString& key);
    void startPendingDecode();
    void useCached(const CachedWave& wave);
    static QString cacheKey(const QString& path);
    QThread decodeThread_;
    StudioWaveDecodeWorker* worker_=nullptr;
    QHash<QString,CachedWave> waveCache_;
    QStringList cacheOrder_;
    QString currentKey_,nextPath_,nextKey_,decodeKey_;
    quint64 decodeSerial_=0;
    bool decoding_=false;
    QVector<float> peaksL_,peaksR_;
    QPainterPath cachedWaveform_,cachedCenterLine_;
    QRect cachedArea_;
    qint64 cachedLength_=0;
    bool geometryDirty_=true;
    QColor waveColor_,cursorColor_,panelColor_,textColor_;

    QJsonArray stampRegions_;
    QString file_,trackTitle_,state_="AGUARDANDO AUDIO";
    qint64 durationMs_=0;
    qint64 sourcePositionMs_=0;
    double drawnPositionMs_=0;
    bool cursorPlaying_=false;
    QElapsedTimer sourceClock_;
    QTimer cursorTimer_;
    qint64 usefulStartMs_=0;
    std::optional<qint64> usefulEndMs_,mixOutMs_,introEndMs_;
};
