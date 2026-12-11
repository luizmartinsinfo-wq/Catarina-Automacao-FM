#include <functional>
#pragma once

#include "timeline.hpp"
#include "centralizar.hpp"
#include "refrain_audio.hpp"
#include "performance_monitor.hpp"
#include "legacy_mirror_writer.hpp"
#include "music_rules.hpp"
#include "audio_markers.hpp"
#include "mix_policy.hpp"
#include "mixstore.hpp"
#include "markerstore.hpp"
#include "radio_programs.hpp"
#include "hora_certa.hpp"
#include "punctuality_qt_bridge.hpp"

#include <QMainWindow>
#include <QString>
#include <QStringList>
#include <QSet>
#include <QHash>
#include <QCache>
#include <QPair>
#include <QDateTime>
#include <QVector>
#include <QByteArray>
#include <QJsonObject>
#include <QJsonArray>
#include <QList>
#include <optional>
#include <set>
#include <cstdint>
#include <unordered_map>
#include <vector>
#include <functional>
#include <utility>

namespace catarina::livestream { class Session; }
class AirMixSession;
class ProgramBackground;
class QCheckBox;
class QAudioOutput;
class QComboBox;
class QLabel;
class QLineEdit;
class QMediaDevices;
class QMediaPlayer;
class QProcess;
class QProgressBar;
class QWidget;
class QPushButton;
class QSlider;
class QGridLayout;
class QHBoxLayout;
class QDockWidget;
class QDialog;
class QTabWidget;
class QCloseEvent;
class QResizeEvent;
class QDate;
class QUrl;
class QTableWidget;
class PlaylistTable;
class QPoint;
class LibraryPanel;
class QTimer;
class QThreadPool;
class QVariantAnimation;
class StudioWaveform;
class StudioWeather;
class StudioVuMeter;
class AirVuAnalyzer;
class PunctualityPanel;
class QuickBoard;
class TtsShortcuts;
class TtsWorker;
class StudioCommandBar;
class StudioCommandTile;
class QFrame;

class MainWindow final : public QMainWindow {
public:
    MainWindow();
    ~MainWindow() override;
    QJsonObject recoveryCheckpoint() const;
    void setRecoveryCheckpointWriter(std::function<void()> writer) {
        recoveryCheckpointWriter_ = writer;
    }
    void offerRecoveryCheckpoint(const QJsonObject& checkpoint,const QString& reason,int attempt=0);
    void setInterfaceRestartHandler(std::function<bool(const QJsonObject&,QString&)> handler){interfaceRestartHandler_=std::move(handler);}


private:
    bool readyOperationalMotor(QString& why);
    void buildInterface();
    void buildPlayerArea();
    void buildCenterArea();
    void buildMixerArea();
    void buildConnections();
    void buildSettingsWindow();
    void applyPlaylistAppearance(int nowRow=-1,int nextRow=-1,bool knownRows=false);
    void applyStudioVisual();
    void openSettings(int tab=-1);
    void showUserMenu();
    void manageUsers();
    void applyUserAccess();
    void applyModuleVisibility();
    bool requireAdmin();
    void setPanelsLocked(bool locked);
    void resetPanelLayout();
    void refreshStudioBrand();
    void applyTopHeaderAppearance();
    void refreshMoonAppearance();
    void refreshPremiumWaveTrack();
    void refreshPremiumTimer(qint64 position,qint64 duration);
    void closeEvent(QCloseEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void editMarkersForLibraryAudio(const QString& path);
    void stopLibraryPreview();
    void refreshPlaylist(bool manualEdit=false, const std::optional<std::string>& preferredItem=std::nullopt);
    QFrame* createEmbeddedGradeCard(bool onAir);
    void showEmbeddedGradeCardMenu(bool onAir,const QPoint& globalPoint);
    QString gradeDisplayTitle(const catarina::Item& item) const;
    QString gradeTtsDetails(const catarina::Item& item,bool onAir) const;
    void refreshNowPlaying();
    void updateRds(bool forceInterval=false); // publica RDS/RDS.txt sem afetar o motor
    void refreshDevices();
    bool arRouteBusy() const;
    bool arRouteReady() const;
    void updateArQuickRoute();
    void restoreArDeviceSelection();
    void selectArDevice();
    void refreshEstimates();
    void refreshHoraCertaBanks();
    bool clockIndexRunning_=false;
    catarina::hora_certa::BankIndexes clockIndexes_;
    void insertTtsCommand(const QString& commandId,int row,bool after);
    void scanTtsJobs(bool manual=false,const QString& onlyOccurrenceId=QString());
    bool ttsItemReady(const catarina::Item& item,bool requireCurrentMinute=true)const;
    QString ttsValidationIssue(const catarina::Item& item,bool requireCurrentMinute=true,bool visualOnly=false)const;
    struct VisualTtsHash {qint64 size=0,modified=0,checked=0;QString sha;};
    mutable QHash<QString,VisualTtsHash> visualTtsHashes_;
    void updateSelectedTtsPanel();
    void updateLastPlayedFooter();
    void recordPlaylistAudioStart(const catarina::Item& item);
    void showTtsDetails(const std::string& occurrenceId);
    void importTtsAudio(const std::string& occurrenceId);
    bool publishTtsRevision(const catarina::Item& staged,const QString& originalPath);
    QString ttsAudioDir()const;
    std::vector<catarina::punctuality::ProgramSchedule> monitoredRadioSchedules() const;
    void refreshMarkerForecast();
    void beginDurationScan();
    void beginUpcomingDurationScan();
    void advanceDurationScan();
    void finishDurationScan(const QString& reason=QString());
    bool readPlan(const QString& source = QString());
    bool savePlan(bool interactiveEdit=false);
    void enqueueLegacyMirror(const QJsonArray& blocks,const QList<QJsonArray>& days={});
    void observeLegacyMirror();
    bool flushLegacyMirror();
    void scheduleLoadedTxtExport();
    void writeLoadedTxtExport();
    QString loadedTxtFolder() const;
    QString storagePath() const;
    void addFilesToSelectedBlock();
    void addSelectedFileFromAcervo();
    void insertPaths(const QStringList& paths);
    void removeSelection();
    void addProgrammedPause();
    void clearSelectedBlock();
    void restoreRecentlyClearedBlock(); // Desfazer por ate cinco minutos, somente bloco futuro
    void moveSelected(bool up);
    void moveItemByDrop(const QString& itemId, int row, bool after);
    const std::vector<catarina::rules::Key>& musicIdentity(const catarina::Item& item);
    bool confirmMusicRules(const catarina::Timeline& staged,const std::vector<std::string>& changed,QString& notice);
    void insertFilesByDrop(const QStringList& files, int row, bool after);
    bool resolveDrop(int row, bool after, std::string& blockId,
                     std::string& anchorId, catarina::InsertSide& side) const;
    void centerOnAir();
    void notePlaylistActivity();
    void clearPlaylistActivity();
    void openPlaylistHour();
    void loadMorePlaylistRows();
    void loadMorePlaylistHistory();
    void importPlan();
    void regenerateFutureDay();
    void tryPrepareInitialDay(const QByteArray& stableFingerprint);
    bool loadPreparedTxt(const QString& startDate, int days);
    QString chooseLibraryFolderAudio(const QString& folder);
    void previewLibraryAudio(const QString& file);
    bool isLibraryPreviewActive(const QString& file) const;
    void toggleLibraryPreview(const QString& file);
    void previewRefrain(const QString& file);
    void startPendingRefrain();
    void scanRefrains();
    void requestRefrainInsert(const QString& file);
    void insertRefrainAt(const QString& file,const std::string& block,const std::string& anchor,catarina::InsertSide side);
    void startRefrainJob(const QString& file,std::optional<catarina::RefrainRange> range,std::function<void(catarina::refrain::Result)> done);
    bool isRefrainMusic(const QString& file);
    void rememberRefrainAnalysis(const QString& file,const catarina::refrain::Result& result);
    static QString refrainKey(const QString& file);
    bool previewOutputReady(bool alert=true);
    void previewVoiceWithProgramBg(const QString& file,const std::string& id,
                                   const catarina::radio::Program& program);
    void dropLibraryCommand(const QString& name,int row,bool after);
    bool configureStreaming(catarina::Item* item=nullptr,const QString& initialUrl=QString());
    QJsonObject streamContinuation(const catarina::Timeline& source,const QDateTime& end);
    QJsonObject fixedAudioPreparation(const std::string& blockId);
    QJsonObject clockContinuation(const catarina::Timeline& source);
    QJsonObject clockPreparation(const std::string& tailId);
    QJsonObject cachedClockPreparation(const std::string& tailId);
    catarina::Timeline::ContentToken clockPlanContent_;
    std::string clockPlanCursor_,clockPlanTail_;
    qint64 clockPlanAt_=0;
    QJsonObject clockPlanCache_;
    void beginStreaming(const catarina::Item& item);
    void tickStreaming();
    void resetStreaming();
    void startStreamingAttempt(const QUrl& url);
    bool gradeIsStopped() const;
    void positionAndPlay(const QString& requestedDate=QString(),int requestedMinute=-1,
                         const QString& expectedBlock=QString(),const QString& expectedItem=QString());
    void playCurrentOrSkip(const QString& initialDate=QString());
    bool isHoraCertaItem(const catarina::Item& item) const;
    bool isRefrainTts(const catarina::Item& item) const;
    bool startMixOnPlay(qint64 recoveryOffsetMs=0,qint64 expectedUsefulDurationMs=0);
    void refillMixOnPlay(const std::string& tailId,bool manual=false);
    bool loadMixData(std::vector<catarina::Item>& items,
        std::vector<catarina::mix::Profile>& profiles,
        std::vector<std::optional<catarina::AudioMarkers>>& markers,
        QString& error) const;
    struct IndexedAudio { QString id,code,category,path; };
    bool refreshOperationalCatalog(QString& error) const;
    IndexedAudio operationalAudio(const QString& path,bool lastMatch=false) const;
    mutable QDateTime operationalCatalogModified_;
    mutable qint64 operationalCatalogSize_=-1;
    mutable bool operationalCatalogReady_=false,operationalAliasesReady_=false;
    mutable QVector<IndexedAudio> operationalCatalogEntries_;
    mutable QHash<QString,int> operationalFirst_,operationalLast_,operationalAliasFirst_,operationalAliasLast_;
    void mixSessionFailed(const QString& why);
    void recoverRemoteMixExit(const std::string& lastRemoteId);
    void advance(bool withFade);
    void advanceNow();
    void stopOnAir();
    void requestStopOnAir(); // somente STOP acionado pelo operador: confirmar antes do corte
    void backupNow();
    void refreshInterfaceWithoutStoppingAudio();
    void requestInterfaceRestart();
    bool restartFileQueueMatches(const QJsonArray& live,const std::vector<catarina::Item>& items,
        const std::vector<std::string>& blocks,QString& why) const;
    std::function<bool(const QJsonObject&,QString&)> interfaceRestartHandler_;

    void refreshAuxiliaryOutputs();
    void applyAuxiliaryOutput(int index);
    void togglePause();
    void previewSelected();
    void previewMixFromGrade();
    void previewPlaylistMixLab();
    void editMarkersSelected();
    void editMarkersForTimelineItem(const std::string& itemId);
    void previewTimelineItem(const std::string& itemId);
    void attachAudioCardContextMenu(QWidget* card, bool onAir);
    void tickFixedSchedule();
    void setFixedFadeGain(double gain);
    void applyFixedFadeVolume();
    void refreshFixedIndicator();
    void locateNextFixedBlock();
    bool loadFixedJournal();
    bool reserveFixedSlot(const QString& slot, const QString& blockId, const QString& reason);
    QString fixedJournalPath() const;
    void appendOccurrence(const QString& category, const QString& detail);
    void showOccurrences();
    void fireFixedBlock(const std::string& id, const QString& slot, bool audioFinished=false,
                        const QString& motorStreamId={},
                        const std::vector<catarina::Item>& motorItems={},
                        const std::vector<std::string>& motorBlocks={});
    std::optional<std::int64_t> fixedMilliseconds(const catarina::Block& block) const;
    void updateDuration(qint64 milliseconds);
    void markManualBlock(const std::string& id);
    void sealThroughCurrentBlock();
    QByteArray sourceFingerprint(bool legacyResolver=false) const;
    struct AutoTxtRead;
    void checkExternalTxt(bool force=false,const AutoTxtRead* read=nullptr);
    bool vinhetaRepairChecked_=false;
    void repairStoppedVinhetaReferences();
    void scanAutomaticVoices(bool manual=false);
    std::optional<catarina::radio::Program> radioProgramForItem(const std::string& id) const;
    int backgroundIntroForItem(const std::string& id) const;
    void beginBackgroundIntro(const std::string& id);
    void beginBackgroundVoice(const std::string& id);
    void restoreFutureBlockFromTxt();
    bool ensureEditableGradeDay(const QDate& day, QString* issue=nullptr, bool regenerate=false);
    void openEditableGradeToday();
    std::string selectedBlockId() const;
    std::string selectedItemId() const;
    QString activeTitle() const;
    int totalItems() const;

    struct BlockClearUndo {
        catarina::Block original;
        QDateTime createdAt;
        QDateTime expiresAt;
        bool wasManual = false;
        bool wasSealed = false;
    };
    // Estado temporario SOMENTE em memoria. Fecha/expira em 5 min.
    // Nunca conservar exclusoes do dia anterior nem restaurar NO AR/historico.
    QHash<QString,BlockClearUndo> recentBlockClears_;
    catarina::Timeline timeline_;
    // Fonte TXT anterior por bloco, persistida junto do diario oficial.
    // Diferencia uma nova musica no TXT de audio excluido pelo operador.
    catarina::Timeline::SourceBaselines sourceBaselines_;
    std::unordered_map<std::string,int> gradeUsefulDurations_;
    QHash<QString,QString> gradeMarkerDetails_;
    // Cache de MIX e marcadores para a previsao visual da grade (sem abrir
    // o acervo a cada tick e sem alterar o motor AR).
    QHash<QString,catarina::mix::Profile> forecastProfiles_;
    QHash<QString,std::optional<catarina::AudioMarkers>> forecastMarkers_;
    QDateTime forecastMixStoreModified_;
    // Tempo absoluto e tempo a partir do INICIO UTIL: para contagem de locucao.
    QHash<QString,QPair<qint64,qint64>> gradeIntroMarks_;
    catarina::Timeline::ContentToken markerForecastContent_,markerForecastMedia_;
    QDateTime forecastTtsCatalogModified_;
    qint64 forecastTtsCatalogSize_=-1;
    std::uint64_t probeDurationRevision_=0;
    std::uint64_t markerForecastProbeRevision_=0;
    std::uint64_t markerForecastEpoch_=0;
    std::uint64_t forecastBasisEpoch_=0;
    bool forecastBasisReady_=false;
    bool forecastBasisLab_=false;
    std::unordered_map<std::string,std::int64_t> forecastBaseDurations_;
    std::unordered_map<std::string,std::int64_t> forecastBaseLeads_;
    QDateTime lastForecastPerfLog_;
    QDateTime markerForecastModified_;
    QDateTime markerCatalogModified_;
    quint64 forecastSpeechEpoch_=0;
    QDateTime forecastSpeechFoldersModified_;
    bool markerForecastReady_=false;
    // Cache de fontes VISUAIS; nao reutilizado pelo motor de audio.
    MarkerStore::Records forecastSourceRecords_;
    MixStore::State forecastSourceMix_;
    QHash<QString,QString> forecastSourceIdsByPath_;
    struct MarkerForecastKey {
        std::string path; // caminho original: comparar sem normalizar novamente
        std::string code;
        catarina::ItemType type;
        int duration;
        int probe;
        std::uint64_t epoch;
    };
    QHash<QString,MarkerForecastKey> markerForecastKeys_;
    QHash<QString,bool> forecastSpeechCache_;
    QStringList forecastVoiceRoots_;

    PlaylistTable* playlist_ = nullptr;
    LibraryPanel* libraryPanel_ = nullptr;
    QWidget* playerPanel_ = nullptr;
    QWidget* topHeader_ = nullptr;
    QFrame* brandBox_ = nullptr;
    QFrame* weatherCard_ = nullptr;
    QWidget* clockWrapper_ = nullptr;
    QPushButton* settingsButton_ = nullptr;
    StudioVuMeter* studioVu_ = nullptr;
    PunctualityPanel* punctualityPanel_ = nullptr;
    AirVuAnalyzer* arVuAnalyzer_ = nullptr;
    QWidget* mixerPanel_ = nullptr;
    QMainWindow* studioHost_ = nullptr;
    QDockWidget* playlistDock_ = nullptr;
    QDockWidget* libraryDock_ = nullptr;
    QDockWidget* buttonsDock_ = nullptr;
    QPushButton* panelsLockButton_ = nullptr;
    QPushButton* userSwitchButton_ = nullptr;
    QDialog* settingsDialog_ = nullptr;
    QTabWidget* settingsTabs_ = nullptr;
    std::function<void()> refreshSettingsFolders_;
    QLabel* studioLogo_ = nullptr;
    QLabel* studioClock_ = nullptr;
    QLabel* studioDateLabel_ = nullptr;
    QLabel* studioWeatherCity_ = nullptr;
    StudioCommandBar* studioCommandBar_ = nullptr;
    QLabel* studioWeather_ = nullptr;
    QLabel* studioWeatherIcon_ = nullptr;
    QLabel* studioWeatherCondition_ = nullptr;
    QLabel* studioWeatherDaily_ = nullptr;
    QLabel* studioWeatherRain_ = nullptr;
    QLabel* studioWeatherSource_ = nullptr;
    QLabel* studioMoonIcon_ = nullptr;
    QLabel* studioMoonPhase_ = nullptr;
    QLabel* premiumNextEta_ = nullptr;
    QLabel* premiumPauseCaption_ = nullptr;
    QLabel* premiumPauseEta_ = nullptr;
    QLabel* premiumBlockEta_ = nullptr;
    QLabel* premiumPauseClock_ = nullptr;
    QLabel* premiumBlockClock_ = nullptr;
    QLabel* premiumWaveTitle_ = nullptr;
    QLabel* premiumWaveInfo_ = nullptr;
    QFrame* premiumWaveFrame_ = nullptr;
    StudioWaveform* premiumWaveform_ = nullptr;
    StudioWeather* premiumWeather_ = nullptr;
    QString premiumLastWavePath_,premiumStampPlaybackPath_;
    QString directStampOriginal_,directStampSource_,previewOriginal_;
    int directVolumePercent_=100,previewVolumePercent_=100;
    bool matchesDirectSource(const QString& original)const;
    QString previewOriginalFile()const;
    void refreshStampFuture();
    QString activeStampPlaybackFile() const;
    QDateTime premiumMarkerLastModified_;
    QString premiumLastWeatherOnline_,premiumWeatherStatus_;
    QDateTime premiumPauseDeadline_;
    QDateTime premiumBlockDeadline_;
    qint64 premiumWaveStartMs_=0;
    qint64 premiumWaveFileDurationMs_=0;
    bool panelsLocked_ = true;
    QLabel* title_ = nullptr;
    QLabel* gradeNowDetails_ = nullptr;
    QLabel* gradeNextDetails_ = nullptr;
    QLabel* gradeNowTitle_ = nullptr;
    QLabel* gradeNowTime_ = nullptr;
    QLabel* gradeNextTitle_ = nullptr;
    QLabel* gradeNextTime_ = nullptr;
    QLabel* gradeNowScheduled_ = nullptr;
    QLabel* gradeNextScheduled_ = nullptr;
    QHash<QString,QDateTime> gradeActualStarts_;
    QHash<QString,QDateTime> musicRuleActualStarts_;
    QHash<QString,std::vector<catarina::rules::Key>> musicRuleIdentityCache_;
    QProgressBar* gradeNowProgress_ = nullptr;
    QLabel* currentLabel_ = nullptr;
    QLabel* upcomingLabel_ = nullptr;
    QLabel* statusLabel_ = nullptr;
    QLabel* elapsedLabel_ = nullptr;
    QLabel* introLabel_ = nullptr;
    QLabel* countsLabel_ = nullptr;
    QLabel* nextPauseLabel_ = nullptr;
    QWidget* fixedAlertPanel_ = nullptr;
    QLabel* nextFixedLabel_ = nullptr;
    QPushButton* locateFixedButton_ = nullptr;
    QString nextFixedBlockId_;
    QProgressBar* progress_ = nullptr;
    QSlider* arVolume_ = nullptr;
    QSlider* preVolume_ = nullptr;
    QSlider* buttonVolume_ = nullptr;
    QComboBox* arDevice_ = nullptr;
    QByteArray arSelectedDeviceId_;
    bool arDeviceNeedsConfirmation_ = false;
    QComboBox* preDevice_ = nullptr;
    QComboBox* buttonDevice_ = nullptr;
    QComboBox* auxiliaryDevice_[2]={nullptr,nullptr};
    QSlider* auxiliaryVolume_[2]={nullptr,nullptr};
    QPushButton* auxiliaryMute_[2]={nullptr,nullptr};
    StudioCommandTile* playButton_ = nullptr;
    StudioCommandTile* pauseButton_ = nullptr;
    QMediaPlayer* arPlayer_ = nullptr;
    catarina::Timeline::ContentToken streamContinuationContent_;
    QHash<QString,QJsonObject> streamContinuationCache_;
    qint64 streamContinuationAt_=0;
    QString streamId_;
    QDateTime streamStart_,streamEnd_,streamAttemptDeadline_;
    bool streamConnected_=false,streamFault_=false;
    int streamRetries_=0;
    int streamRetryLimit_=1;
    bool streamFxEnabled_=false,streamNativeFallback_=false;
    QString streamFailureReason_;
    catarina::livestream::Session* streamFx_=nullptr;
    QProcess* durationProbe_ = nullptr;
    void completeDurationProbe(QProcess* probe,qint64 ms,bool terminate=false);
    void cancelDurationProbe();
    QTimer* durationProbeTimeout_ = nullptr;
    std::vector<std::pair<std::string,QString>> pendingDurations_;
    std::size_t durationIndex_=0;
    int durationsFound_=0;
    bool scanningDurations_=false;
    bool autoDurationScan_=false;
    bool deferredAutoDurationSave_=false;
    QSet<QString> autoDurationAttempted_; // clips de hora certa
    QHash<QString,qint64> autoDurationRetryAt_;
    bool durationProbeWaiting_=false;
    QHash<QString,int> probedDurationSeconds_; // cache da interface, sem revisão da timeline durante AR
    QHash<QString,qint64> horaCertaClipDurationMs_; // duracoes aferidas no probe sem audio
    AirMixSession* airMix_ = nullptr;
    AirMixSession* horaMix_ = nullptr; // sequencia FR/HORA/MIN com marcas e decks pre-carregados
    ProgramBackground* voiceBackground_ = nullptr;
    ProgramBackground* previewBackground_ = nullptr; // BG na PRÉ, nunca no AR
    QString previewVoiceId_;
    QThreadPool* refrainPool_=nullptr;
    QTimer* refrainScanTimer_=nullptr;
    bool refrainBusy_=false,refrainInsertInProgress_=false,refrainAutomatic_=false;
    QDateTime refrainQuietUntil_;
    QTimer* manualForecastTimer_=nullptr;
    int refrainScanIndex_=0,refrainCatalogSize_=-1;
    QSet<QString> refrainFailed_;
    std::shared_ptr<std::atomic_bool> refrainCancel_;
    std::function<void()> pendingRefrainJob_;
    qint64 pendingRefrainMs_=-1;
    qint64 pendingRefrainEndMs_=-1;
    qint64 activeRefrainEndMs_=-1;
    std::uint64_t previewVoiceToken_=0; // cancela disparos atrasados
    QString pendingVoiceIntroId_;
    QString pendingVoiceOutroId_;
    QCheckBox* mixOnPlay_ = nullptr;
    bool mixStarting_ = false;
    std::uint64_t mixRevision_ = 0;
    QMediaPlayer* prePlayer_ = nullptr;
    QMediaPlayer* buttonsPlayer_ = nullptr;
    QAudioOutput* arOutput_ = nullptr;
    QAudioOutput* preOutput_ = nullptr;
    QAudioOutput* buttonsOutput_ = nullptr;
    QMediaDevices* mediaDevices_ = nullptr;
    QVariantAnimation* fade_ = nullptr;
    catarina::performance::Monitor performanceMonitor_;
    QTimer* refreshTimer_ = nullptr;
    QTimer* txtExportTimer_ = nullptr;
    QThreadPool* txtExportPool_ = nullptr;
    LegacyMirrorQueue legacyMirror_{writeLegacyMirror};
    std::uint64_t mirrorSubmitted_=0,mirrorObserved_=0;
    QString mirrorGeneration_;
    QTimer* mixUiVisualTimer_ = nullptr; // desenho imediato; nao grava no disco
    QTimer* mixUiUpdateTimer_ = nullptr;
    QTimer* syncTimer_ = nullptr;
    QTimer* automaticVoicesTimer_ = nullptr;
    bool automaticVoiceScanRunning_ = false;
    QString automaticVoiceLastIssue_;
    QHash<QString,QPair<qint64,QDateTime>> automaticVoiceObservation_;
    QTimer* fixedTimer_ = nullptr;
    QString lastTriggeredFixedSlot_;
    std::set<std::string> recordedFixedSlots_;
    QSet<QString> warnedFixedSlots_;
    QSet<QString> missedFixedSlots_;
    bool fixedJournalUsable_ = true;
    bool fixedWaiting_ = false;
    QString flexPendingBlock_,flexPendingSlot_;
    QSet<QString> fixedSkipped_,fixedInterrupted_;
    bool finishPendingFixed(bool audioFinished);
    void editFixedRule(const std::string& id,int mode);
    bool fixedFading_ = false;
    double fixedFadeGain_ = 1.0;
    QSet<QString> manualBlockIds_;
    QSet<QString> sealedBlockIds_;
    QString dailyGeneration_;
    QByteArray lastSourceFingerprint_;
    QByteArray pendingSourceFingerprint_;
    int pendingSourceObservations_ = 0;
    bool syncManaged_ = false;
    bool txtManualLoadBusy_=false;
    bool autoTxtBusy_=false,manualTxtPending_=false;
    bool unsavedChanges_ = false;
    QuickBoard* quickBoard_ = nullptr;
    TtsShortcuts* ttsShortcuts_ = nullptr;
    TtsWorker* ttsWorker_ = nullptr;
    QHash<QString,QDateTime> ttsRetryAfter_;
    QHash<QString,QString> ttsLastError_;
    QWidget* ttsInfoPanel_ = nullptr;
    QLabel* ttsInfoLine_ = nullptr;
    QSet<QString> ttsRefrainManualArmed_;
    QSet<QString> ttsHourManualArmed_; // pedidos manuais aguardando minuto de execucao
    QSet<QString> missingItems_;
    QString lastObservedAirItemId_; // Somente visualizacao; sem acoplamento ao audio.
    QString rdsLastPublished_; // evita gravacao a cada segundo; arquivo sempre na raiz do exe
    QLabel* playlistViewLabel_ = nullptr;
    QLabel* lastPlayedFooter_ = nullptr;
    std::optional<catarina::Item> pendingDirectAudioStart_;
    QCache<QString,QDateTime> lastPlayedCache_{8192};
    QPushButton* playlistMoreButton_ = nullptr;
    QPushButton* playlistMoreHistoryButton_ = nullptr;
    bool playlistFollowOnAir_ = true;
    QTimer* playlistIdleTimer_=nullptr;
    bool playlistEditingHold_=false;
    QString playlistHeldAirId_;
    int playlistManualMinute_ = -1;
    QString playlistManualDate_;
    std::string playlistFocusBlockId_;
    std::size_t playlistHistoryItems_ = catarina::kDefaultPlaylistHistoryItems;
    std::size_t lastPlaylistVisualTotal_ = 0;
    int playlistAheadHours_ = 3;
    bool transitioning_ = false;
    bool programmedPause_ = false;
    bool horaCertaActive_=false;
    QStringList horaCertaTrechos_;
    int horaCertaIndex_=0;
    QString horaCertaOcorrencia_;
    QByteArray horaCertaDeviceId_;
    QString horaCertaNextItemId_; // faixa normal pre-carregada na saida da Hora Certa
    bool horaCertaAdvancedToNext_=false;
    QString ultimaVozHoraCerta_;
    QString ultimaFraseHoraCerta_;
    bool manuallyPaused_ = false;
    bool loading_ = false;
    bool recoveryReady_ = false;
    bool recoveryHold_ = false;
    QList<qint64> remoteFailureTimes_;
    quint64 remoteRecoverySerial_=0;
    QSet<QString> remoteRetriedOccurrences_;
    std::function<void()> recoveryCheckpointWriter_;
    QTimer* automaticBackupTimer_ = nullptr;
    bool automaticBackupBusy_ = false;
    void attemptAutomaticBackup(bool manual=false);
};
