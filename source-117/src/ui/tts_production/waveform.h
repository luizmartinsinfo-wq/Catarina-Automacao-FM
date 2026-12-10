#pragma once
#include <QtWidgets/QWidget>
#include <QtMultimedia/QAudioDecoder>
#include <QtMultimedia/QAudioBuffer>
#include <functional>

// Onda leve: guarda apenas os picos por janelas, nunca o audio integral.
class WaveformView : public QWidget {
public:
    explicit WaveformView(QWidget* parent=nullptr);
    void setAudioFile(const QString& filename);
    const QString& audioFile() const { return file_; }
    void setPlayhead(qint64 positionMs);
    void onSeek(std::function<void(qint64)> cb) { seek_ = std::move(cb); }
protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
private:
    QString file_;
    QVector<float> peaks_;
    QAudioDecoder* decoder_=nullptr;
    qint64 durationMs_=0;
    qint64 playheadMs_=0;
    qint64 frameCount_=0;
    int sampleRate_=0;
    int binFrames_=1;
    int currentBinFrames_=0;
    float currentPeak_=0;
    QString state_="Selecione um audio";
    std::function<void(qint64)> seek_;
    void acceptBuffer();
    void finish();
};
