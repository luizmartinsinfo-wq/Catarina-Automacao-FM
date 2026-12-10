#pragma once
#include "radio_programs.hpp"
#include <QAudioDevice>
#include <QElapsedTimer>
#include <QObject>
#include <QTimer>
#include <QString>
#include <memory>
#include <vector>
#include <functional>
class QAudioDecoder;
class QAudioOutput;
class QMediaPlayer;

// A trilha ocupa outra saida Qt sobre a MESMA placa AR, sem ser um item da
// Timeline. Nenhuma falha do BG pode parar a locucao principal.
class ProgramBackground final : public QObject {
public:
    explicit ProgramBackground(QObject* parent=nullptr);
    ~ProgramBackground() override;
    // Gancho somente-leitura para medir a trilha junto com a voz no VU AR.
    std::function<void(QMediaPlayer*,QAudioOutput*)> onPlayerCreated;
    static bool hasTrack(const catarina::radio::Program& program);
    bool startIntro(const QString& itemId,const catarina::radio::Program& program,
                    const QString& voiceFile,const QAudioDevice& device);
    void startVoice(const QString& itemId);
    void finishVoice(const QString& itemId);
    bool hasVoice(const QString& itemId) const;
    int outroFor(const QString& itemId) const;
    void setMaster(double volume,bool muted=false);
    void setPaused(bool paused);
    void stopAll();
private:
    struct Bed;
    void tick();
    void beginAnalyze(Bed& bed);
    std::vector<std::unique_ptr<Bed>> beds_;
    QTimer timer_;
    double master_=1;
    bool muted_=false,paused_=false;
};
