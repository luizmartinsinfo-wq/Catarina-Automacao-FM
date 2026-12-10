#pragma once

#include "playlist_mix_lab.hpp"
#include "marker_timing.hpp"
#include <QAudioDevice>
#include <QElapsedTimer>
#include <QObject>
#include <QTimer>
#include <QString>
#include <functional>
#include <optional>
#include <memory>
#include <vector>

class QAudioOutput;
class QMediaPlayer;

// R21D: player operacional. TRILHA em loop no AR, respeitando janela util.
// Trabalha sobre snapshot de IDs da playlist; nao edita nem persiste a timeline.
// Todas as transicoes dentro de um lote sao audio real, nao apenas simulacao.
class AirMixSession : public QObject {
public:
    explicit AirMixSession(QObject* parent=nullptr);
    ~AirMixSession() override;
    virtual bool start(const std::vector<catarina::Item>& items,
               const std::vector<catarina::mix::Profile>& profiles,
               const QAudioDevice& outputDevice, double masterVolume,
               const std::vector<std::optional<catarina::AudioMarkers>>& markers,
               const std::vector<std::string>& blockIds, QString& error,
               qint64 recoveryOffsetMs=0,qint64 expectedUsefulDurationMs=0);
    // Acrescenta novos decks preparados SEM parar o audio em execucao.
    virtual bool append(const std::vector<catarina::Item>& items,
                const std::vector<catarina::mix::Profile>& profiles,
                const std::vector<std::optional<catarina::AudioMarkers>>& markers,
                const std::vector<std::string>& blockIds, QString& error,
                bool manualAfterLoop=false);
    // PRÓXIMO manual: dois decks simultaneos; apenas o que sai faz fade.
    // Retorna true tambem quando o proximo esta em pre-carga.
    virtual bool manualNext(int fadeMs,QString& error);
    // PAUSA/FIXO/TXT ou fim: faz fade e entrega ao fluxo de barreiras.
    virtual bool manualFadeToBarrier(int fadeMs,QString& error);
    // Read-only operational descriptors, starting at the current cue.
    std::vector<catarina::Item> liveItems() const;
    std::vector<std::string> liveBlocks() const;
    virtual std::string lastQueuedId() const;
    virtual bool lastQueuedIsLoopTrack() const;
    virtual bool loopingTrack() const;
    virtual std::string currentCueItemId() const;
    virtual QString currentPlaybackFile() const;
    // Retira os decks ainda nao iniciados e solicita nova pre-carga da
    // playlist REAL. Nunca interrompe os decks que ja comecaram a tocar.
    virtual bool refreshFuture(QString& error);
    // Only reconcile a finished processing job when safely away from a transition.
    virtual bool checkProcessedFuture();
    virtual bool preparedFutureMatches(const catarina::Timeline& timeline) const;
    virtual void stop();
    virtual void pause();
    virtual void resume();
    virtual void setMasterVolume(double v);
    virtual void setOutputDevice(const QAudioDevice& dev);
    virtual bool active() const {return preparing_||playing_;}
    virtual bool paused() const {return paused_;}
    virtual bool seekCurrentMusic(const std::string& id,int permille,QString& error);
    virtual qint64 currentPosition() const;
    virtual qint64 currentDuration() const;
    virtual qint64 currentRemaining() const;
    // Telemetria somente leitura: contagem real ate o proximo deck do plano.
    virtual std::optional<qint64> millisecondsToNextCue() const;
    // Apenas telemetria — invocado antes do primeiro setSource/play de cada deck.
    std::function<void(QMediaPlayer*,QAudioOutput*)> onPlayerCreated;
    std::function<bool(const std::string&)> onCue; // verifica ID e avanca cursor uma UNICA vez
    // Telemetria: uma vez por deck, somente quando o backend entra em PLAY.
    std::function<void(const catarina::Item&)> onAudioStarted;
    std::function<void()> onComplete;
    std::function<void(const QString&)> onFailure;
    std::function<bool()> isSequenceStillSafe;
    std::function<void(const std::string&)> onNeedMore;
    std::function<bool(const std::vector<std::string>&)> onQueueExtended;
    std::function<void(const QString&)> onPrefetchWarning;
    // Telemetria para diferenciar ausencia de configuracao de falha audivel.
    // Nao aciona a mixagem nem altera a playlist.
    std::function<void(qint64 overlapMs,bool acrossBlocks)> onMusicTransitionPlan;
    // Telemetria: estado dos dois QMediaPlayer 250ms apos o inicio do cue.
    // PlayingState nao comprova audio audivel, mas detecta deck que nao iniciou.
    std::function<void(bool previousPlaying,bool incomingPlaying)> onMusicDeckState;
    // Diagnostico de POSICAO real; estado PlayingState sozinho nao prova audio.
    std::function<void(const QString&)> onMusicDeckTelemetry;
    std::function<void(const QString&)> onTransitionDetail;
    // BG: disparo em pontos da playlist; nunca altera IDs, cursor ou decks.
    // -1 indica que o item nao e locucao com BG; >=0 configura preentrada.
    std::function<int(const std::string&)> onVoiceIntroMs;
    std::function<void(const std::string&)> onVoiceIntro;
    std::function<void(const std::string&)> onVoiceFinished;
private:
    struct Deck {
        QMediaPlayer* player=nullptr;
        QAudioOutput* output=nullptr;
        bool started=false;
        bool finished=false;
        int volumePercent=100;
    };
    void observeAudioStart(QMediaPlayer* player,const catarina::Item& item);
    void tryBegin();
    void tryExtend();
    void rejectPending(const QString& why);
    void tick();
    qint64 audioTimelineTime() const;
    void fail(const QString& why);
    static double gainAt(const catarina::mix::LabCue& cue,qint64 time);
    std::vector<catarina::Item> snapshot_;
    std::vector<catarina::mix::Profile> profiles_;
    std::vector<std::optional<catarina::AudioMarkers>> markers_;
    std::vector<catarina::mix::PlaybackWindow> windows_;
    std::vector<Deck> decks_;
    std::vector<std::string> blockIds_;
    std::vector<int> introMs_;
    std::vector<bool> introTriggered_;
    std::vector<catarina::Item> pendingItems_;
    std::vector<catarina::mix::Profile> pendingProfiles_;
    std::vector<std::optional<catarina::AudioMarkers>> pendingMarkers_;
    std::vector<std::string> pendingBlockIds_;
    std::vector<int> pendingIntroMs_;
    std::vector<Deck> pendingDecks_;
    std::string lastPrefetchRequested_;
    std::optional<catarina::mix::LabPlan> plan_;
    QTimer tickTimer_,loadTimeout_;
    QElapsedTimer wallClock_;
    qint64 pausedAccumulatedMs_=0;
    qint64 pausedAtMs_=0;
    qint64 lastAudioTimelineMs_=0;
    QElapsedTimer seekClock_;
    qint64 seekTargetMs_=-1;
    qint64 initialRecoveryOffset_=0,initialRecoveryDuration_=0;
    bool preparing_=false,playing_=false,paused_=false;
    bool sourcesReady_=false;
    bool refreshWhenReady_=false; // edicao recebida enquanto decoders iniciavam
    bool inStop_=false;
    bool manualRequested_=false;
    bool manualAfterLoopQueued_=false;
    int manualRequestedFadeMs_=1800;
    int manualLeavingTrackCue_=-1;
    int manualFadingCue_=-1;
    // Relogio curto para a transicao manual: evita travar quando TRILHA
    // em loop volta a posicao 0 e o backend deixa de evoluir no ciclo.
    bool manualClockActive_=false;
    qint64 manualClockWallMs_=0;
    qint64 manualClockAudioMs_=0;
    double master_=1;
    QAudioDevice device_;
    int currentCue_=-1;
};
