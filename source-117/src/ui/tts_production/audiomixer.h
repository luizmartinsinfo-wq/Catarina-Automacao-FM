#pragma once
#include <QtCore>
#include <QtMultimedia/QAudioDecoder>
#include <QtMultimedia/QAudioBuffer>
#include <functional>
#include <QtCore/QFutureWatcher>

// CATARINA TTS: mixagem local, independente de API e da automacao principal.
struct MixSettings {
    QString voiceFile;
    QString musicFile;
    QString outputFile;
    double voiceGain = 1.0;
    double musicGain = 0.20;
    bool normalizeVoice = true;
    bool ducking = true;
    bool loopMusic = true;
    bool fadeMusic = true;
    double duckFactor = 0.25;
};

class AudioMixer : public QObject {
public:
    explicit AudioMixer(QObject* parent = nullptr) : QObject(parent) {}
    void begin(const MixSettings& options, std::function<void(bool, QString)> completed,
               std::function<void(int, QString)> progress = {});
    ~AudioMixer() override;
    bool busy() const { return running_; }
private:
    struct Clip { QVector<float> samples; int rate = 0; }; // stereo intercalado
    MixSettings settings_;
    std::function<void(bool, QString)> callback_;
    std::function<void(int, QString)> progress_;
    QFutureWatcher<bool>* worker_ = nullptr;
    QString renderError_;
    void postProgress(int percent, const QString& stage);
    QAudioDecoder* decoder_ = nullptr;
    Clip voice_, music_;
    bool readingMusic_ = false;
    bool running_ = false;
    bool failed_ = false;
    void decode(const QString& filename);
    void receiveBuffer();
    void finishDecode();
    void fail(const QString& error);
    void succeed(const QString& message);
    bool render(QString& error);
};
