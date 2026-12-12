#include "mainwindow.hpp"
#include "stamp_audio.hpp"
#include "performance_monitor_dialog.hpp"
#include "music_rules_qt.hpp"
#include "smart_music_draw.hpp"
#include "audio_route_names.hpp"
#include "air_route_policy.hpp"
#include "streaming_item.hpp"
#include "live_stream_session.hpp"
#include "speech_protection.hpp"
#include "block_duration.hpp"
#include "programacaodialog.hpp"
#include "programbackground.hpp"
#include "radio_programs.hpp"
#include "recovery_policy.hpp"
#include <QDirIterator>
#include "useraccess.hpp"
#include "playlistappearance.hpp"
#include "studiowaveform.hpp"
#include "quickboard.hpp"
#include "tts_shortcuts.hpp"
#include "tts_production/tts_integrated.hpp"
#include "tts_bed_settings.hpp"
#include "tts_content_policy.hpp"
#include "tts_refrain_context.hpp"
#include "tts_worker.hpp"
#include "tts_identity.hpp"
#include "studiocommandbar.hpp"
#include "studioweather.hpp"
#include "weather_prompt.hpp"
#include "studiovu.hpp"
#include "punctuality_panel.hpp"
#include "punctuality_qt_bridge.hpp"
#include "forecast_long_horizon.hpp"
#include "forecast_timeline_adapter.hpp"
#include "moon_phase.hpp"
#include <array>
#include <QCoreApplication>
#include <QApplication>
#include <QItemSelectionModel>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QDesktopServices>
#include <QUrl>

#include "fixed_schedule.hpp"
#include "fixed_fade.hpp"
#include "fixed_indicator.hpp"
#include "fixojournal.hpp"
#include "txtpreviewdialog.hpp"
#include "acervodialog.hpp"
#include "markerdialog.hpp"
#include "markerstore.hpp"
#include "marker_timing.hpp"
#include "mixdialog.hpp"
#include "mixstore.hpp"
#include "mixpreview.hpp"
#include "playlistmixlabdialog.hpp"
#include "airmixsession.hpp"
#include "remote_airmixsession.hpp"
#include "motor_prepared_tts.hpp"
#include <QLockFile>
#include "playlist_mix_lab.hpp"
#include "playlist_forecast.hpp"
#include "grade_mix_preview.hpp"
#include "audio_catalog.hpp"
#include "direct_txt_plan.hpp"
#include "programacao_export.hpp"
#include "dailyrepository.hpp"
#include "centralizar.hpp"
#include "drop_position.hpp"
#include "playlisttable.hpp"
#include "leituradialog.hpp"
#include "librarypanel.hpp"
#include "library_audio_files.hpp"
#include "library_draw.hpp"
#include "audio_catalog.hpp"

#include <QAction>
#include <QAudioDevice>
#include <QCheckBox>
#include <QAudioOutput>
#include <QComboBox>
#include <QColor>
#include <QCryptographicHash>
#include <QFont>
#include <QFontMetrics>
#include <QModelIndex>
#include <QDateEdit>
#include <QDate>
#include <QDrag>
#include <QMimeData>
#include <QDateTime>
#include <QElapsedTimer>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFileDialog>
#include <QFileInfoList>
#include <QFileInfo>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QInputDialog>
#include "operational_window.hpp"
#include "hora_certa.hpp"
#include "rds_policy.hpp"
#include "backupmanager.hpp"
#include "playlist_slice.hpp"
#include "playlist_rolling_view.hpp"
#include <QShortcut>
#include <QStyle>
#include <QPainter>
#include <QKeySequenceEdit>
#include <QTextEdit>
#include <QAbstractSpinBox>
#include <QScrollBar>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QVariant>
#include <QPlainTextEdit>
#include <QMap>
#include <QLabel>
#include <QList>
#include <QListWidget>
#include <QListWidgetItem>
#include <QTabWidget>
#include <QTabBar>
#include <QFrame>
#include <QButtonGroup>
#include <QLineEdit>
#include <QMediaDevices>
#include <QMediaPlayer>
#include <QMenu>
#include <QMessageBox>
#include <QProgressBar>
#include <QToolTip>
#include "studiovisual.hpp"
#include "air_seek_policy.hpp"
#include "refrain_range.hpp"
#include <QPushButton>
#include <QSaveFile>
#include <QThreadPool>
#include <QThread>
#include <QFutureWatcher>
#include <stdexcept>
#include <QProgressDialog>
#include <QScopedValueRollback>
#include <QtConcurrent/QtConcurrentRun>
#include "refrain_audio.hpp"
#include <QPointer>
#include <QProcess>
#include "probe_duration.hpp"
#include <QSettings>
#include <QSlider>
#include <QDockWidget>
#include <QCloseEvent>
#include <QColorDialog>
#include <QIcon>
#include <QPixmap>
#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>
#include <QTime>
#include <QLocale>
#include <QCryptographicHash>
#include "iconbank.hpp"
#include "file_visual_bed.hpp"
#include "audio_processing.hpp"
#include <QStandardPaths>
#include <QStatusBar>
#include <QStyle>
#include <QSizePolicy>
#include <QTableWidget>
#include <QTimeEdit>
#include <QTimer>
#include <QUuid>
#include <QUrl>
#include <QVariantAnimation>
#include <QRandomGenerator>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QWidget>
#include <QSize>
#include <algorithm>
#include <cstdint>
#include <functional>
#include <utility>
#include <optional>
#include <set>
#include <limits>
#include <vector>

using namespace catarina;

namespace {
QString toQt(const std::string& s) { return QString::fromStdString(s); }
QString qtFileName(const std::filesystem::path& path);
QString gradeIconId(const Item& item,const QSettings& prefs){
    if(item.type==ItemType::Tts)return "microphone";
    if(item.type==ItemType::Pause)return "pause";
    if(item.type==ItemType::Txt)return "txt";
    const QString path=toQt(item.path);
    if(!path.isEmpty()){
        const auto individual=catarina::fileprefs::customIcon(path,prefs);
        if(!individual.isEmpty())return individual;
        static catarina::catalog::FolderRegistry folders;
        static QString previousPath;
        static QDateTime modified;
        static bool valid=false;
        const QString registryFile=qtFileName(registeredFoldersFile());
        const auto date=QFileInfo(registryFile).lastModified();
        if(previousPath!=registryFile||date!=modified){
            previousPath=registryFile;modified=date;std::string error;
            catarina::catalog::FolderRegistry fresh;valid=fresh.load(registeredFoldersFile(),error);
            if(valid)folders=std::move(fresh);
        }
        if(valid){
            const auto normalized=QDir::cleanPath(path).toCaseFolded();
            const catarina::catalog::FolderEntry* best=nullptr;int length=0;
            for(const auto& f:folders.folders()){
                QString root=QDir::cleanPath(toQt(f.path)).toCaseFolded();if(!root.endsWith('/'))root+='/';
                if(normalized.startsWith(root)&&root.size()>length){best=&f;length=int(root.size());}
            }
            if(best)return prefs.value("biblioteca/pastas/"+toQt(best->id)+"/icone",catarina::icons::forCategory(toQt(best->category))).toString();
        }
    }
    switch(item.type){
        case ItemType::Music:return "music";
        case ItemType::Vinheta:return "vinheta";
        case ItemType::Commercial:return "commercial";
        case ItemType::Track:return "guitar";
        default:return "file";
    }
}
// R21I — apenas apresentação: nunca alterar Item::title, Item::path ou IDs.
// Remove somente extensões de mídia/leituras conhecidas, preservando pontos
// que fazem parte do nome (ex.: "Ao Vivo. Especial.mp3" -> "Ao Vivo. Especial").
QString playlistVisibleTitle(const QString& original) {
    static const QStringList extensions={
        ".mp3", ".wav", ".flac", ".ogg", ".aac", ".m4a", ".wma",
        ".opus", ".aif", ".aiff", ".mp4", ".txt"
    };
    for(const QString& extension:extensions){
        if(original.size()>extension.size() &&
           original.endsWith(extension,Qt::CaseInsensitive))
            return original.left(original.size()-extension.size());
    }
    return original;
}
std::string toStd(const QString& s) { return s.toStdString(); }
// Fresh session on every preparation: no changes to pinned choices or source TXT.
catarina::direct::Result prepareWithSmartMusic(catarina::direct::Request request) {
    const QSettings settings;
    const auto policy=catarina::rules::qt::policy(settings);
    if(settings.value("regras_musicais/suspensas",false).toBool() ||
       !settings.value("regras_musicais/sorteios_inteligentes",true).toBool() ||
       !policy.future || (!policy.track && !policy.artist && !policy.folder))
        return catarina::direct::prepare(request);
    catarina::rules::SmartMusicDraw session(policy,[](const catarina::catalog::Record& record){
        const auto title=QFileInfo(toQt(record.filename)).completeBaseName();
        return catarina::rules::qt::keys(Item{record.id,record.code,toStd(title),record.path,ItemType::Music,0});
    });
    request.smartDraw=&session;
    return catarina::direct::prepare(request);
}

const QString kAudioFilter = "Áudios e textos (*.mp3 *.wav *.flac *.ogg *.aac *.m4a *.wma *.txt);;Áudios (*.mp3 *.wav *.flac *.ogg *.aac *.m4a *.wma);;Leituras (*.txt)";
// A lista LEITURA arrasta URLs de TXT reais, compativeis com a GRADE existente.
// Nao modifica PlaylistTable nem o motor: apenas fornece o mesmo MIME do ACERVO.
class LeituraTxtList final : public QListWidget {
public:
    explicit LeituraTxtList(QWidget* parent=nullptr):QListWidget(parent){
        setDragEnabled(true);
        setDragDropMode(QAbstractItemView::DragOnly);
    }
protected:
    void startDrag(Qt::DropActions) override {
        const auto* selected=currentItem();
        if(!selected)return;
        const QString path=selected->data(Qt::UserRole).toString();
        if(!QFileInfo(path).isFile())return;
        QDrag drag(this);
        auto* data=new QMimeData;
        data->setUrls({QUrl::fromLocalFile(path)});
        drag.setMimeData(data);
        drag.exec(Qt::CopyAction);
    }
};
const QString kStyle = R"CSS(
QWidget { background:#151b24; color:#e6ebf3; }
QMainWindow { background:#111720; }
QLabel#brand { color:#dfeaf5; font-weight:800; font-size:19px; }
QLabel#now { color:#ffbc4e; font-size:16px; font-weight:700; }
QLabel#next { color:#78d79f; }
QGroupBox { border:1px solid #344050; border-radius:7px; margin-top:12px; padding-top:9px; font-weight:bold; }
QGroupBox::title { subcontrol-origin:margin; left:12px; padding:0 5px; color:#94c0e7; }
QPushButton { background:#293747; border:1px solid #3e5064; border-radius:5px; padding:8px 10px; font-weight:600; }
QPushButton:hover { background:#38506b; }
QMenu { background:#202b38; border:1px solid #465b70; padding:4px; }
QMenu::item { padding:7px 19px; }
QMenu::item:selected { background:#38506b; }
QPushButton:pressed { background:#1c2b3b; }
QPushButton#go { background:#17784c; border-color:#249d63; color:white; }
QPushButton#stop { background:#a5313a; border-color:#c74b53; color:white; }
QPushButton#nextButton { background:#b36b1c; border-color:#d68c39; color:white; }
QPushButton[quickActive="true"] { background:#15724c; border:2px solid #5ae8a2; color:white; }
QPushButton[quickAssigned="false"] { background:#212b38; border:1px dashed #596777; color:#a5b4c4; }
QTreeView, QListView, QListWidget, QTableWidget { background:#1b2430; alternate-background-color:#222e3b; gridline-color:#344354; border:1px solid #334355; selection-background-color:#355a78; }
QHeaderView::section { background:#273544; color:#dce6f0; padding:7px; border:0; border-right:1px solid #3a4b5c; }
QLineEdit, QComboBox, QDateEdit, QTimeEdit { background:#1b2634; padding:7px; border:1px solid #425266; border-radius:4px; }
QProgressBar { background:#273544; color:white; border:0; border-radius:4px; text-align:center; }
QProgressBar::chunk { background:#3ea7d7; border-radius:4px; }
QScrollBar:vertical { background:#17212c; width:12px; }
QScrollBar::handle:vertical { background:#4b6074; border-radius:5px; min-height:24px; }
)CSS";

QString clockForSeconds(int seconds) {
    if (seconds <= 0) return "--:--";
    return QString("%1:%2").arg(seconds/60, 2, 10, QChar('0'))
             .arg(seconds%60, 2, 10, QChar('0'));
}

QString typeName(ItemType t) {
    switch (t) {
    case ItemType::Music: return "MÚSICA";
    case ItemType::Commercial: return "COMERCIAL";
    case ItemType::Vinheta: return "VINHETA";
    case ItemType::Track: return "TRILHA (LOOP)";
    case ItemType::Tts: return "TTS";
    case ItemType::Txt: return "LEITURA";
    case ItemType::Pause: return "PAUSA";
    default: return "ÁUDIO";
    }
}

QWidget* wrapWidget(QWidget* child, const QString& heading) {
    auto* group = new QGroupBox(heading);
    auto* layout = new QVBoxLayout(group);
    layout->setContentsMargins(7, 13, 7, 7);
    layout->addWidget(child);
    return group;
}

bool samePlanContent(const catarina::Timeline& a,const catarina::Timeline& b) {
    const auto& x=a.blocks(); const auto& y=b.blocks();
    if(x.size()!=y.size())return false;
    for(std::size_t k=0;k<x.size();++k) {
        if(x[k].id!=y[k].id || x[k].date!=y[k].date ||
           x[k].minuteOfDay!=y[k].minuteOfDay || x[k].type!=y[k].type ||
           x[k].label!=y[k].label || x[k].hardStart!=y[k].hardStart || x[k].flexibleStart!=y[k].flexibleStart || x[k].fixedWaitSeconds!=y[k].fixedWaitSeconds || x[k].fixedOverride!=y[k].fixedOverride ||
           x[k].items.size()!=y[k].items.size())return false;
        for(std::size_t i=0;i<x[k].items.size();++i) {
            const auto& m=x[k].items[i]; const auto& n=y[k].items[i];
            if(m.id!=n.id || m.code!=n.code || m.path!=n.path ||
               m.title!=n.title || m.type!=n.type || (catarina::streaming::isItem(m)&&m.durationSeconds!=n.durationSeconds)) return false;
        }
    }
    return true;
}
QString uniqueId() { return QUuid::createUuid().toString(QUuid::WithoutBraces); }
QString qtFileName(const std::filesystem::path& path) {
#ifdef _WIN32
    return QString::fromStdWString(path.wstring());
#else
    const auto bytes=path.u8string();
    return QString::fromUtf8(reinterpret_cast<const char*>(bytes.data()),
                             static_cast<qsizetype>(bytes.size()));
#endif
}
}

MainWindow::MainWindow() {
    setWindowTitle("Catarina Automação FM — 1.0.17 | Estúdio");
    resize(1600, 900);
    setMinimumSize(1150, 710);
    setStyleSheet(kStyle);

    mediaDevices_ = new QMediaDevices(this);
    arPlayer_ = new QMediaPlayer(this);
    // In this offline validation branch the normal studio executable opens
    // the independent motor. Keep a deliberate conventional fallback.
    airMix_ = QCoreApplication::arguments().contains("--motor-local")
        ? new AirMixSession(this)
        : static_cast<AirMixSession*>(new RemoteAirMixSession(this));
    if(auto* remote=dynamic_cast<RemoteAirMixSession*>(airMix_)){
        horaMix_=new RemoteHourMixSession(remote,this);
        setWindowTitle("Catarina Automação FM — 1.0.17 | Motor independente (TESTE)");
    }else horaMix_=new AirMixSession(this);
    voiceBackground_=new ProgramBackground(this);
    previewBackground_=new ProgramBackground(this);
    prePlayer_ = new QMediaPlayer(this);
    buttonsPlayer_ = new QMediaPlayer(this);
    arOutput_ = new QAudioOutput(this);
    preOutput_ = new QAudioOutput(this);
    buttonsOutput_ = new QAudioOutput(this);
    arPlayer_->setAudioOutput(arOutput_);
    prePlayer_->setAudioOutput(preOutput_);
    buttonsPlayer_->setAudioOutput(buttonsOutput_);
    // Native decoder diagnostics: the studio may still use local players for
    // preview/manual auxiliary audio. Log only source transitions, not PCM.
    const auto observeLocal=[this](QMediaPlayer* player,const QString& channel){
        connect(player,&QMediaPlayer::sourceChanged,this,[this,channel](const QUrl& url){
            appendOccurrence("DECODER_GUI",channel+" | "+(url.isEmpty()?QString("limpo"):
                (url.isLocalFile()?QFileInfo(url.toLocalFile()).fileName():QString("stream"))));
        });
    };
    observeLocal(arPlayer_,"AR_LOCAL");
    observeLocal(prePlayer_,"PRE_ESCUTA");
    observeLocal(buttonsPlayer_,"BOTONEIRA");
    fade_ = new QVariantAnimation(this);
    fade_->setDuration(1800);
    airMix_->onAudioStarted=[this](const Item& item){recordPlaylistAudioStart(item);};
    horaMix_->onAudioStarted=[this](const Item& item){recordPlaylistAudioStart(item);};
    airMix_->onCue=[this](const std::string& id)->bool{
        if(!timeline_.hasStarted())return false;
        const auto current=timeline_.current();
        if(current && current->id==id){
            if(!dynamic_cast<RemoteAirMixSession*>(airMix_))beginBackgroundVoice(id);
            QTimer::singleShot(0,this,[this]{updateRds();});
            return true; // primeiro audio do lote
        }
        const auto upcoming=timeline_.upcoming();
        if(!upcoming || upcoming->id!=id){
            appendOccurrence("MOTOR_CUE_DIVERGENTE",
                QString("recebido=%1 | atual=%2 | esperado=%3 | bloco=%4 | revisao=%5 | fila=%6")
                .arg(toQt(id),current?toQt(current->id):QString("-"),
                     upcoming?toQt(upcoming->id):QString("-"),
                     timeline_.currentBlockId()?toQt(*timeline_.currentBlockId()):QString("-"))
                .arg(qulonglong(timeline_.revision())).arg(qulonglong(mixRevision_)));
            return false;
        }
        if(!timeline_.next()){
            appendOccurrence("MOTOR_CUE_DIVERGENTE","Falha ao avancar para "+toQt(id));
            return false;
        }
        // O proximo cue pode ser locucao ou musica. Encerrar o BG anterior
        // sem afetar o audio que esta entrando.
        if(!dynamic_cast<RemoteAirMixSession*>(airMix_)){
            if(voiceBackground_ && current)voiceBackground_->finishVoice(toQt(current->id));
            beginBackgroundVoice(id);
        }
        mixRevision_=timeline_.revision();
        // AVANCO EM MEMORIA apenas: nenhum disco ou redesenho antes do play().
        // A timeline e a protecao dos IDs continuam validas. O historico
        // persistente e a interface sao atualizados fora do crossfade.
        // R21N: redesenhar no proximo ciclo do EVENT LOOP, depois que o
        // tick do mixer solicitar o PLAY. Nao aguardar os 2,6 s usados
        // apenas para registrar a execucao no disco.
        if(mixUiVisualTimer_ && !mixUiVisualTimer_->isActive())
            mixUiVisualTimer_->start();
        if(mixUiUpdateTimer_ && !mixUiUpdateTimer_->isActive())
            mixUiUpdateTimer_->start();
        return true;
    };
    airMix_->isSequenceStillSafe=[this]()->bool{
        const auto now=timeline_.current();
        return now && now->id==airMix_->currentCueItemId() &&
               arOutput_->device().id()==arSelectedDeviceId_ && !arDeviceNeedsConfirmation_;
    };
    airMix_->onNeedMore=[this](const std::string& tail){refillMixOnPlay(tail);};
    airMix_->onQueueExtended=[this](const std::vector<std::string>& ids)->bool{
        return timeline_.protectQueuedIds(ids);
    };
    airMix_->onMusicTransitionPlan=[this](qint64 overlapMs,bool acrossBlocks){
        const auto scope=acrossBlocks?QString(" (entre blocos musicais)"):QString();
        if(overlapMs>0){
            const QString message=QString("ENCAIXE PROGRAMADO: %1 s de sobreposicao%2. Entrada sem fade.")
                .arg(double(overlapMs)/1000.0,0,'f',2).arg(scope);
            statusLabel_->setText(message);
            QTimer::singleShot(3000,this,[this,message]{
                appendOccurrence("ENCAIXE_PLANEJADO",message);
            });
        }else{
            const QString message="MUSICA -> MUSICA: SEM encaixe planejado. "
                                  "Confira o perfil na CENTRAL DE MIXAGEM.";
            statusLabel_->setText(message);
            QTimer::singleShot(3000,this,[this,message]{
                appendOccurrence("SEM_ENCAIXE",message);
            });
        }
    };
    airMix_->onMusicDeckState=[this](bool prior,bool incoming){
        const QString message=QString("DECKS 250ms APOS ENTRADA: anterior=%1 | proximo=%2. "
                                      "Estado do Qt; confirmar som ouvindo.")
            .arg(prior?"TOCANDO":"NAO TOCANDO")
            .arg(incoming?"TOCANDO":"NAO TOCANDO");
        statusLabel_->setText(message);
        QTimer::singleShot(3000,this,[this,message]{
            appendOccurrence("DECKS_ENCAIXE",message);
        });
    };
    airMix_->onMusicDeckTelemetry=[this](const QString& message){
        statusLabel_->setText(message);
        // Nao escrever em disco no instante da sobreposicao.
        QTimer::singleShot(2500,this,[this,message]{
            appendOccurrence("ENCAIXE_REAL",message);
        });
    };
    airMix_->onTransitionDetail=[this](const QString& detail){
        QTimer::singleShot(2000,this,[this,detail]{appendOccurrence("ENCAIXE_CONFIGURADO",detail);});
    };
    airMix_->onPrefetchWarning=[this](const QString& warning){
        appendOccurrence("PRE_CARGA",warning);
        statusLabel_->setText("Playlist continua: nova sequencia ainda nao preparada: "+warning);
    };
    airMix_->onComplete=[this]{
        if(!streamId_.isEmpty()){appendOccurrence("STREAMING_ENCERRADO",streamId_);resetStreaming();}
        timeline_.clearQueuedIds();
        // Quando encontra PAUSA ou FIXO, retoma pelo motor operacional. Sem voltar ao inicio.
        if(recoveryHold_||!timeline_.hasStarted())return;
        if(finishPendingFixed(true))return;
        if(!timeline_.next()){
            refreshPlaylist();refreshNowPlaying();
            statusLabel_->setText("FIM DA GRADE — MIXAGEM LAB: nenhum reinicio automatico.");
            return;
        }
        playCurrentOrSkip();
    };
    airMix_->onVoiceIntroMs=[this](const std::string& id){return backgroundIntroForItem(id);};
    airMix_->onVoiceIntro=[this](const std::string& id){if(!dynamic_cast<RemoteAirMixSession*>(airMix_))beginBackgroundIntro(id);};
    airMix_->onVoiceFinished=[this](const std::string& id){
        if(voiceBackground_&&!dynamic_cast<RemoteAirMixSession*>(airMix_))voiceBackground_->finishVoice(toQt(id));
    };
    airMix_->onFailure=[this](const QString& why){ mixSessionFailed(why); };
    if(auto* remote=dynamic_cast<RemoteAirMixSession*>(airMix_)){
        remote->backgroundProfile=[this](const std::string& id){return radioProgramForItem(id);};
        remote->onWorkerExited=[this](const std::string& id){recoverRemoteMixExit(id);};
        remote->onClockStarted=[this](const std::string& id,const QString& minute){
            const auto next=timeline_.upcoming();
            if(!next||next->id!=id||
               (minute=="TTS"?next->type!=ItemType::Tts:!isHoraCertaItem(*next))||!timeline_.next())return false;
            timeline_.clearQueuedIds();mixRevision_=timeline_.revision();
            QTimer::singleShot(0,this,[this,id,minute]{
                appendOccurrence(minute=="TTS"?"TTS_MOTOR":"HORA_CERTA_MOTOR",toQt(id)+" | "+minute);
                sealThroughCurrentBlock();savePlan();if(recoveryCheckpointWriter_)recoveryCheckpointWriter_();
                refreshPlaylist();refreshNowPlaying();updateRds();
            });
            return true;
        };
        remote->onStreamResumed=[this](const QString& previous,std::vector<Item>& items,const std::vector<std::string>& blocks,bool clock){
            const auto current=timeline_.current();
            if(!current||toQt(current->id)!=previous||
               (clock?(!isHoraCertaItem(*current)&&current->type!=ItemType::Tts):streamId_!=previous)||
               items.empty()||items.size()!=blocks.size())return false;
            const auto expected=clock?catarina::mix::afterClockWindow(timeline_,items.size()):catarina::mix::afterStreamWindow(timeline_,items.size());
            if(expected.items.size()!=items.size()||expected.blockIds!=blocks)return false;
            std::vector<std::string> ids;
            for(std::size_t i=0;i<items.size();++i){
                const auto& a=items[i];const auto& b=expected.items[i];
                if(a.id!=b.id||a.path!=b.path||a.type!=b.type||a.code!=b.code)return false;
                ids.push_back(a.id);
            }
            auto probe=timeline_;probe.clearQueuedIds();
            if(!probe.next()||!probe.current()||probe.current()->id!=ids.front()||!probe.protectQueuedIds(ids))return false;
            items=expected.items;timeline_=std::move(probe);mixRevision_=timeline_.revision();
            if(!clock)resetStreaming();fixedWaiting_=false;flexPendingBlock_.clear();flexPendingSlot_.clear();
            QTimer::singleShot(0,this,[this,previous,clock]{
                appendOccurrence(clock?"HORA_CERTA_RETORNO_MOTOR":"STREAMING_RETORNO_MOTOR",previous);
                sealThroughCurrentBlock();savePlan();if(recoveryCheckpointWriter_)recoveryCheckpointWriter_();
                refreshPlaylist();refreshNowPlaying();updateRds();
            });
            return true;
        };
        remote->onFixedStreamWaiting=[this]{statusLabel_->setText("MOTOR AR: aguardando horario FIXO");};
        remote->onStreamConnected=[this]{streamConnected_=true;appendOccurrence("STREAMING_CONECTADO",streamId_);statusLabel_->setText("STREAMING NO AR — motor independente");};
        remote->onStreamFailed=[this](const QString& reason){appendOccurrence("STREAMING_FALHA",streamId_+" | "+reason);statusLabel_->setText("FALHA STREAMING: "+reason);};
        remote->onFlexLimit=[this](const std::string& block,const QString& slot){
            const auto now=QDateTime::currentDateTime();
            const auto active=timeline_.currentBlockId();
            const auto& blocks=timeline_.blocks();
            const auto current=std::find_if(blocks.begin(),blocks.end(),[&](const auto& b){return active&&b.id==*active;});
            const auto found=std::find_if(blocks.begin(),blocks.end(),[&](const auto& b){return b.id==block;});
            if(!timeline_.hasStarted()||current==blocks.end()||found==blocks.end()||current>=found||
               !found->hardStart||!found->flexibleStart||found->items.empty()||
               found->date!=toStd(now.date().toString(Qt::ISODate))||
               slot!=toQt(found->date+"|"+std::to_string(found->minuteOfDay))||
               recordedFixedSlots_.contains(toStd(slot))||!fixedJournalUsable_||!arRouteReady()||
               recoveryHold_||manuallyPaused_||programmedPause_||transitioning_||unsavedChanges_){
                mixSessionFailed("Limite flexível do motor: programação não reconciliada.");return;
            }
            const auto until=fixedMilliseconds(*found);
            const int wait=found->fixedWaitSeconds<0?std::clamp(QSettings().value("fixed/waitSeconds",120).toInt(),0,3600):found->fixedWaitSeconds;
            if(!until||*until>0||!catarina::flexibleMustFire(-*until,wait,false)){
                mixSessionFailed("Limite flexível alterado ou antecipado.");return;
            }
            const auto rigid=catarina::nextFixedTarget(timeline_,toStd(now.date().toString(Qt::ISODate)),
                now.time().msecsSinceStartOfDay(),toStd(lastTriggeredFixedSlot_),recordedFixedSlots_,true);
            if(rigid&&rigid->millisecondsUntil<=0){
                flexPendingBlock_.clear();flexPendingSlot_.clear();
                fireFixedBlock(rigid->blockId,toQt(rigid->slotKey),false);return;
            }
            appendOccurrence("FIXO_FLEX_LIMITE_MOTOR",slot);
            flexPendingBlock_.clear();flexPendingSlot_.clear();
            fireFixedBlock(block,slot,false);
            if(!timeline_.currentBlockId()||*timeline_.currentBlockId()!=block)
                mixSessionFailed("Limite flexível atingido; falha ao confirmar bloco.");
        };
        remote->onFixedAudioStarted=[this](const std::string& block,const QString& slot,std::vector<Item>& items,const std::vector<std::string>& blocks,bool audioFinished){
            const auto expected=catarina::mix::fixedAudioWindow(timeline_,block,items.size());
            if(items.empty()||expected.items.size()!=items.size()||expected.blockIds!=blocks)return false;
            for(std::size_t i=0;i<items.size();++i){
                const auto& a=items[i];const auto& b=expected.items[i];
                if(a.id!=b.id||a.path!=b.path||a.code!=b.code||a.type!=b.type)return false;
            }
            items=expected.items;
            fireFixedBlock(block,slot,audioFinished,QString(),items,blocks);
            const auto current=timeline_.current();
            const auto active=timeline_.currentBlockId();
            return current&&active&&*active==block&&current->id==items.front().id;
        };
        remote->onFixedStreamStarted=[this](const std::string& block,const QString& slot,const QString& streamId){
            fireFixedBlock(block,slot,false,streamId);
            if(!timeline_.currentBlockId()||*timeline_.currentBlockId()!=block||
               !timeline_.current()||toQt(timeline_.current()->id)!=streamId)
                mixSessionFailed("FIXO streaming do motor: falha de reconciliacao.");
        };
        remote->onRigidDue=[this](const std::string& block,const QString& slot){
            const auto now=QDateTime::currentDateTime();
            const auto target=catarina::nextFixedTarget(timeline_,toStd(now.date().toString(Qt::ISODate)),
                now.time().msecsSinceStartOfDay(),toStd(lastTriggeredFixedSlot_),recordedFixedSlots_,true);
            if(!target||target->blockId!=block||toQt(target->slotKey)!=slot||
               target->millisecondsUntil>0||!fixedJournalUsable_||!arRouteReady()||
               recoveryHold_||manuallyPaused_||programmedPause_||transitioning_||unsavedChanges_){
                mixSessionFailed("Motor atingiu limite FIXO; programação não reconciliada. Confira o horário.");
                return;
            }
            appendOccurrence("FIXO_LIMITE_MOTOR",slot);
            flexPendingBlock_.clear();flexPendingSlot_.clear();
            fireFixedBlock(block,slot,false);
            if(!timeline_.currentBlockId()||*timeline_.currentBlockId()!=block)
                mixSessionFailed("Limite FIXO atingido; falha ao confirmar bloco.");
        };
    }

    // HORA CERTA R21Z16: os trechos FR/HORA/MIN pertencem a UMA ocorrencia
    // operacional. O deck pre-carrega todos os arquivos; sobrepoe no MIX SAIDA
    // da vinheta sem avancar a timeline ou alterar o TXT entre trechos.
    horaMix_->onCue=[this](const std::string& clipId)->bool{
        if(!horaCertaActive_ || !timeline_.hasStarted())return false;
        const auto current=timeline_.current();
        if(!current)return false;
        if(!horaCertaNextItemId_.isEmpty() &&
           clipId==toStd(horaCertaNextItemId_)){
            // A proxima musica/VINHETA JA estava na grade e foi pre-carregada
            // como ultimo deck. Avancar o cursor apenas na entrada REAL dela.
            if(horaCertaAdvancedToNext_ || toQt(current->id)!=horaCertaOcorrencia_)return false;
            const auto upcoming=timeline_.upcoming();
            if(!upcoming || upcoming->id!=clipId || !timeline_.next())return false;
            horaCertaAdvancedToNext_=true;
            appendOccurrence("HORA_CERTA_MIX_FINAL",horaCertaOcorrencia_+" -> "+horaCertaNextItemId_);
            QTimer::singleShot(0,this,[this]{
                if(!horaCertaAdvancedToNext_)return;
                refreshPlaylist();refreshNowPlaying();updateRds();
            });
            return true;
        }
        if(horaCertaAdvancedToNext_||toQt(current->id)!=horaCertaOcorrencia_)return false;
        const auto expected=std::string("HCSEG|")+current->id+"|"+
            std::to_string(horaCertaIndex_+1);
        if(clipId!=expected)return false;
        ++horaCertaIndex_;
        return true;
    };
    horaMix_->isSequenceStillSafe=[this]{
        const auto current=timeline_.current();
        return horaCertaActive_ && current &&
            toQt(current->id)==(horaCertaAdvancedToNext_?
                horaCertaNextItemId_:horaCertaOcorrencia_) &&
            arOutput_->device().id()==horaCertaDeviceId_;
    };
    horaMix_->onComplete=[this]{
        if(!horaCertaActive_)return;
        appendOccurrence(horaCertaAdvancedToNext_?"HORA_CERTA_MIX_FINAL_CONCLUIDO":
            "HORA_CERTA_CONCLUIDA",horaCertaOcorrencia_);
        advanceNow();
    };
    horaMix_->onFailure=[this](const QString& reason){
        // Nunca deixar a sequencia em estado ativo apos falha do decoder ou
        // troca de placa. A interface Qt nao deve reenfileirar os mesmos trechos.
        const QString occurrence=horaCertaOcorrencia_;
        appendOccurrence("HORA_CERTA_ERRO_MIX",occurrence+" | "+reason);
        statusLabel_->setText("HORA CERTA: "+reason);
        QTimer::singleShot(0,this,[this,occurrence]{
            if(!horaCertaActive_ || horaCertaOcorrencia_!=occurrence)return;
            if(timeline_.current() &&
               (toQt(timeline_.current()->id)==occurrence ||
                (horaCertaAdvancedToNext_ &&
                 toQt(timeline_.current()->id)==horaCertaNextItemId_)))
                advanceNow();
        });
    };
    horaMix_->onTransitionDetail=[this](const QString& msg){
        appendOccurrence("HORA_CERTA_MIX",msg);
    };


    buildInterface();
    buildConnections();
    voiceBackground_->setMaster(arVolume_->value()/100.0,arOutput_->isMuted());
    refreshDevices();
    loadFixedJournal();
    {QSettings settings;for(int offset=-2;offset<=0;++offset){
        const auto key=QStringLiteral("fixed/history/")+QDate::currentDate().addDays(offset).toString("yyyy-MM-dd");
        for(const auto& id:settings.value(key+"/skipped").toStringList())fixedSkipped_.insert(id);
        for(const auto& id:settings.value(key+"/interrupted").toStringList())fixedInterrupted_.insert(id);
    }}
    // Uma tarefa por vez: exports nunca podem sair de ordem nem bloquear o PLAY.
    txtExportPool_=new QThreadPool(this);
    txtExportPool_->setMaxThreadCount(1);
    txtExportPool_->setThreadPriority(QThread::LowPriority);
    refrainPool_=new QThreadPool(this);refrainPool_->setMaxThreadCount(1);refrainPool_->setThreadPriority(QThread::LowPriority);
    refrainScanTimer_=new QTimer(this);refrainScanTimer_->setInterval(5000);
    connect(refrainScanTimer_,&QTimer::timeout,this,[this]{scanRefrains();});refrainScanTimer_->start();
    manualForecastTimer_=new QTimer(this);manualForecastTimer_->setSingleShot(true);manualForecastTimer_->setInterval(90);
    connect(manualForecastTimer_,&QTimer::timeout,this,[this]{refreshEstimates();refreshFixedIndicator();});
    // A UI da Playlist responde imediatamente a cada mudanca do cue em AR,
    // em timer separado da gravacao de historico. Nao altera o timing do MIX.
    mixUiVisualTimer_=new QTimer(this);
    mixUiVisualTimer_->setSingleShot(true);
    mixUiVisualTimer_->setInterval(0); // agenda apos o tick do motor de audio
    connect(mixUiVisualTimer_, &QTimer::timeout, this, [this]{
        if(timeline_.hasStarted())refreshPlaylist();
        updateRds(); // entrada do novo cue, sem aguardar a gravacao de historico
    });
    mixUiUpdateTimer_=new QTimer(this);
    mixUiUpdateTimer_->setSingleShot(true);
    mixUiUpdateTimer_->setInterval(2600);
    connect(mixUiUpdateTimer_, &QTimer::timeout, this, [this]{
        if(!timeline_.hasStarted())return;
        // Fora da transicao: persistir o bloco executado e atualizar a tabela.
        sealThroughCurrentBlock();
        refreshPlaylist();
        refreshNowPlaying();
    });
    txtExportTimer_=new QTimer(this);
    txtExportTimer_->setSingleShot(true);
    txtExportTimer_->setInterval(8000); // aguarda 8s desde a ULTIMA edicao; nao afeta o motor
    connect(txtExportTimer_, &QTimer::timeout, this, [this]{writeLoadedTxtExport();});
    readPlan();
    automaticVoicesTimer_=new QTimer(this);
    automaticVoicesTimer_->setInterval(7000); // observar tamanho + data modificacao 2 vezes
    connect(automaticVoicesTimer_,&QTimer::timeout,this,[this]{scanAutomaticVoices();});
    if(!timeline_.blocks().empty() && !unsavedChanges_){
        scheduleLoadedTxtExport();
        // Check sources before creating a missing daily file, never re-export
        // yesterday's stale timeline before the model has been reconciled.
        QTimer::singleShot(2000,this,[this]{checkExternalTxt();});
    }
    refreshPlaylist();
    refreshNowPlaying();
    updateRds(); // cria RDS/RDS.txt mesmo antes da primeira musica
    // Login APÓS construir a interface; autenticar nao toca em arPlayer_/airMix_/timeline_.
    QTimer::singleShot(0,this,[this]{
        if(CatarinaUsers::name().isEmpty()&&!CatarinaUsers::initialLogin(this)){
            QCoreApplication::quit();return;
        }
        applyUserAccess();
        QTimer::singleShot(0,this,[this]{checkExternalTxt();});
        if(automaticVoicesTimer_)automaticVoicesTimer_->start();
        QTimer::singleShot(2000,this,[this]{scanAutomaticVoices();});
    });
    if(!unsavedChanges_ && fixedJournalUsable_)
        statusLabel_->setText("V0.17: transicoes na playlist operativa disponiveis para validacao em saida AR isolada.");
    else if(!fixedJournalUsable_)
        statusLabel_->setText("FIXO BLOQUEADO: registro persistente invalido ou indisponivel.");
    auto* audioFxTimer=new QTimer(this);audioFxTimer->setInterval(30000);
    auto scanAudioFx=[this]{
        // Prepare upcoming speech as well as long recordings, not just hour-long items.
        QStringList priority,longFiles;const auto now=QDateTime::currentDateTime();
        for(const auto& block:timeline_.blocks()){
            const QDateTime at(QDate::fromString(toQt(block.date),Qt::ISODate),QTime(block.minuteOfDay/60,block.minuteOfDay%60));
            if(!at.isValid()||now.secsTo(at)<-1800||now.secsTo(at)>21600)continue;
            for(const auto& item:block.items){if(item.path.empty()||item.type==ItemType::Txt||item.type==ItemType::Pause||catarina::streaming::isItem(item))continue;
                const auto path=toQt(item.path);if(item.durationSeconds>=600&&!longFiles.contains(path)&&longFiles.size()<8)longFiles.append(path);
                if(now.secsTo(at)<=3600&&!priority.contains(path)&&priority.size()<24)priority.append(path);}
        }
        for(const auto& path:longFiles)if(!priority.contains(path))priority.append(path);
        catarina::processing::scan(priority);
    };
    connect(audioFxTimer,&QTimer::timeout,this,scanAudioFx);audioFxTimer->start();
    QTimer::singleShot(5000,this,scanAudioFx);
    auto* audioFxReadyTimer=new QTimer(this);audioFxReadyTimer->setInterval(5000);
    connect(audioFxReadyTimer,&QTimer::timeout,this,[this,seen=quint64(0)]() mutable {
        const auto epoch=catarina::processing::readyEpoch().load();if(epoch==seen){updateLastPlayedFooter();return;}
        // Never reload a started deck or a cue about to overlap. Try later if busy.
        if(!airMix_||airMix_->checkProcessedFuture()){seen=epoch;updateLastPlayedFooter();}
    });audioFxReadyTimer->start();
    connect(qApp,&QCoreApplication::aboutToQuit,this,[]{catarina::processing::stopping().store(true);});
    automaticBackupTimer_=new QTimer(this);
    automaticBackupTimer_->setInterval(60000); // apenas agenda; copia e SHA em worker
    connect(automaticBackupTimer_,&QTimer::timeout,this,[this]{attemptAutomaticBackup();});
    automaticBackupTimer_->start();
    // Low-cost GUI heartbeat. Disk log only for a measured slow interval.
    auto* heartbeat=new QTimer(this);
    heartbeat->setTimerType(Qt::PreciseTimer);heartbeat->setInterval(1000);
    performanceMonitor_.startHeartbeat();
    connect(heartbeat,&QTimer::timeout,this,[this]{
        const auto window=performanceMonitor_.heartbeat();
        if(window.delayMs>=250){
            QStringList peaks;
            for(std::size_t i=0;i<catarina::performance::count;++i){
                if(window.peaks[i]<20)continue;
                peaks<<catarina::performance::operationName(static_cast<catarina::performance::Operation>(i))+
                    QString("=%1ms").arg(window.peaks[i],0,'f',1);
            }
            appendOccurrence("PERF_INTERFACE",QString("atraso=%1ms | picos medidos na janela (nao somar): %2")
                .arg(window.delayMs,0,'f',1).arg(peaks.isEmpty()?QString("nenhum >=20ms"):peaks.join("; ")));
        }
        observeLegacyMirror();
    });
    heartbeat->start();
}

MainWindow::~MainWindow() {
    cancelDurationProbe();
    resetStreaming();
    if(refrainScanTimer_)refrainScanTimer_->stop();
    pendingRefrainJob_={};if(refrainCancel_)refrainCancel_->store(true);
    if(refrainPool_)refrainPool_->waitForDone();
    if(mixUiUpdateTimer_ && mixUiUpdateTimer_->isActive()){
        mixUiUpdateTimer_->stop();
        if(timeline_.hasStarted())sealThroughCurrentBlock();
    }
    // Sem perder a ultima edicao no TXT de comprovacao ao fechar o Catarina.
    // O salvamento oficial sempre foi confirmado em savePlan().
    if(txtExportTimer_ && txtExportTimer_->isActive()){
        txtExportTimer_->stop();
        writeLoadedTxtExport();
    }
    if(txtExportPool_)txtExportPool_->waitForDone();
    flushLegacyMirror();
}

QString MainWindow::fixedJournalPath() const {
    return QFileInfo(storagePath()).absolutePath()+"/fixos_executados_v1.json";
}

void MainWindow::appendOccurrence(const QString& category, const QString& detail) {
    const QString dir=QFileInfo(storagePath()).absolutePath();
    QFile f(dir+"/ocorrencias_v099.log");
    if(!f.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text))return;
    const QString line=QDateTime::currentDateTime().toString(Qt::ISODateWithMs)+
        " | "+category+" | "+detail.simplified().left(400)+"\n";
    f.write(line.toUtf8());
}

bool MainWindow::loadFixedJournal() {
    QString error;
    fixedJournalUsable_=FixoJournal::load(fixedJournalPath(),recordedFixedSlots_,error);
    if(!fixedJournalUsable_) {
        QMessageBox::critical(this,"FIXO — REGISTRO PROTEGIDO",
            "Nao foi possivel verificar o registro dos FIXOS. Disparos automaticos "
            "bloqueados. Nao apague o arquivo: "+error);
    }
    return fixedJournalUsable_;
}

bool MainWindow::reserveFixedSlot(const QString& slot, const QString& blockId,
                                  const QString& reason) {
    if(!fixedJournalUsable_)return false;
    if(recordedFixedSlots_.contains(toStd(slot)))return true;
    QString error;
    if(!FixoJournal::reserve(fixedJournalPath(),slot,blockId,reason,
                             recordedFixedSlots_,error)) {
        statusLabel_->setText("FIXO NÃO DISPARADO: "+error);
        appendOccurrence("FIXO_ERRO",slot+" "+error);
        if(error.contains("invalido",Qt::CaseInsensitive) ||
           error.contains("duplicado",Qt::CaseInsensitive))fixedJournalUsable_=false;
        return false;
    }
    appendOccurrence("FIXO_RESERVADO",slot+" ("+reason+") bloco "+blockId);
    return true;
}

void MainWindow::showOccurrences() {
    QDialog dialog(this);
    dialog.setWindowTitle("CATARINA FM — OCORRÊNCIAS DO SISTEMA V0.15.0");
    dialog.resize(820,520);
    auto* layout=new QVBoxLayout(&dialog);
    auto* note=new QLabel("Registro de eventos do laboratório. Falhas de salvamento "
                          "do log não interrompem o áudio.");
    layout->addWidget(note);
    auto* content=new QPlainTextEdit;
    content->setReadOnly(true);
    const QString file=QFileInfo(storagePath()).absolutePath()+"/ocorrencias_v099.log";
    QFile f(file);
    if(f.open(QIODevice::ReadOnly)) {
        if(f.size()>512*1024)f.seek(f.size()-512*1024);
        content->setPlainText(QString::fromUtf8(f.readAll()));
    }
    else content->setPlainText("Sem ocorrências registradas nesta versão.");
    layout->addWidget(content);
    auto* close=new QPushButton("FECHAR");
    layout->addWidget(close);
    connect(close,&QPushButton::clicked,&dialog,&QDialog::accept);
    dialog.exec();
}

void MainWindow::buildInterface() {
    auto* root = new QWidget;
    auto* vertical = new QVBoxLayout(root);
    vertical->setContentsMargins(7, 5, 7, 5);
    vertical->setSpacing(3);
    buildPlayerArea();
    vertical->addWidget(playerPanel_, 0);  // R21L: sem tarja redundante em cima do Estúdio

    // R21S: todas as acoes, inclusive PAUSA, TXT, CENTRALIZAR e EXCLUIR,
    // sao criadas uma unica vez na barra visual configuravel.

    buildCenterArea();
    applyPlaylistAppearance();
    vertical->addWidget(studioHost_, 1);
    buildMixerArea();
    buildSettingsWindow();
    QSettings saved;
    const QByteArray state=saved.value("studio/painel_estado").toByteArray();
    const bool restored=!state.isEmpty()&&studioHost_->restoreState(state,1);
    panelsLocked_=saved.value("studio/painel_travado",true).toBool();
    setPanelsLocked(panelsLocked_);
    if(!restored)QTimer::singleShot(0,this,[this]{resetPanelLayout();});

    statusLabel_ = new QLabel;
    statusLabel_->setStyleSheet("color:#ffcd83; padding:3px;");
    vertical->addWidget(statusLabel_);
    statusLabel_->hide(); // Apenas avisos críticos aparecerão nesta área.

    setCentralWidget(root);
    applyStudioVisual();
}

void MainWindow::applyStudioVisual(){
    using namespace catarina::visual;
    const QSettings s;const auto t=base(s);
    const auto bg=color(s,"visual/fundo",t.bg), panel=color(s,"visual/painel",t.panel),
        fg=color(s,"visual/texto",t.text), header=color(s,"visual/cabecalho",t.header);
    QString css=kStyle;
    const QList<QPair<QString,QString>> changes={{"#151b24",bg},{"#111720",bg},
        {"#e6ebf3",fg},{"#dfeaf5",fg},{"#dce6f0",fg},{"#94c0e7",t.muted},
        {"#1b2430",panel},{"#1b2634",panel},{"#222e3b",t.alternate},
        {"#273544",header},{"#293747",header},{"#202b38",panel},{"#334355",t.border},
        {"#344354",t.border},{"#425266",t.border},{"#344050",t.border},{"#355a78",t.selection}};
    if(themeId(s)!="original"||s.contains("visual/fundo")||s.contains("visual/painel")||s.contains("visual/texto")||s.contains("visual/cabecalho"))
        for(const auto& c:changes)css.replace(c.first,c.second);
    setStyleSheet(css);
    if(studioHost_){studioHost_->setStyleSheet(QString("QDockWidget{font-weight:700;color:%1;}QDockWidget::title{background:%2;padding:6px 10px;text-align:left;}")
        .arg(themeId(s)=="original"?QString("#afd8f6"):fg,header));}
    if(topHeader_){
        QList<QWidget*> widgets=topHeader_->findChildren<QWidget*>();widgets.prepend(topHeader_);
        for(auto* w:widgets){
            if(w->styleSheet().isEmpty()&&!w->property("visualBaseCss").isValid())continue;
            if(!w->property("visualBaseCss").isValid())w->setProperty("visualBaseCss",w->styleSheet());
            QString local=w->property("visualBaseCss").toString();
            if(themeId(s)!="original"||s.contains("visual/texto")||s.contains("visual/painel")){
                for(const QString key:{QString("#1c3146"),QString("#24465c"),QString("#203548")})local.replace(key,panel);
                for(const QString key:{QString("#f1f8ff"),QString("#fff4e5"),QString("#f9fcff"),QString("#f3fbff"),QString("#d7eafe"),QString("#9fd1e2"),QString("#a8c9db"),QString("#a1c9df")})local.replace(key,fg);
            }
            if(w->styleSheet()!=local)w->setStyleSheet(local);
        }
    }
    if(studioCommandBar_)studioCommandBar_->applyAppearance();
    if(libraryPanel_)libraryPanel_->applyCommandAppearance();
    if(quickBoard_)quickBoard_->applyAppearance();
    if(ttsShortcuts_)ttsShortcuts_->applyAppearance();
    if(premiumWaveform_)premiumWaveform_->applyAppearance();
    applyPlaylistAppearance();
}

void MainWindow::buildPlayerArea() {
    playerPanel_=new QWidget(this);
    playerPanel_->setObjectName("premiumStudioRoot");
    auto* layout=new QVBoxLayout(playerPanel_);
    layout->setContentsMargins(5,3,5,2);layout->setSpacing(4);

    // R21Z18C: faixa superior compacta, com altura configuravel sem mexer na waveform.
    topHeader_=new QWidget(playerPanel_);
    auto* topRow=new QHBoxLayout(topHeader_);
    topRow->setSpacing(5);
    topRow->setContentsMargins(1,0,1,0);

    brandBox_=new QFrame(topHeader_);
    auto* brandBox=brandBox_;
    brandBox->setStyleSheet("QFrame{background:transparent;border:0;} QFrame QLabel{background:transparent;border:0;}");
    auto* brandRow=new QHBoxLayout(brandBox);
    brandRow->setContentsMargins(1,0,1,0);brandRow->setSpacing(0);
    // R21U: marca e nome partilham o MESMO eixo central.
    // O mixer e o cadeado ficam na Central de Ajustes: apenas a engrenagem no topo.
    auto* brandStack=new QVBoxLayout;
    brandStack->setContentsMargins(0,0,0,0);
    brandStack->setSpacing(2);
    studioLogo_=new QLabel(playerPanel_);
    studioLogo_->setFixedSize(265,68);
    studioLogo_->setAlignment(Qt::AlignHCenter|Qt::AlignVCenter);
    brandStack->addWidget(studioLogo_,0,Qt::AlignHCenter);
    title_=new QLabel("CATARINA AUTOMAÇÃO FM",playerPanel_);
    title_->setObjectName("brand");
    title_->setFixedWidth(265);
    title_->setAlignment(Qt::AlignHCenter|Qt::AlignVCenter);
    title_->setStyleSheet("color:#f1f8ff;font-weight:900;font-size:11px;letter-spacing:.2px;");
    brandStack->addWidget(title_,0,Qt::AlignHCenter);
    brandRow->addLayout(brandStack,1);
    countsLabel_=new QLabel(this);countsLabel_->hide();
    topRow->addWidget(brandBox,0,Qt::AlignVCenter);

    // Medicao L/R alimentada exclusivamente pelos players vinculados ao AR;
    // nao conecta prePlayer_, buttonsPlayer_ ou previewBackground_.
    studioVu_=new StudioVuMeter(topHeader_);
    studioVu_->setModel(QSettings().value("studio/vu_modelo",0).toInt());
    topRow->addWidget(studioVu_,0,Qt::AlignVCenter);
    arVuAnalyzer_=new AirVuAnalyzer(studioVu_,this);
    arVuAnalyzer_->attach(arPlayer_,arOutput_);
    arVuAnalyzer_->remoteReadings=[this]{
        if(auto* remote=dynamic_cast<RemoteAirMixSession*>(airMix_);remote&&remote->active())
            return remote->freshArVu();
        return streamFx_?streamFx_->vuReadings():QJsonObject{};
    };
    const auto attachArPlayer=[this](QMediaPlayer* player,QAudioOutput* output){
        if(arVuAnalyzer_)arVuAnalyzer_->attach(player,output);
        connect(player,&QMediaPlayer::sourceChanged,this,[this](const QUrl& url){
            appendOccurrence("DECODER_GUI",QString("DECK_BG_HC_LOCAL | ")+(url.isEmpty()?QString("limpo"):
                (url.isLocalFile()?QFileInfo(url.toLocalFile()).fileName():QString("stream"))));
        });
    };
    airMix_->onPlayerCreated=attachArPlayer;
    horaMix_->onPlayerCreated=attachArPlayer;
    voiceBackground_->onPlayerCreated=attachArPlayer;

    auto* cards=new QHBoxLayout;
    cards->setSpacing(5);
    struct MetricCardRef{QFrame* card=nullptr; QLabel* value=nullptr; QLabel* clock=nullptr;};
    auto makeCard=[this](const QString& caption,const QString& accent){
        MetricCardRef ref;
        ref.card=new QFrame(playerPanel_);
        ref.card->setObjectName("premiumMetricCard");
        ref.card->setMinimumHeight(66);
        ref.card->setMinimumWidth(118);
        ref.card->setStyleSheet(QString("QFrame#premiumMetricCard{background:#1c3146;border:1px solid %1;border-radius:11px;}"
            "QFrame#premiumMetricCard QLabel{background:transparent;border:0;}").arg(accent));
        auto* column=new QVBoxLayout(ref.card);
        column->setContentsMargins(5,3,5,3);column->setSpacing(2);
        auto* tag=new QLabel(caption,ref.card);
        tag->setStyleSheet("color:#9fd1e2;font-size:9px;font-weight:800;");
        tag->setAlignment(Qt::AlignHCenter|Qt::AlignVCenter);
        column->addWidget(tag);
        if(caption.contains("PRÓXIMA PAUSA"))premiumPauseCaption_=tag;
        ref.value=new QLabel("--:--:--",ref.card);
        ref.value->setAlignment(Qt::AlignHCenter|Qt::AlignVCenter);
        ref.value->setStyleSheet("color:#fff4e5;font-size:21px;font-weight:900;");
        ref.value->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        column->addWidget(ref.value,1);
        if(caption.contains("PRÓXIMA PAUSA") || caption.contains("PRÓXIMO BLOCO")){
            ref.clock=new QLabel("PREVISÃO  —",ref.card);
            ref.clock->setObjectName("metricForecastClock");
            ref.clock->setStyleSheet("color:#a8c9db;font-weight:800;font-size:9px;");
            ref.clock->setAlignment(Qt::AlignHCenter|Qt::AlignVCenter);
            ref.clock->setToolTip("Horário previsto de entrada, atualizado pela programação corrida.");
            column->addWidget(ref.clock);
        }
        return ref;
    };
    const auto currentMetric=makeCard("●  EM EXECUÇÃO","#ffa45b");
    currentMetric.card->setProperty("moduleKey","current");currentLabel_=currentMetric.value; cards->addWidget(currentMetric.card,2);
    elapsedLabel_=new QLabel(playerPanel_);elapsedLabel_->hide();
    const auto upcomingMetric=makeCard("⏭  PRÓXIMO ÁUDIO","#4bd5ad");
    upcomingMetric.card->setProperty("moduleKey","next");upcomingLabel_=upcomingMetric.value; premiumNextEta_=upcomingLabel_; cards->addWidget(upcomingMetric.card,2);
    const auto pauseMetric=makeCard("Ⅱ  PRÓXIMA PAUSA","#dfb26d");
    pauseMetric.card->setProperty("moduleKey","pauseEta");premiumPauseEta_=pauseMetric.value; premiumPauseClock_=pauseMetric.clock; cards->addWidget(pauseMetric.card,2);
    nextPauseLabel_=new QLabel(playerPanel_);nextPauseLabel_->hide();
    const auto blockMetric=makeCard("▤  PRÓXIMO BLOCO","#70b7f6");
    blockMetric.card->setProperty("moduleKey","blockEta");premiumBlockEta_=blockMetric.value; premiumBlockClock_=blockMetric.clock; cards->addWidget(blockMetric.card,2);
    attachAudioCardContextMenu(currentMetric.card,true);
    attachAudioCardContextMenu(upcomingMetric.card,false);
    topRow->addLayout(cards,5);
    // R21Z18D: cartão clicável, alimentado pela Programação da Rádio.
    // Nunca interfere no cursor NO AR, só observa a Playlist carregada.
    punctualityPanel_=new PunctualityPanel(topHeader_);
    punctualityPanel_->setFixedWidth(132);
    punctualityPanel_->onHorizonChange=[this](int){refreshEstimates();};
    punctualityPanel_->onProgramSettingsChange=[this]{refreshEstimates();};
    topRow->addWidget(punctualityPanel_,0,Qt::AlignVCenter);

    // Meteorologia integrada ao cabecalho, sem fundo, moldura ou sobreposicao.
    // Altura total de 84 px: compatível com a menor altura configurável do topo.
    auto* weatherCard=new QFrame(topHeader_);
    weatherCard->setObjectName("studioWeatherCard");
    weatherCard_=weatherCard;
    weatherCard->setFixedSize(200,84);
    weatherCard->setStyleSheet("QFrame#studioWeatherCard{background:transparent;border:0;}"
        "QFrame#studioWeatherCard QLabel{background:transparent;border:0;padding:0;}");
    auto* weatherBox=new QVBoxLayout(weatherCard);
    weatherBox->setContentsMargins(3,0,3,0);weatherBox->setSpacing(0);
    auto makeWeatherLabel=[weatherCard](const QString& text,const QString& style,int height){
        auto* label=new QLabel(text,weatherCard);
        label->setStyleSheet(style);label->setTextFormat(Qt::PlainText);
        label->setAlignment(Qt::AlignLeft|Qt::AlignVCenter);
        label->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
        label->setFixedHeight(height);label->setWordWrap(false);
        return label;
    };
    studioWeatherCity_=makeWeatherLabel("SÃO JOÃO DO SUL / SC","color:#a9d7e9;font-size:8px;font-weight:600;",12);
    weatherBox->addWidget(studioWeatherCity_);
    auto* weatherTop=new QHBoxLayout;
    weatherTop->setContentsMargins(0,0,0,0);weatherTop->setSpacing(4);
    // A API ainda não possui uma tabela de símbolos validada no Catarina.
    // Sem ícone confirmado, não exibir sol/nuvem que possa sugerir condição errada.
    studioWeatherIcon_=new QLabel(weatherCard);
    studioWeatherIcon_->setFixedSize(24,24);
    studioWeatherIcon_->setAlignment(Qt::AlignCenter);
    studioWeatherIcon_->hide();
    weatherTop->addWidget(studioWeatherIcon_,0,Qt::AlignVCenter);
    studioWeather_=makeWeatherLabel("—°C","color:#ffe1a3;font-size:31px;font-weight:900;",34);
    studioWeather_->setMinimumWidth(85);
    weatherTop->addWidget(studioWeather_,1);
    studioWeatherCondition_=makeWeatherLabel("","color:#e0edf6;font-size:11px;font-weight:700;",32);
    studioWeatherCondition_->setTextFormat(Qt::RichText);
    studioWeatherCondition_->setMinimumWidth(55);
    weatherTop->addWidget(studioWeatherCondition_,1);
    weatherBox->addLayout(weatherTop);
    studioWeatherDaily_=makeWeatherLabel("SEM DADOS","color:#d6ebfa;font-size:10px;font-weight:700;",12);
    weatherBox->addWidget(studioWeatherDaily_);
    studioWeatherRain_=makeWeatherLabel("","color:#a9d7e9;font-size:10px;font-weight:700;",12);
    weatherBox->addWidget(studioWeatherRain_);
    auto* moonRow=new QHBoxLayout;
    moonRow->setContentsMargins(0,0,0,0);moonRow->setSpacing(3);
    studioMoonIcon_=new QLabel(weatherCard);
    studioMoonIcon_->setFixedSize(14,14);
    studioMoonIcon_->setAlignment(Qt::AlignCenter);
    moonRow->addWidget(studioMoonIcon_,0,Qt::AlignVCenter);
    studioMoonPhase_=makeWeatherLabel("LUA","color:#cde5f2;font-size:9px;font-weight:600;",14);
    moonRow->addWidget(studioMoonPhase_,1);
    studioWeatherSource_=makeWeatherLabel("","color:#a0b9c8;font-size:9px;",14);
    studioWeatherSource_->setFixedWidth(90);
    studioWeatherSource_->setAlignment(Qt::AlignRight|Qt::AlignVCenter);
    studioWeatherSource_->hide();
    moonRow->addWidget(studioWeatherSource_);
    weatherBox->addLayout(moonRow);
    topRow->addWidget(weatherCard,0,Qt::AlignVCenter);

    auto* clockBox=new QVBoxLayout;
    clockBox->setContentsMargins(1,0,1,0);clockBox->setSpacing(0);
    studioDateLabel_=new QLabel(playerPanel_);
    studioDateLabel_->setAlignment(Qt::AlignHCenter|Qt::AlignVCenter);
    studioDateLabel_->setStyleSheet("background:transparent;color:#a1c9df;font-size:12px;font-weight:700;");
    studioDateLabel_->setWordWrap(true);
    studioDateLabel_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    clockBox->addWidget(studioDateLabel_);
    studioClock_=new QLabel("00:00:00",playerPanel_);
    studioClock_->setAlignment(Qt::AlignHCenter|Qt::AlignVCenter);
    studioClock_->setStyleSheet("background:transparent;color:#f9fcff;font-size:37px;font-weight:900;");
    studioClock_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Expanding);
    clockBox->addWidget(studioClock_,1);
    auto* clockWrapper=new QWidget(playerPanel_);
    clockWrapper_=clockWrapper;
    clockWrapper->setFixedWidth(175);
    clockWrapper->setLayout(clockBox);
    topRow->addWidget(clockWrapper,0);
    auto* adminTools=new QHBoxLayout;
    adminTools->setContentsMargins(0,0,0,0);adminTools->setSpacing(3);
    userSwitchButton_=new QPushButton("Admin ▾",topHeader_);
    userSwitchButton_->setFixedWidth(79);
    userSwitchButton_->setFixedHeight(33);
    userSwitchButton_->setToolTip("Trocar de operador sem interromper o áudio NO AR");
    userSwitchButton_->setStyleSheet("QPushButton{background:#24465c;color:#f3fbff;border:1px solid #4d8fb3;border-radius:7px;font-weight:800;padding:2px;}QPushButton:hover{background:#30677f;}");
    connect(userSwitchButton_,&QPushButton::clicked,this,[this]{showUserMenu();});
    settingsButton_=new QPushButton("⚙",topHeader_);
    settingsButton_->setToolTip("Central de Ajustes — acesso do administrador");
    settingsButton_->setFixedSize(33,33);
    settingsButton_->setStyleSheet("QPushButton{background:#203548;color:#d7eafe;border:1px solid #45647d;border-radius:7px;font-size:19px;}QPushButton:hover{background:#325774;}");
    connect(settingsButton_,&QPushButton::clicked,this,[this]{openSettings();});
    auto* refreshUi=new QPushButton("↻",topHeader_);
    refreshUi->setFixedSize(33,33);
    refreshUi->setStyleSheet(settingsButton_->styleSheet());
    refreshUi->setToolTip("Atualizar ou reiniciar a interface sem parar o AR");
    auto* refreshMenu=new QMenu(refreshUi);
    refreshMenu->addAction("Atualizar interface",this,[this]{refreshInterfaceWithoutStoppingAudio();});
    refreshMenu->addAction("Reiniciar interface sem parar o AR",this,[this]{requestInterfaceRestart();});
    refreshUi->setMenu(refreshMenu);
    adminTools->addWidget(refreshUi);adminTools->addWidget(userSwitchButton_);adminTools->addWidget(settingsButton_);
    topRow->addLayout(adminTools,0);
    layout->addWidget(topHeader_,0);
    applyTopHeaderAppearance();

    // A faixa panorâmica carrega o título sobreposto dentro da onda.
    premiumWaveFrame_=new QFrame(playerPanel_);
    premiumWaveFrame_->setObjectName("premiumWaveFrame");
    premiumWaveFrame_->setStyleSheet("QFrame#premiumWaveFrame{background:transparent;border:none;}"
        "QFrame#premiumWaveFrame QLabel{background:transparent;border:0;}");
    auto* waveLayout=new QVBoxLayout(premiumWaveFrame_);
    waveLayout->setContentsMargins(0,0,0,0);waveLayout->setSpacing(0);
    premiumWaveTitle_=new QLabel(premiumWaveFrame_);premiumWaveTitle_->hide();
    premiumWaveInfo_=new QLabel(premiumWaveFrame_);premiumWaveInfo_->hide();
    introLabel_=new QLabel(premiumWaveFrame_);introLabel_->hide();
    premiumWaveform_=new StudioWaveform(premiumWaveFrame_);
    premiumWaveform_->setPanelHeight(QSettings().value("studio/wave_altura",180).toInt());
    waveLayout->addWidget(premiumWaveform_);
    premiumWaveFrame_->setVisible(QSettings().value("studio/wave_visivel",true).toBool());
    layout->addWidget(premiumWaveFrame_);
    attachAudioCardContextMenu(premiumWaveFrame_,true);

    fixedAlertPanel_=new QWidget(playerPanel_);
    nextFixedLabel_=new QLabel(fixedAlertPanel_);
    nextFixedLabel_->setObjectName("fixedIndicator");nextFixedLabel_->setWordWrap(true);
    locateFixedButton_=new QPushButton("LOCALIZAR",fixedAlertPanel_);
    auto* fixedRow=new QHBoxLayout(fixedAlertPanel_);fixedRow->setContentsMargins(0,0,0,0);
    fixedRow->addWidget(nextFixedLabel_,1);fixedRow->addWidget(locateFixedButton_);
    layout->addWidget(fixedAlertPanel_);fixedAlertPanel_->hide();
    locateFixedButton_->setEnabled(false);
    connect(locateFixedButton_,&QPushButton::clicked,this,[this]{locateNextFixedBlock();});

    progress_=new QProgressBar;
    progress_->setMaximum(1000);progress_->setValue(0);progress_->setTextVisible(false);
    progress_->setVisible(false); // Mantido para os contadores da grade; onda substitui a barra.
    layout->addWidget(progress_);

    // R21S - uma unica barra de icones, com rolagem horizontal quando estreita.
    // Eventos encaminhados para os metodos existentes; nenhuma regra da Timeline muda.
    studioCommandBar_=new StudioCommandBar(playerPanel_);
    playButton_=studioCommandBar_->add("play",[this]{positionAndPlay();});
    pauseButton_=studioCommandBar_->add("pause",[this]{togglePause();});
    studioCommandBar_->add("next",[this]{advance(true);});
    studioCommandBar_->add("stop",[this]{requestStopOnAir();});
    studioCommandBar_->add("volume",[this]{openSettings(0);});
    studioCommandBar_->add("up",[this]{moveSelected(true);});
    studioCommandBar_->add("down",[this]{moveSelected(false);});
    studioCommandBar_->add("audio",[this]{addFilesToSelectedBlock();});
    studioCommandBar_->add("insertPause",[this]{addProgrammedPause();});
    // R21U: TXT/Leitura permanece acessível nas Configurações e na aba LEITURA.
    studioCommandBar_->add("center",[this]{centerOnAir();});
    studioCommandBar_->add("delete",[this]{removeSelection();});
    studioCommandBar_->applyAppearance();
    // R21X: nao ocupar toda a largura do Estudio com a barra de comandos.
    // A barra sera anexada exclusivamente a coluna da PLAYLIST no buildCenterArea().
    // Assim Biblioteca e Botoneira aproveitam toda a altura liberada acima.
    mixOnPlay_=new QCheckBox("MIX");
    mixOnPlay_->setToolTip("PADRÃO LIGADO: sobreposições no Mixer, sem fades automaticos. Pare o AR para desativar.");
    mixOnPlay_->setStyleSheet("color:#8ef0bc;font-weight:700;");mixOnPlay_->setChecked(true);
    if(dynamic_cast<RemoteAirMixSession*>(airMix_))
        mixOnPlay_->setToolTip("PLAY principal: mixer em processo CatarinaMotor.exe (modo de desenvolvimento)");
    connect(mixOnPlay_,&QCheckBox::toggled,this,[this](bool enabled){
        if(timeline_.hasStarted()||arPlayer_->playbackState()!=QMediaPlayer::StoppedState||airMix_->active()){
            QSignalBlocker guard(mixOnPlay_);mixOnPlay_->setChecked(!enabled);
            QMessageBox::warning(this,"Modo de mixagem","Para alterar o motor, pressione STOP AR primeiro.");return;
        }
        statusLabel_->setText(enabled?"MIXAGEM AUTOMÁTICA: TODOS OS ÁUDIOS, SEM FADE.":
                                       "MIXAGEM DESLIGADA: player sequencial, somente após STOP AR.");
    });

    auto* timeUpdate=new QTimer(this);
    connect(timeUpdate,&QTimer::timeout,this,[this]{
        const auto now=QDateTime::currentDateTime();
        studioClock_->setText(now.toString("HH:mm:ss"));
        if(studioDateLabel_)studioDateLabel_->setText(
            QLocale(QLocale::Portuguese,QLocale::Brazil).toString(now.date(),"dddd, d 'de' MMMM 'de' yyyy"));
    });timeUpdate->start(250);
    premiumWeather_=new StudioWeather(this);
    premiumWeather_->onUpdate=[this](const QString& display,const QString& status){
        if(status!=premiumWeatherStatus_){
            premiumWeatherStatus_=status;
            appendOccurrence("METEORED",status);
        }
        premiumLastWeatherOnline_=QSettings().value("studio/tempo_online",false).toBool()
            ?display:QString();
        // O segundo argumento pode conter todo o diagnóstico da API.
        // O tooltip do estúdio é gerado exclusivamente pelo resumo compacto.
        refreshStudioBrand();
    };
    QTimer::singleShot(5000,this,[this]{premiumWeather_->refresh();});
    auto* moonTimer=new QTimer(this);
    connect(moonTimer,&QTimer::timeout,this,[this]{refreshMoonAppearance();});
    moonTimer->start(15*60*1000);
    refreshMoonAppearance();
    refreshStudioBrand();
}

void MainWindow::buildCenterArea() {
    studioHost_=new QMainWindow(this);
    studioHost_->setObjectName("CatarinaStudioDockR21");
    studioHost_->setDockNestingEnabled(true);
    studioHost_->setMinimumWidth(0);
    studioHost_->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
    studioHost_->setDockOptions(QMainWindow::AllowNestedDocks|QMainWindow::AnimatedDocks);
    studioHost_->setStyleSheet("QDockWidget{font-weight:700;color:#afd8f6;}"
        "QDockWidget::title{background:#283e53;padding:6px 10px;text-align:left;}");

    // R19: NOVA BIBLIOTECA. Painel isolado do motor e da tabela da playlist.
    // Pastas cadastradas ficam na raiz; nao se cadastra nada na interface operacional.
    libraryPanel_=new LibraryPanel(this);
    libraryPanel_->iconsChanged=[this]{if(playlist_){refreshPlaylist();refreshNowPlaying();}};
    libraryPanel_->pickFolderFile=[this](const QString& folder){return chooseLibraryFolderAudio(folder);};
    libraryPanel_->insertAudio=[this](const QString& file){
        if(playlist_->currentRow()<0){
            QMessageBox::information(this,"Inserir na GRADE","Selecione um bloco da GRADE ou do MAPA antes de inserir.");return;
        }
        insertFilesByDrop({file},playlist_->currentRow(),false);
    };
    libraryPanel_->insertPause=[this]{addProgrammedPause();};
    libraryPanel_->insertHoraCerta=[this](const QString& code){
        if(playlist_->currentRow()<0){
            QMessageBox::information(this,"Hora Certa","Selecione um bloco musical ou comercial na Playlist.");return;
        }
        dropLibraryCommand(code,playlist_->currentRow(),false);
    };
    libraryPanel_->configureStreamingSource=[this](const QString& url){configureStreaming(nullptr,url);};
    libraryPanel_->previewAudio=[this](const QString& file){toggleLibraryPreview(file);};
    libraryPanel_->previewActive=[this](const QString& file){return isLibraryPreviewActive(file);};
    libraryPanel_->playRefrainFor=[this](const QString& file){previewRefrain(file);};
    libraryPanel_->insertRefrainFor=[this](const QString& file){requestRefrainInsert(file);};


    playlist_ = new PlaylistTable;
    playlistIdleTimer_=new QTimer(this);
    playlistIdleTimer_->setSingleShot(true);
    playlistIdleTimer_->setTimerType(Qt::PreciseTimer);
    playlistIdleTimer_->setInterval(30000);
    playlist_->onOperatorActivity=[this]{notePlaylistActivity();};
    connect(playlistIdleTimer_,&QTimer::timeout,this,[this]{
        if(!playlistEditingHold_)return;
        // Nested modal dialogs and active drags must never trigger a visual jump.
        if(playlist_->interactionInProgress() || QApplication::activeModalWidget() || QApplication::activePopupWidget()){
            if(const int seconds=QSettings().value("playlist/holdSeconds",120).toInt();seconds>0)playlistIdleTimer_->start(seconds*1000);else playlistIdleTimer_->stop();return;
        }
        // A rolagem deliberada para o histórico não deve saltar para o AR.
        // A posição padrão continua definida pelo centralizador existente.
        if(timeline_.current()){
            const int top=playlist_->rowAt(0);
            int older=0;
            for(int row=qMax(0,top);row<playlist_->rowCount();++row){
                const auto* c=playlist_->item(row,0);
                if(!c)continue;
                if(c->data(Qt::UserRole+6).toString()=="history")++older;
                if(c->data(Qt::UserRole+2).toString()==toQt(timeline_.current()->id))break;
            }
            if(older>int(catarina::kDefaultPlaylistHistoryItems))return;
            centerOnAir();
        }else clearPlaylistActivity();
    });
    playlist_->setMinimumWidth(0);
    playlist_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Expanding);
    playlist_->onMoveItem = [this](const QString& id,int row,bool after) {
        moveItemByDrop(id,row,after);
    };
    playlist_->onInsertFiles = [this](const QStringList& files,int row,bool after) {
        insertFilesByDrop(files,row,after);
    };
    playlist_->onInsertFolder=[this](const QString& folder,int row,bool after){
        catarina::catalog::FolderRegistry registry;
        std::string error;
        if(registry.load(registeredFoldersFile(),error)){
            for(const auto& entry:registry.folders()){
                if(entry.category!="HORA_CERTA")continue;
                if(QDir::cleanPath(toQt(entry.path)).compare(QDir::cleanPath(folder),Qt::CaseInsensitive)!=0)continue;
                dropLibraryCommand(toQt(entry.code),row,after);
                return;
            }
        }
        const QString file=chooseLibraryFolderAudio(folder);
        if(file.isEmpty()){
            if(statusLabel_)statusLabel_->setText("PASTA: não foi encontrado áudio elegível para sorteio.");
            return;
        }
        insertFilesByDrop({file},row,after);
    };
    playlist_->onInsertCommand=[this](const QString& cmd,int row,bool after){
        dropLibraryCommand(cmd,row,after);
    };
    playlist_->onInsertTts=[this](const QString& cmd,int row,bool after){
        insertTtsCommand(cmd,row,after);
    };
    // R21F: grade limpa de verdade: duracao | nome do arquivo | estado.
    // A coluna 0 continua guardando os IDs da timeline usados no drag/drop,
    // centralizacao, marcadores e selecao; nao alterar os UserRoles.
    playlist_->setColumnCount(4);
    playlist_->setHorizontalHeaderLabels({"ENTRADA PREVISTA", "NOME DO ARQUIVO", "ESTADO", "DURAÇÃO"});
    playlist_->horizontalHeader()->hide(); // sem cabecalho tecnico na operacao
    playlist_->setAlternatingRowColors(true);
    playlist_->setObjectName("gradePlaylistR21H");
    // A aparência da tabela e dos cartões é aplicada por applyPlaylistAppearance().
    playlist_->setSelectionBehavior(QAbstractItemView::SelectRows);
    playlist_->setSelectionMode(QAbstractItemView::SingleSelection);
    playlist_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    playlist_->setIconSize(QSize(16,16));
    playlist_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    playlist_->verticalHeader()->setVisible(true);
    playlist_->setProperty("catarinaMusicHighlight",QSettings().value("regras_musicais/destaque",true).toBool());
    playlist_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Fixed);
    playlist_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    playlist_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Fixed);
    playlist_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Fixed);
    playlist_->setColumnWidth(0,92);  // Horário previsto de entrada, no início da linha.
    playlist_->setColumnWidth(2,82);  // Estado TTS legivel (GERANDO, PRONTO, SEM WAV).
    playlist_->setColumnWidth(3,86);  // Duração útil/original, no final da linha.
    playlist_->onViewportModeChanged=[this]{refreshEstimates();};
    playlist_->onSeekGesture=[this,seekId=std::string{},seekRect=QRect{}](int phase,const QPoint& pos) mutable -> bool {
        if(phase==0){
            seekId.clear();if(!gradeNowProgress_||!QSettings().value("operacao/seek_ar",true).toBool()||!CatarinaUsers::mayOperate())return false;
            const auto current=timeline_.current();if(!current||current->type!=ItemType::Music||!timeline_.hasStarted()||programmedPause_||fixedWaiting_||fixedFading_||transitioning_||horaCertaActive_||!streamId_.isEmpty())return false;
            seekRect=QRect(gradeNowProgress_->mapTo(playlist_->viewport(),QPoint(0,0)),gradeNowProgress_->size());
            if(!seekRect.adjusted(0,-3,0,3).contains(pos))return false;
            seekId=current->id;return true;
        }
        if(seekId.empty())return false;
        const auto current=timeline_.current();
        if(phase==1 && current && current->id==seekId && gradeNowProgress_){
            const int fraction=std::clamp((pos.x()-seekRect.left())*1000/std::max(1,seekRect.width()-1),0,1000);
            gradeNowProgress_->setValue(fraction);
        }
        if(phase==2){
            const auto expected=std::exchange(seekId,std::string{});
            if(!current||current->id!=expected||current->type!=ItemType::Music||!QSettings().value("operacao/seek_ar",true).toBool()||!CatarinaUsers::mayOperate()||programmedPause_||fixedWaiting_||fixedFading_||transitioning_||horaCertaActive_||!streamId_.isEmpty())return true;
            const int fraction=std::clamp((pos.x()-seekRect.left())*1000/std::max(1,seekRect.width()-1),0,1000);
            QString why;
            if(airMix_&&airMix_->active())airMix_->seekCurrentMusic(expected,fraction,why);
            else if(arPlayer_&&arPlayer_->isSeekable()&&matchesDirectSource(toQt(current->path))&&arPlayer_->playbackState()!=QMediaPlayer::StoppedState){
                const auto target=catarina::mix::safeAirSeek(arPlayer_->position(),arPlayer_->duration(),arPlayer_->duration(),fraction,true,false);
                if(target)arPlayer_->setPosition(*target);else why="Posição indisponível perto da transição.";
            }else why="Áudio não permite mudança de posição.";
            if(!why.isEmpty())QToolTip::showText(playlist_->viewport()->mapToGlobal(pos),why,playlist_);
        }
        return true;
    };
    playlist_->verticalHeader()->setDefaultSectionSize(29);
    playlist_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(playlist_, &QTableWidget::cellDoubleClicked, this, [this](int, int) { previewSelected(); });
    connect(playlist_, &QTableWidget::itemSelectionChanged, this, [this]{
        // Atualiza apenas o estilo. Não move a reprodução nem reordena a fila.
        applyPlaylistAppearance();
        updateSelectedTtsPanel();
        updateLastPlayedFooter();
    });
    // These are window-local, not system-global. Never execute from an editor.
    const auto addOperatorShortcut=[this](const QString& id,const QString& fallback,auto action){
        auto* shortcut=new QShortcut(this);
        shortcut->setObjectName("operatorShortcut_"+id);
        shortcut->setContext(Qt::WindowShortcut);
        shortcut->setAutoRepeat(false);
        const auto key=QKeySequence::fromString(QSettings().value("shortcuts/"+id,fallback).toString(),QKeySequence::PortableText);
        if(id=="advance"&&key==QKeySequence(Qt::Key_Return))
            shortcut->setKeys({key,QKeySequence(Qt::Key_Enter)});
        else shortcut->setKey(key);
        connect(shortcut,&QShortcut::activated,this,action);
        auto updateEnabled=[shortcut](QWidget* focused){
            bool editing=false;
            for(QWidget* w=focused;w;w=w->parentWidget()){
                if(qobject_cast<QLineEdit*>(w)||qobject_cast<QTextEdit*>(w)||
                   qobject_cast<QPlainTextEdit*>(w)||qobject_cast<QAbstractSpinBox*>(w)||
                   qobject_cast<QComboBox*>(w)||qobject_cast<QKeySequenceEdit*>(w)){editing=true;break;}
            }
            shortcut->setEnabled(!editing);
        };
        connect(qApp,&QApplication::focusChanged,shortcut,[updateEnabled](QWidget*,QWidget* w){updateEnabled(w);});
        updateEnabled(QApplication::focusWidget());
    };
    addOperatorShortcut("advance","Return",[this]{advance(false);});
    addOperatorShortcut("preview_stop","Esc",[this]{stopLibraryPreview();});
    addOperatorShortcut("center","T",[this]{centerOnAir();});
    addOperatorShortcut("pause","",[this]{togglePause();});
    addOperatorShortcut("advance_fade","",[this]{advance(true);});
    // R21R: Delete remove o item futuro selecionado, somente quando a Playlist
    // (ou seu viewport) está com o foco. Usa a mesma proteção e persistência
    // do botão EXCLUIR: nunca remove o NO AR nem o histórico, e não apaga arquivos.
    auto* deleteShortcut = new QShortcut(QKeySequence(Qt::Key_Delete), playlist_);
    deleteShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(deleteShortcut, &QShortcut::activated, this, [this] { removeSelection(); });
    connect(playlist_, &QWidget::customContextMenuRequested, this, [this](const QPoint& pos) {
        const int row=playlist_->rowAt(pos.y());
        const auto* cell=row>=0?playlist_->item(row,0):nullptr;
        const QString kind=cell?cell->data(Qt::UserRole+6).toString():QString();
        if(kind=="card-now" || kind=="card-next"){
            // O menu usa o áudio que o cartão representa, nunca uma seleção antiga.
            showEmbeddedGradeCardMenu(kind=="card-now",playlist_->viewport()->mapToGlobal(pos));
            return;
        }
        // O menu age no bloco realmente clicado, nao numa selecao antiga.
        if(row>=0 && cell)playlist_->setCurrentCell(row,0);
        QMenu menu(this);
        if(cell && cell->data(Qt::UserRole).toString()=="block"){
            const auto id=toStd(cell->data(Qt::UserRole+1).toString());
            menu.addAction("HORÁRIO NORMAL",this,[this,id]{editFixedRule(id,0);});
            menu.addAction("! FIXO RÍGIDO",this,[this,id]{editFixedRule(id,1);});
            menu.addAction("~ FIXO FLEXÍVEL",this,[this,id]{editFixedRule(id,2);});
            menu.addAction("VOLTAR A SEGUIR O TXT",this,[this,id]{editFixedRule(id,3);});
            menu.addSeparator();
        }
        const std::string selected=selectedItemId();
        const auto selectedIt=[&]() -> const Item* {
            for(const auto& b:timeline_.blocks())for(const auto& i:b.items)
                if(i.id==selected)return &i;
            return nullptr;
        }();
        if(selectedIt && selectedIt->type==ItemType::Tts && CatarinaUsers::mayTts()){
            const QString occurrence=toQt(selectedIt->id);
            const std::string detailsId=selectedIt->id;
            menu.addAction("DETALHES DA LOCUCAO TTS...",this,[this,detailsId]{showTtsDetails(detailsId);});
            menu.addAction("GERAR / ATUALIZAR VOZ TTS",this,[this,occurrence]{
                scanTtsJobs(true,occurrence);
                refreshPlaylist();
            });
            menu.addSeparator();
        }
        const bool active=selectedIt&&isLibraryPreviewActive(toQt(selectedIt->path));
        menu.addAction(active?QStringLiteral("■ PARAR PRÉ-ESCUTA"):QStringLiteral("▶ ESCUTAR NA PRÉ-ESCUTA"),this,[this,selected]{previewTimelineItem(selected);});
        if(selectedIt&&selectedIt->type==ItemType::Music&&!catarina::streaming::isItem(*selectedIt)){
            const auto file=toQt(selectedIt->path);
            menu.addAction("♫ OUVIR REFRÃO",this,[this,file]{previewRefrain(file);});
        }
        menu.addAction("Editar marcadores deste áudio", this, [this] { editMarkersSelected(); });
        menu.addAction("Inserir áudio", this, [this] { addFilesToSelectedBlock(); });
        menu.addAction("Excluir (item)", this, [this] { removeSelection(); });
        menu.addAction("Esvaziar (bloco)", this, [this] { clearSelectedBlock(); });
        const QString blockKey=toQt(selectedBlockId());
        auto undo=recentBlockClears_.find(blockKey);
        if(undo!=recentBlockClears_.end() &&
           (QDateTime::currentDateTimeUtc()>=undo->expiresAt ||
            undo->createdAt.toLocalTime().date()!=QDate::currentDate())){
            recentBlockClears_.erase(undo);
            undo=recentBlockClears_.end();
        }
        QString undoLabel="Restaurar bloco esvaziado (até 5 min)";
        const bool canUndo=undo!=recentBlockClears_.end();
        if(canUndo){
            const qint64 remaining=QDateTime::currentDateTimeUtc().secsTo(undo->expiresAt);
            undoLabel=QString("Restaurar bloco esvaziado (%1:%2 restantes)")
                .arg(remaining/60,2,10,QChar('0'))
                .arg(remaining%60,2,10,QChar('0'));
        }
        auto* undoAction=menu.addAction(undoLabel,this,[this]{restoreRecentlyClearedBlock();});
        undoAction->setEnabled(canUndo);
        menu.addAction("Mover acima", this, [this] { moveSelected(true); });
        menu.addAction("Mover abaixo", this, [this] { moveSelected(false); });
        menu.addAction("Centralizar no ar", this, [this] { centerOnAir(); });
        menu.exec(playlist_->viewport()->mapToGlobal(pos));
    });
    auto* playlistPane=new QWidget;
    auto* playlistPaneLayout=new QVBoxLayout(playlistPane);
    playlistPaneLayout->setContentsMargins(0,0,0,0);
    playlistPane->setMinimumWidth(0);
    playlistPane->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Expanding);
    playlistPaneLayout->setSpacing(0);
    // Barra de PLAY/PAUSAR/PROXIMO/etc acima SOMENTE da Playlist.
    // Nao faz parte da area superior compartilhada: os outros docks sobem.
    // QWidget::addWidget transfere a propriedade visual do playerPanel_
    // para playlistPane, preservando os sinais e callbacks ja cadastrados.
    Q_ASSERT(studioCommandBar_);
    studioCommandBar_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
    playlistPaneLayout->addWidget(studioCommandBar_,0);
    auto* viewControls=new QHBoxLayout;
    // R21U: controles curtos e legíveis, sem cortar palavras no painel estreito.
    auto* holdButton=new QPushButton;
    const QList<int> holdTimes{0,5,10,60,120};
    const auto updateHoldButton=[holdButton]{
        const int seconds=QSettings().value("playlist/holdSeconds",120).toInt();
        holdButton->setText(seconds==0?QString("C OFF"):seconds<60?QString("C %1s").arg(seconds):QString("C %1m").arg(seconds/60));
        holdButton->setToolTip("Retorno automático ao AR após inatividade. Clique para alternar OFF / 5s / 10s / 1min / 2min; AGORA (T) centraliza manualmente.");
    };
    if(!holdTimes.contains(QSettings().value("playlist/holdSeconds",120).toInt()))
        QSettings().setValue("playlist/holdSeconds",120);
    updateHoldButton();
    holdButton->setObjectName("playlistCentralizationButton");
    connect(holdButton,&QPushButton::clicked,this,[this,holdTimes,updateHoldButton]{
        const int old=QSettings().value("playlist/holdSeconds",120).toInt();
        const auto index=holdTimes.indexOf(old);
        const int seconds=holdTimes.at((index+1)%holdTimes.size());
        QSettings().setValue("playlist/holdSeconds",seconds);QSettings().sync();
        updateHoldButton();
        if(playlistIdleTimer_){
            if(seconds==0)playlistIdleTimer_->stop();
            else if(playlistEditingHold_)playlistIdleTimer_->start(seconds*1000);
        }
    });
    auto* goOnAir=new QPushButton("AGORA (T)");
    goOnAir->setToolTip("Centralizar no áudio NO AR / GRADE (atalho T).");
    auto* goHour=new QPushButton("IR À HORA");
    goHour->setToolTip("Consultar qualquer horário de hoje ou as próximas 24h. Com STOP: iniciar daqui.");
    playlistMoreHistoryButton_=new QPushButton("ANT. +25");
    playlistMoreHistoryButton_->setToolTip("Exibir mais 25 itens anteriores, sem alterar o áudio.");
    playlistMoreButton_=new QPushButton("FUT. +1H");
    playlistMoreButton_->setToolTip("Ampliar em 1 hora a visualização futura, sem mexer no AR.");
    for(auto* nav:{goOnAir,goHour,playlistMoreHistoryButton_,playlistMoreButton_,holdButton}){
        nav->setFixedHeight(17);
        nav->setSizePolicy(QSizePolicy::Fixed,QSizePolicy::Fixed);
        nav->setStyleSheet("QPushButton{font-size:10px;font-weight:750;padding:0px 4px;"
            "background:#293f53;color:#d5e7f6;border:1px solid #46637d;border-radius:5px;}"
            "QPushButton:hover{background:#375a73;border-color:#6ab6d3;}");
    }
    viewControls->setContentsMargins(0,0,0,0);
    viewControls->setSpacing(2);
    playlistViewLabel_=new QLabel("",playlistPane);
    playlistViewLabel_->setStyleSheet("color:#a9c1d6;font-size:11px;");
    viewControls->addWidget(goOnAir);
    viewControls->addWidget(holdButton);
    viewControls->addWidget(goHour);
    viewControls->addWidget(playlistMoreHistoryButton_);
    viewControls->addWidget(playlistMoreButton_);
    playlistViewLabel_->hide();  // dados de rolagem apenas internos; sem poluir a Playlist.
    // Próxima revisão de largura: os botões mantêm acesso completo sem impor
    // largura mínima à Playlist. Ao estreitar, a régua de comandos rola sozinha.
    auto* viewControlsWidget=new QWidget(playlistPane);
    viewControlsWidget->setLayout(viewControls);
    viewControlsWidget->setSizePolicy(QSizePolicy::Fixed,QSizePolicy::Fixed);
    auto* viewControlsScroll=new QScrollArea(playlistPane);
    viewControlsScroll->setWidgetResizable(false);
    viewControlsScroll->setWidget(viewControlsWidget);
    viewControlsScroll->setFrameShape(QFrame::NoFrame);
    viewControlsScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    viewControlsScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    viewControlsScroll->setMinimumWidth(0);
    viewControlsScroll->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
    viewControlsScroll->setFrameShape(QFrame::NoFrame);
    viewControlsScroll->setFixedHeight(viewControlsWidget->sizeHint().height());
    playlistPaneLayout->addWidget(viewControlsScroll);

    // Cartões AGORA/PRÓXIMO passam a existir no fluxo da própria tabela,
    // após as linhas históricas. A grade segue sendo uma lista única: os
    // cartões NÃO ficam presos acima da área rolável.
    playlistPaneLayout->addWidget(playlist_,1);
    ttsInfoPanel_=new QFrame(playlistPane);
    ttsInfoPanel_->setObjectName("ttsGradeInfoR62");
    ttsInfoPanel_->setStyleSheet("#ttsGradeInfoR62{background:#18384a;border:1px solid #32768a;border-radius:5px;}"
        "#ttsGradeInfoR62 QLabel{color:#d5eff8;font-size:10px;font-weight:700;}"
        "#ttsGradeInfoR62 QPushButton{background:#27536a;color:#e9f8ff;border:1px solid #478da9;"
        "padding:4px 7px;border-radius:4px;font-size:10px;font-weight:750;}");
    auto* ttsInfoRow=new QHBoxLayout(ttsInfoPanel_);
    ttsInfoRow->setContentsMargins(7,4,7,4);ttsInfoRow->setSpacing(5);
    ttsInfoLine_=new QLabel(ttsInfoPanel_);ttsInfoLine_->setWordWrap(true);
    ttsInfoRow->addWidget(ttsInfoLine_,1);
    auto* ttsListen=new QPushButton("OUVIR",ttsInfoPanel_);
    auto* ttsDetails=new QPushButton("DETALHES",ttsInfoPanel_);
    ttsInfoRow->addWidget(ttsListen);ttsInfoRow->addWidget(ttsDetails);
    connect(ttsListen,&QPushButton::clicked,this,[this]{previewSelected();});
    connect(ttsDetails,&QPushButton::clicked,this,[this]{showTtsDetails(selectedItemId());});
    playlistPaneLayout->addWidget(ttsInfoPanel_);
    ttsInfoPanel_->hide();
    // Uma unica linha discreta no rodape; sem alterar a tabela ou a selecao.
    lastPlayedFooter_=new QLabel(playlistPane);
    lastPlayedFooter_->setObjectName("gradeLastPlayedFooter");
    lastPlayedFooter_->setTextFormat(Qt::PlainText);
    lastPlayedFooter_->setStyleSheet("QLabel#gradeLastPlayedFooter{color:#94adbf;background:transparent;font-size:10px;padding:0 5px;}");
    lastPlayedFooter_->setFixedHeight(15);
    lastPlayedFooter_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
    playlistPaneLayout->addWidget(lastPlayedFooter_);
    connect(goOnAir,&QPushButton::clicked,this,[this]{centerOnAir();});
    connect(goHour,&QPushButton::clicked,this,[this]{openPlaylistHour();});
    connect(playlistMoreHistoryButton_,&QPushButton::clicked,this,[this]{loadMorePlaylistHistory();});
    connect(playlistMoreButton_,&QPushButton::clicked,this,[this]{loadMorePlaylistRows();});


    // R21Q: tres abas independentes, sem botoes fixos. Nenhuma carga dos
    // 12 disparos legados; os antigos arquivos continuam intocados.
    quickBoard_=new QuickBoard(this);
    quickBoard_->activateGrade=[this]{
        // Acionamento seguro: nunca corta audio da playlist em execucao.
        // Quando parado, o PLAY da grade segue as protecoes normais.
        if(!timeline_.hasStarted() || programmedPause_ || manuallyPaused_ ||
           (airMix_->active() && airMix_->paused()) ||
           (!(horaMix_&&horaMix_->active()) && !airMix_->active() &&
             arPlayer_->playbackState()!=QMediaPlayer::PlayingState))
            positionAndPlay();
    };
    quickBoard_->previewActive=[this](const QString& path){return isLibraryPreviewActive(path);};
    quickBoard_->playRefrainFor=[this](const QString& path){previewRefrain(path);};
    quickBoard_->previewAudio=[this](const QString& path){
        if(isLibraryPreviewActive(path)){stopLibraryPreview();statusLabel_->setText("PRÉ-ESCUTA PARADA");}
        else previewLibraryAudio(path);
    };
    quickBoard_->stopPreviewAudio=[this](const QString& path){
        if(isLibraryPreviewActive(path)){stopLibraryPreview();statusLabel_->setText("PRÉ-ESCUTA PARADA");}
    };
    quickBoard_->editMarkers=[this](const QString& path){editMarkersForLibraryAudio(path);};
    auto* quick=quickBoard_;
    // R18: ABA LEITURA no mesmo painel dos botoes; sem tocar na tabela da GRADE.
    auto* tabs=new QTabWidget;tabs->setObjectName("studioModuleTabs");
    tabs->addTab(quick,"BOTÕES");
    auto* readPane=new QWidget;
    auto* readLayout=new QVBoxLayout(readPane);
    // LEITURA enxuta; instruções operacionais nos tooltips.
    auto* txtItems=new LeituraTxtList;
    readLayout->addWidget(txtItems,1);
    auto reloadTxt=[txtItems]{
        txtItems->clear();
        QDir dir(leituraTxtFolder());dir.mkpath(".");
        const auto files=dir.entryInfoList({"*.txt"},QDir::Files,QDir::Name|QDir::IgnoreCase);
        for(const auto& file:files){
            auto* row=new QListWidgetItem(file.fileName(),txtItems);
            row->setData(Qt::UserRole,file.absoluteFilePath());
        }
    };
    auto openTxt=[this,txtItems]{
        if(!CatarinaUsers::mayRead())return;
        const QString file=txtItems->currentItem()?txtItems->currentItem()->data(Qt::UserRole).toString():QString();
        showLeituraMiniPlaylist(this,preOutput_->device(),preVolume_->value()/100.0,
            !preOutput_->device().isNull()&&preOutput_->device().id()!=arOutput_->device().id(),file);
    };
    auto* refreshTxt=new QPushButton("ATUALIZAR LISTA");
    auto* openRead=new QPushButton("ABRIR / CONFIGURAR");
    auto* openReadFolder=new QPushButton("ABRIR PASTA TXT");
    auto* showInAcervo=new QPushButton("MOSTRAR NO ACERVO");
    readLayout->addWidget(refreshTxt);readLayout->addWidget(openRead);
    readLayout->addWidget(showInAcervo);readLayout->addWidget(openReadFolder);
    connect(refreshTxt,&QPushButton::clicked,this,reloadTxt);
    connect(openRead,&QPushButton::clicked,this,openTxt);
    connect(txtItems,&QListWidget::itemDoubleClicked,this,[openTxt](QListWidgetItem*){openTxt();});
    connect(openReadFolder,&QPushButton::clicked,this,[]{
        QDir().mkpath(leituraTxtFolder());
        QDesktopServices::openUrl(QUrl::fromLocalFile(leituraTxtFolder()));
    });
    connect(showInAcervo,&QPushButton::clicked,this,[this]{
        QDir().mkpath(leituraTxtFolder());
        libraryPanel_->openFolder(leituraTxtFolder());
    });
    connect(tabs,&QTabWidget::currentChanged,this,[reloadTxt](int index){if(index==1)reloadTxt();});
    tabs->addTab(readPane,"LEITURA");
    // TTS e apenas um painel de atalhos: as credenciais, prompts e vozes
    // continuam na central V6.5. Nenhuma API e chamada pelo player.
    ttsWorker_=new TtsWorker(this);
    ttsShortcuts_=new TtsShortcuts(tabs);
    ttsShortcuts_->insertCommand=[this](const QString& id){
        if(playlist_->currentRow()<0){
            QMessageBox::information(this,"Inserir TTS na GRADE",
                "Selecione um item futuro da GRADE antes de inserir o comando.");return;
        }
        insertTtsCommand(id,playlist_->currentRow(),false);
    };
    ttsShortcuts_->onSettingsChanged=[this]{scanTtsJobs(true);};
    tabs->addTab(ttsShortcuts_,"TTS");
    connect(tabs,&QTabWidget::currentChanged,this,[this](int index){
        if(index==2&&ttsShortcuts_){ttsShortcuts_->reload();scanTtsJobs();}
    });
    auto* ttsScanTimer=new QTimer(this);ttsScanTimer->setInterval(8000);
    connect(ttsScanTimer,&QTimer::timeout,this,[this]{scanTtsJobs();});
    ttsScanTimer->start();
    reloadTxt();
    auto makeDock=[this](const QString& title,const QString& key,QWidget* contents){
        auto* dock=new QDockWidget(title,studioHost_);
        dock->setObjectName(key);dock->setAllowedAreas(Qt::AllDockWidgetAreas);
        dock->setFeatures(QDockWidget::DockWidgetMovable|QDockWidget::DockWidgetFloatable);
        dock->setWidget(contents);dock->setMinimumWidth(104);
        dock->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Expanding);
        return dock;
    };
    playlistDock_=makeDock("PLAYLIST • GRADE / MAPA","dock_playlist",playlistPane);
    libraryDock_=makeDock("BIBLIOTECA • PRÉ-ESCUTA","dock_biblioteca",libraryPanel_);
    buttonsDock_=makeDock("BOTÕES / LEITURA / TTS","dock_botoes",tabs);
    studioHost_->addDockWidget(Qt::LeftDockWidgetArea,playlistDock_);
    studioHost_->splitDockWidget(playlistDock_,libraryDock_,Qt::Horizontal);
    studioHost_->splitDockWidget(libraryDock_,buttonsDock_,Qt::Horizontal);
    libraryPanel_->stopPreview=[this]{stopLibraryPreview();};
    // Pré-escuta separada do AR: sinalizar qualquer falha do MP3/decodificador.
    connect(prePlayer_,&QMediaPlayer::errorOccurred,this,
        [this](QMediaPlayer::Error error,const QString& why){
            if(error==QMediaPlayer::NoError||!prePlayer_->source().isLocalFile())return;
            const QString file=previewOriginalFile();
            stopLibraryPreview();
            QMessageBox::warning(this,"PRÉ-ESCUTA — ERRO DE ÁUDIO",
                "Não foi possível reproduzir o arquivo:\n"+file+"\n\n"+why+
                "\n\nVerifique o formato e a placa da PRÉ-ESCUTA. A saída AR não foi afetada.");
        });
    connect(prePlayer_,&QMediaPlayer::mediaStatusChanged,this,
        [this](QMediaPlayer::MediaStatus status){
            if(status!=QMediaPlayer::EndOfMedia||previewVoiceId_.isEmpty())return;
            const QString id=previewVoiceId_;
            const auto token=previewVoiceToken_;
            const int tail=previewBackground_->outroFor(id);
            previewBackground_->finishVoice(id);
            QTimer::singleShot(std::max(0,tail),this,[this,token,id]{
                if(previewVoiceToken_!=token||previewVoiceId_!=id)return;
                previewBackground_->stopAll();
                previewVoiceId_.clear();
            });
        });
    libraryPanel_->seekPreview=[this](qint64 ms){if(prePlayer_->source().isValid())prePlayer_->setPosition(ms);};
    libraryPanel_->editMarkers=[this](const QString& path){editMarkersForLibraryAudio(path);};
    libraryPanel_->saveRefrain=[this]{
        if(!prePlayer_->source().isLocalFile()||prePlayer_->duration()<=0)return;
        const auto key=refrainKey(previewOriginalFile());if(key.isEmpty())return;
        QSettings settings;
        settings.setValue(key,prePlayer_->position());settings.remove(key+"_disabled");
        if(settings.value(key+"_end",-1).toLongLong()<=prePlayer_->position())settings.remove(key+"_end");
        if(statusLabel_)statusLabel_->setText("REFRÃO: início salvo neste áudio.");
    };
    libraryPanel_->saveRefrainEnd=[this]{
        if(!prePlayer_->source().isLocalFile()||prePlayer_->duration()<=0)return;
        const auto key=refrainKey(previewOriginalFile());if(key.isEmpty())return;
        QSettings settings;
        const qint64 start=settings.value(key,-1).toLongLong(),end=prePlayer_->position();
        if(start<0||end<=start||end>prePlayer_->duration()){
            statusLabel_->setText("REFRÃO: marque primeiro o início e depois o final.");return;
        }
        settings.setValue(key+"_end",end);
        statusLabel_->setText("REFRÃO: trecho completo salvo neste áudio.");
    };
    libraryPanel_->configureRefrainDuration=[this]{
        QSettings settings;bool ok=false;
        const int seconds=QInputDialog::getInt(this,"REFRÃO","Duração padrão (segundos), quando não há final marcado:",
            settings.value("biblioteca/refrainDurationSeconds",15).toInt(),5,60,1,&ok);
        if(ok)settings.setValue("biblioteca/refrainDurationSeconds",seconds);
    };
    libraryPanel_->clearRefrain=[this]{
        if(!prePlayer_->source().isLocalFile())return;
        const auto key=refrainKey(previewOriginalFile());if(!key.isEmpty()){QSettings settings;settings.remove(key);settings.remove(key+"_end");settings.setValue(key+"_disabled",true);}
    };
    connect(prePlayer_,&QMediaPlayer::seekableChanged,this,[this](bool){startPendingRefrain();});
    connect(prePlayer_,&QMediaPlayer::durationChanged,this,[this](qint64){startPendingRefrain();});
    connect(prePlayer_,&QMediaPlayer::mediaStatusChanged,this,[this](QMediaPlayer::MediaStatus){startPendingRefrain();});
    const auto showPreview=[this]{
        if(!libraryPanel_)return;
        const auto source=prePlayer_->source();
        libraryPanel_->setPreviewState(source.isLocalFile()?previewOriginalFile():QString(),
            prePlayer_->position(),prePlayer_->duration(),
            prePlayer_->playbackState()==QMediaPlayer::PlayingState);
    };
    connect(prePlayer_,&QMediaPlayer::positionChanged,this,[this,showPreview](qint64 position){
        if(activeRefrainEndMs_>=0&&position>=activeRefrainEndMs_){
            stopLibraryPreview();statusLabel_->setText("PRÉ-ESCUTA — REFRÃO FINALIZADO");return;
        }
        showPreview();
    });
    connect(prePlayer_,&QMediaPlayer::mediaStatusChanged,this,[this](QMediaPlayer::MediaStatus status){
        if(status==QMediaPlayer::EndOfMedia&&activeRefrainEndMs_>=0){
            stopLibraryPreview();statusLabel_->setText("PRÉ-ESCUTA — REFRÃO FINALIZADO");
        }
    });
    connect(prePlayer_,&QMediaPlayer::durationChanged,this,[showPreview](qint64){showPreview();});
    connect(prePlayer_,&QMediaPlayer::playbackStateChanged,this,
        [showPreview](QMediaPlayer::PlaybackState){showPreview();});
}

void MainWindow::buildMixerArea() {
    mixerPanel_ = new QWidget;
    auto* mixer = new QVBoxLayout(mixerPanel_);
    mixer->setContentsMargins(3, 3, 3, 3);
    auto addName=[this](QGroupBox* group,QVBoxLayout* rows,int route,const QString& role){
        group->setTitle(catarina::audio_routes::name(route)+" — "+role);
        auto* name=new QLineEdit(catarina::audio_routes::name(route),group);
        name->setMaxLength(36);name->setPlaceholderText("Nome da saída");
        name->setToolTip("Nome personalizável; não altera a função nem o dispositivo");
        rows->addWidget(name);
        connect(name,&QLineEdit::editingFinished,this,[this,name,group,route,role]{
            if(!CatarinaUsers::isAdmin())return;
            auto text=name->text().trimmed();
            if(text.isEmpty())text=catarina::audio_routes::defaultName(route);
            QSettings().setValue(catarina::audio_routes::key(route,"nome"),text);
            name->setText(text);group->setTitle(text+" — "+role);
            if(quickBoard_)quickBoard_->refreshRouteNames();
        });
    };
    auto addChannel = [this,mixer,addName](const QString& role,int route,QSlider*& slider, QComboBox*& device, QAudioOutput* output) {
        auto* group = new QGroupBox;
        auto* rows=new QVBoxLayout(group);
        addName(group,rows,route,role);
        auto* layout = new QHBoxLayout;
        rows->addLayout(layout);
        auto* volumeLabel = new QLabel("VOLUME");
        slider = new QSlider(Qt::Horizontal);
        slider->setRange(0,100);
        slider->setValue(85);
        slider->setMinimumWidth(90);
        device = new QComboBox;
        device->setMinimumWidth(155);
        layout->addWidget(volumeLabel);
        layout->addWidget(slider,1);
        layout->addWidget(device,2);
        auto* mute = new QPushButton("MUTE");
        mute->setCheckable(true);
        mute->setMaximumWidth(65);
        layout->addWidget(mute);
        connect(mute, &QPushButton::toggled, output, &QAudioOutput::setMuted);
        connect(mute,&QPushButton::toggled,this,[this,output](bool){
            if(output==preOutput_ && previewBackground_)
                previewBackground_->setMaster(preVolume_->value()/100.0,output->isMuted());
            if(!quickBoard_)return;
            if(output==arOutput_){updateArQuickRoute();return;}
            const int route=output==arOutput_?0:(output==buttonsOutput_?1:2);
            quickBoard_->setChannelState(route,output->device(),(output==preOutput_?preVolume_:buttonVolume_)->value()/100.0,output->isMuted());
        });
        mixer->addWidget(group);
    };
    addChannel("Programação oficial",0,arVolume_,arDevice_,arOutput_);
    addChannel("Pré-escuta",2,preVolume_,preDevice_,preOutput_);
    addChannel("Botoneira",1,buttonVolume_,buttonDevice_,buttonsOutput_);
    for(int i=0;i<2;++i){
        const int route=i+catarina::audio_routes::firstAux;
        auto* group=new QGroupBox;auto* rows=new QVBoxLayout(group);
        addName(group,rows,route,"Auxiliar / botoneira");
        auto* layout=new QHBoxLayout;rows->addLayout(layout);
        auto* slider=new QSlider(Qt::Horizontal,group);slider->setRange(0,100);
        slider->setValue(QSettings().value(catarina::audio_routes::key(route,"volume"),85).toInt());
        slider->setMinimumWidth(90);auxiliaryVolume_[i]=slider;
        auto* device=new QComboBox(group);device->setMinimumWidth(155);auxiliaryDevice_[i]=device;
        auto* mute=new QPushButton("MUTE",group);mute->setCheckable(true);mute->setMaximumWidth(65);
        mute->setChecked(QSettings().value(catarina::audio_routes::key(route,"mute"),false).toBool());
        auxiliaryMute_[i]=mute;
        layout->addWidget(new QLabel("VOLUME",group));layout->addWidget(slider,1);
        layout->addWidget(device,2);layout->addWidget(mute);mixer->addWidget(group);
        connect(device,&QComboBox::currentIndexChanged,this,[this,i,route,device](int){
            QSettings().setValue(catarina::audio_routes::key(route,"dispositivo"),device->currentData().toByteArray());
            applyAuxiliaryOutput(i);
        });
        connect(slider,&QSlider::valueChanged,this,[this,i,route](int value){
            QSettings().setValue(catarina::audio_routes::key(route,"volume"),value);applyAuxiliaryOutput(i);
        });
        connect(mute,&QPushButton::toggled,this,[this,i,route](bool value){
            QSettings().setValue(catarina::audio_routes::key(route,"mute"),value);applyAuxiliaryOutput(i);
        });
    }
    auto* stopPre = new QPushButton("■ PARAR PRÉ");
    mixer->addWidget(stopPre);
    connect(stopPre,&QPushButton::clicked,this,[this]{stopLibraryPreview();});
}

void MainWindow::stopLibraryPreview(){
    pendingRefrainMs_=-1;
    pendingRefrainEndMs_=-1;
    activeRefrainEndMs_=-1;
    ++previewVoiceToken_; // qualquer introdução/cauda agendada fica cancelada
    previewVoiceId_.clear();
    if(previewBackground_)previewBackground_->stopAll();
    prePlayer_->stop();
    previewOriginal_.clear();
    previewVolumePercent_=100;preOutput_->setVolume(preVolume_->value()/100.0);
    prePlayer_->setSource(QUrl()); // limpa nome e contador, sem atingir o AR
    if(libraryPanel_)libraryPanel_->setPreviewState({},0,0,false);
}
// Cadastro incremental: o arquivo na pasta cadastrada ganha codigo quando e usado.
// Faz somente verificacao de um unico audio; jamais reescaneia toda a pasta no AR.
static bool ensureMarkerAudioRegistered(catarina::catalog::Catalog& catalog,
                                        const QString& path, std::string& recordId, QString& why){
    catarina::catalog::FolderRegistry registry;
    std::string error;
    if(!registry.load(registeredFoldersFile(),error)){
        why=QString::fromStdString(error);return false;
    }
    bool changed=false;
    if(!catalog.ensureMarkerFile(catarinaPathFromQt(path),registry,recordId,changed,error)){
        why=QString::fromStdString(error);return false;
    }
    if(changed && !catalog.save(catalogDataFile(),error)){
        why="Arquivo reconhecido, mas o codigo nao pode ser salvo: "+QString::fromStdString(error);
        return false;
    }
    return true;
}

void MainWindow::editMarkersForLibraryAudio(const QString& path){
    if(!requireAdmin())return;
    if(path.isEmpty()||!QFileInfo(path).isFile())return;
    catarina::catalog::Catalog catalog;std::string error;
    if(!catalog.load(catalogDataFile(),error)){
        QMessageBox::warning(this,"Marcadores","Cadastro indisponível: "+QString::fromStdString(error));return;
    }
    QString why;std::string recordId;
    if(!ensureMarkerAudioRegistered(catalog,path,recordId,why)){
        QMessageBox::information(this,"Marcadores",
            "Nao foi possivel vincular este audio automaticamente ao Acervo.\n"+why);return;
    }
    if(const auto* found=catalog.byId(recordId)){
        const auto& rec=*found;
        const auto type=rec.category=="MUSICA"?catarina::ItemType::Music:
            rec.category=="VINHETA"?catarina::ItemType::Vinheta:
            rec.category=="COMERCIAL"?catarina::ItemType::Commercial:
            rec.category=="TRILHA"?catarina::ItemType::Track:
            rec.category=="LEITURA"?catarina::ItemType::Txt:catarina::ItemType::Other;
        const auto beforeStamp=catarina::stampaudio::playbackFile(toQt(rec.path));
        const auto beforeMarks=QFileInfo(MarkerStore::path()).lastModified();
        const auto beforeMix=QFileInfo(MixStore::path()).lastModified();
        const bool saved=showMarkerDialog(this,toQt(rec.id),toQt(rec.filename),toQt(rec.path),
            arOutput_->device().id(),type,toQt(rec.category));
        markerForecastReady_=false;
        if(saved || beforeStamp!=catarina::stampaudio::playbackFile(toQt(rec.path)) ||
           beforeMarks!=QFileInfo(MarkerStore::path()).lastModified() ||
           beforeMix!=QFileInfo(MixStore::path()).lastModified())refreshStampFuture();
        refreshPlaylist();refreshPremiumWaveTrack();return;
    }
    QMessageBox::information(this,"Marcadores",
        "Este arquivo não está cadastrado no Acervo. Cadastre a pasta em Ferramentas antes de editar marcadores.");
}
bool MainWindow::requireAdmin(){
    if(CatarinaUsers::isAdmin())return true;
    QMessageBox::information(this,"Acesso restrito","Somente o Administrador pode alterar a GRADE, MAPA, Acervo e Ajustes.");
    return false;
}
void MainWindow::applyUserAccess(){
    const bool admin=CatarinaUsers::isAdmin();
    if(userSwitchButton_){
        const QString username=CatarinaUsers::name();
        // No topo, o perfil e curto; nome completo acessivel no tooltip/menu.
        userSwitchButton_->setText(admin?"Admin ▾":(username.isEmpty()?"Usuário":username.left(8))+" ▾");
        userSwitchButton_->setToolTip((admin?"Administrador — ":"Operador — ")+username);
    }
    if(settingsButton_)settingsButton_->setEnabled(admin);
    if(!admin&&settingsDialog_)settingsDialog_->hide();
    if(libraryPanel_)libraryPanel_->setUserPermissions(admin,CatarinaUsers::foldersAllowed(),
        CatarinaUsers::moduleVisible("pauseCommand"),CatarinaUsers::moduleVisible("clockCommand"),
        CatarinaUsers::moduleVisible("read"),CatarinaUsers::mayRead(),CatarinaUsers::moduleVisible("preview")&&CatarinaUsers::mayPreview());
    applyModuleVisibility();
    if(quickBoard_){
        quickBoard_->setEnabled(CatarinaUsers::mayButtons());
        quickBoard_->setEditAllowed(admin);
    }
    if(mixOnPlay_)mixOnPlay_->setEnabled(admin&&!dynamic_cast<RemoteAirMixSession*>(airMix_));
    appendOccurrence("USUARIO_CONECTADO",CatarinaUsers::name()+ (admin?" | ADMINISTRADOR":" | OPERADOR"));
    if(statusLabel_)statusLabel_->setText("OPERADOR ATUAL: "+CatarinaUsers::name()+" — áudio e playlist mantidos.");
}
void MainWindow::applyModuleVisibility(){
    using namespace CatarinaUsers;
    if(libraryDock_)libraryDock_->setVisible(moduleVisible("library"));
    if(buttonsDock_){
        if(auto* tabs=qobject_cast<QTabWidget*>(buttonsDock_->widget())){
            const bool visible[]={moduleVisible("buttons")&&mayButtons(),moduleVisible("read")&&mayRead(),moduleVisible("tts")&&mayTts()};
            for(int i=0;i<3;++i){tabs->setTabVisible(i,visible[i]);tabs->setTabEnabled(i,visible[i]);}
            if(tabs->currentIndex()<0||!tabs->isTabVisible(tabs->currentIndex()))for(int i=0;i<3;++i)if(visible[i]){tabs->setCurrentIndex(i);break;}
            buttonsDock_->setVisible(visible[0]||visible[1]||visible[2]);
        }
    }
    if(premiumWaveFrame_)premiumWaveFrame_->setVisible(moduleVisible("wave")&&QSettings().value("studio/wave_visivel",true).toBool());
    applyTopHeaderAppearance();
    updateSelectedTtsPanel();
}
void MainWindow::showUserMenu(){
    QMenu menu(this);
    auto* selected=menu.addAction("Trocar usuário…");
    QAction* administer=nullptr;
    if(CatarinaUsers::isAdmin()){
        menu.addSeparator();administer=menu.addAction("Gerenciar usuários e pastas…");
    }
    const auto* action=menu.exec(userSwitchButton_->mapToGlobal(QPoint(0,userSwitchButton_->height())));
    if(action==selected){
        CatarinaUsers::switchLogin(this);
        applyUserAccess(); // login cancelado permanece BLOQUEADO; NO AR preservado
    }else if(action==administer){manageUsers();}
}
void MainWindow::manageUsers(){
    if(!requireAdmin())return;
    catarina::catalog::FolderRegistry registry;
    std::string error;
    QList<QPair<QString,QString>> folders;
    if(registry.load(registeredFoldersFile(),error)){
        for(const auto& entry:registry.folders()){
            const QString id=toQt(entry.id);
            QString name=QSettings().value("biblioteca/pastas/"+id+"/nome").toString();
            if(name.trimmed().isEmpty())name=QFileInfo(toQt(entry.path)).fileName();
            folders.append(qMakePair(id,name+"  ["+toQt(entry.category)+"]"));
        }
    }
    folders.append(qMakePair(QStringLiteral("LEITURA_TXT_PADRAO"),QStringLiteral("LEITURA / TXT (padrão)")));
    CatarinaUsers::manage(this,folders);
    applyUserAccess();
}
void MainWindow::openSettings(int tab){
    if(!requireAdmin())return;
    if(!settingsDialog_||!settingsTabs_)return;
    if(tab>=0&&tab<settingsTabs_->count()){
        if(auto* search=settingsDialog_->findChild<QLineEdit*>("settingsSearch"))search->clear();
        settingsTabs_->setCurrentIndex(tab);
    }
    if(refreshSettingsFolders_ && settingsTabs_->currentIndex()==2)refreshSettingsFolders_();
    settingsDialog_->show();settingsDialog_->raise();settingsDialog_->activateWindow();
}
QFrame* MainWindow::createEmbeddedGradeCard(bool onAir){
    // Um cartão e apenas uma representação da linha da Timeline.
    // Transparente a eventos do mouse para preservar seleção, arrastar,
    // soltar e o menu de contexto nativo da própria PlaylistTable.
    auto* card=new QFrame(playlist_->viewport());
    card->setObjectName(onAir?"gradeOnAirCard":"gradeNextCard");
    card->setAttribute(Qt::WA_TransparentForMouseEvents,true);
    card->setMinimumHeight(onAir?90:70);
    card->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
    auto* vertical=new QVBoxLayout(card);
    vertical->setContentsMargins(10,7,10,6);
    vertical->setSpacing(4);
    auto* content=new QHBoxLayout;
    content->setSpacing(10);
    auto* badge=new QLabel(onAir?"▶ AGORA":"⏭ PRÓXIMO",card);
    badge->setObjectName("gradeCardBadge");
    badge->setAlignment(Qt::AlignCenter);
    badge->setMinimumWidth(85);
    const auto specialItem=onAir?timeline_.current():timeline_.upcoming();
    if(specialItem && (specialItem->type==ItemType::Pause||
                      specialItem->type==ItemType::Track||specialItem->type==ItemType::Txt)){
        const QString accent=specialItem->type==ItemType::Pause?"#f8cd5e":
            (specialItem->type==ItemType::Track?"#6beaff":"#d1a2ff");
        auto* blink=new QTimer(card);blink->setInterval(510);
        connect(blink,&QTimer::timeout,card,[badge,accent,visible=false]() mutable {
            visible=!visible;
            badge->setStyleSheet(visible?QString("QLabel{background:%1;color:#101e2d;border-radius:7px;padding:4px;font-weight:900;}").arg(accent):
                QStringLiteral("QLabel{background:transparent;color:white;font-weight:900;}"));
        });
        blink->start();
    }
    badge->setSizePolicy(QSizePolicy::Fixed,QSizePolicy::Fixed);
    content->addWidget(badge);
    auto* itemIcon=new QLabel(card);itemIcon->setObjectName("gradeItemIcon");itemIcon->setFixedSize(16,16);itemIcon->setStyleSheet("QLabel#gradeItemIcon{background:transparent;border:none;padding:0;margin:0;}");
    if(specialItem)itemIcon->setPixmap(catarina::icons::icon(gradeIconId(*specialItem,QSettings{})).pixmap(16,16));
    content->addWidget(itemIcon);
    auto* title=new QLabel("—",card);
    title->setObjectName("gradeCardName");
    title->setTextFormat(Qt::PlainText);
    title->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    title->setMinimumWidth(20);
    title->setWordWrap(true);
    content->addWidget(title,1);
    auto* time=new QLabel("--:--",card);
    time->setObjectName("gradeCardTime");
    time->setAlignment(Qt::AlignRight|Qt::AlignVCenter);
    time->setMinimumWidth(64);
    content->addWidget(time);
    vertical->addLayout(content);
    auto* details=new QLabel(card);details->setObjectName("gradeCardDetails");
    details->setTextFormat(Qt::PlainText);details->setWordWrap(true);
    details->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    details->setVisible(specialItem && specialItem->type==ItemType::Tts);
    vertical->addWidget(details);
    if(onAir)gradeNowDetails_=details;else gradeNextDetails_=details;
    auto* scheduled=new QLabel("ENTRADA PREVISTA  —",card);
    scheduled->setObjectName("gradeCardSchedule");
    scheduled->setAlignment(Qt::AlignLeft|Qt::AlignVCenter);
    scheduled->setStyleSheet("color:#9dcbdc;font-size:11px;font-weight:800;");
    vertical->insertWidget(0,scheduled);
    if(onAir){
        gradeNowScheduled_=scheduled;
        auto* progress=new QProgressBar(card);
        progress->setRange(0,1000);
        progress->setValue(0);
        progress->setTextVisible(false);
        progress->setToolTip("Arraste nesta faixa para avançar ou retroceder a música NO AR. A mudança só ocorre ao soltar.");
        progress->setFixedHeight(12);
        vertical->addWidget(progress);
        gradeNowTitle_=title;
        gradeNowTime_=time;
        gradeNowProgress_=progress;
    }else{
        gradeNextScheduled_=scheduled;
        gradeNextTitle_=title;
        gradeNextTime_=time;
    }
    return card;
}

void MainWindow::applyPlaylistAppearance(int nowRow,int nextRow,bool knownRows){
    if(!playlist_||!studioHost_)return;
    // Quem nao personalizou a cor antiga recebe uma selecao bem destacada.
    // Qualquer cor escolhida pelo operador permanece respeitada.
    QSettings highlightSettings;
    const QString priorSelect=highlightSettings.value("playlist/select_bg").toString();
    if(priorSelect.isEmpty() || priorSelect.compare("#345d83",Qt::CaseInsensitive)==0){
        if(!priorSelect.isEmpty())highlightSettings.setValue("playlist/select_bg","#f6c445");
        const QString text=highlightSettings.value("playlist/select_text").toString();
        if(text.compare("#ffffff",Qt::CaseInsensitive)==0)
            highlightSettings.setValue("playlist/select_text","#16212b");
    }
    const auto pal=catarina::ui::readPlaylistPalette(highlightSettings);
    const int listFont=catarina::visual::number(highlightSettings,"visual/lista_fonte",12,10,20);
    const int cardFont=catarina::visual::number(highlightSettings,"visual/agora_fonte",16,12,24);
    const int cardBorder=catarina::visual::number(highlightSettings,"visual/agora_borda",3,2,6);
    const int weight=highlightSettings.value("visual/lista_negrito",false).toBool()?700:400;
    const int cardWeight=highlightSettings.value("visual/agora_negrito",true).toBool()?800:400;
    playlist_->setProperty("catarinaSelectionForeground",pal.selectText);
    auto hex=[](const QColor& c){return c.name(QColor::HexRgb);};
    // Uma reconstrução de QTableWidget pode deixar cartões antigos aguardando
    // deleteLater() na arvore QObject. Nunca usar findChild() no studioHost_:
    // ele pode estilizar o cartão descartado e deixar o novo sem cor.
    const auto setCard=[&](bool onAir,const QColor& bg,const QColor& fg,
                           const QColor& edge,const QColor& progress){
        const QString role=onAir?QStringLiteral("card-now"):QStringLiteral("card-next");
        const QString id=onAir?QStringLiteral("gradeOnAirCard"):QStringLiteral("gradeNextCard");
        const int targetRow=onAir?nowRow:nextRow;
        if(knownRows&&(targetRow<0||targetRow>=playlist_->rowCount()))return;
        const int first=knownRows?targetRow:0,last=knownRows?targetRow+1:playlist_->rowCount();
        for(int row=first;row<last;++row){
            const auto* marker=playlist_->item(row,0);
            if(!marker || marker->data(Qt::UserRole+6).toString()!=role)continue;
            auto* card=qobject_cast<QFrame*>(playlist_->cellWidget(row,0));
            if(!card || card->objectName()!=id)continue;
            const QColor visibleEdge=(playlist_->currentRow()==row)?pal.selectBg:edge;
            const auto cardStyle=QString(R"CSS(
                QFrame#%1 {background-color:%2;border:%6px solid %3;border-radius:11px;}
                QFrame#%1 QLabel#gradeCardBadge,
                QFrame#%1 QLabel#gradeCardName,
                QFrame#%1 QLabel#gradeCardTime,
                QFrame#%1 QLabel#gradeCardDetails,
                QFrame#%1 QLabel#gradeCardSchedule,
                QFrame#%1 QLabel#gradeItemIcon {
                    background:transparent;color:%4;border:none;
                }
                QFrame#%1 QLabel#gradeCardBadge {font-weight:900;font-size:13px;padding:6px 8px;}
                QFrame#%1 QLabel#gradeCardName {font-weight:%8;font-size:%7px;}
                QFrame#%1 QLabel#gradeCardTime {font-weight:900;font-size:19px;}
                QFrame#%1 QLabel#gradeCardDetails {font-size:12px;font-weight:650;}
                QFrame#%1 QLabel#gradeCardSchedule {font-weight:800;font-size:11px;color:%4;}
                QFrame#%1 QProgressBar {background:rgba(255,255,255,0.20);border:0;
                    border-radius:4px;min-height:12px;max-height:12px;}
                QFrame#%1 QProgressBar::chunk {background:%5;border-radius:3px;}
            )CSS").arg(id,hex(bg),hex(visibleEdge),hex(fg),hex(progress)).arg(onAir?cardBorder:3).arg(cardFont).arg(cardWeight);
            if(card->styleSheet()!=cardStyle){card->setStyleSheet(cardStyle);card->update();}
        }
    };
    // Definir primeiro o fundo da tabela e depois a aparência explicita dos
    // cartões atuais, mantendo as 24 escolhas do operador na Central.
    const auto tableStyle=QString(R"CSS(
        QTableWidget#gradePlaylistR21H {
            background:%1;border:1px solid #334b62;border-radius:9px;
            gridline-color:#2a3e52; color:%4;font-size:%5px;font-weight:%6;outline:0;
        }
        QTableWidget#gradePlaylistR21H::item {padding:0px 7px;}
        QTableWidget#gradePlaylistR21H::item:selected {background:%2;color:%3;}
    )CSS").arg(hex(pal.listBg),hex(pal.selectBg),hex(pal.selectText),hex(pal.gradeText)).arg(listFont).arg(weight);
    if(playlist_->styleSheet()!=tableStyle)playlist_->setStyleSheet(tableStyle);
    setCard(true,pal.nowBg,pal.nowText,pal.nowBorder,pal.nowProgress);
    setCard(false,pal.nextBg,pal.nextText,pal.nextBorder,pal.nextText);
    if(!knownRows)playlist_->viewport()->update();
}

void MainWindow::buildSettingsWindow(){
    // R21E: somente a interface de ajustes. Os modulos operacionais permanecem inalterados.
    settingsDialog_=new QDialog(this);
    settingsDialog_->setObjectName("catarinaSettings");
    settingsDialog_->setWindowTitle("CATARINA FM — Configurações | 1.0.17");
    settingsDialog_->resize(1120,740);
    settingsDialog_->setMinimumSize(880,590);
    settingsDialog_->setModal(false);
    settingsDialog_->setStyleSheet(R"CSS(
        QDialog#catarinaSettings {background:#0f1826;color:#e7f2ff;}
        QDialog#catarinaSettings QLabel {color:#e5edf7;background:transparent;}
        QFrame#settingsHeader {background:qlineargradient(x1:0,y1:0,x2:1,y2:0,
            stop:0 #18314c,stop:0.55 #173d54,stop:1 #13514a);
            border:1px solid #376075;border-radius:16px;}
        QLabel#settingsBrand {font-size:19px;font-weight:800;color:#ffffff;}
        QLabel#settingsHeaderText {font-size:12px;color:#cee5ef;}
        QLabel#settingsTag {background:#1b7566;border:1px solid #4ed5b5;
            border-radius:9px;padding:5px 10px;font-size:11px;font-weight:800;color:white;}
        QListWidget#settingsNavigation {background:#172536;border:1px solid #30465a;
            border-radius:13px;padding:8px;outline:0;}
        QListWidget#settingsNavigation::item {background:transparent;border:1px solid transparent;
            color:#c9d9e9;border-radius:7px;padding-left:9px;margin:1px 1px;}
        QListWidget#settingsNavigation::item:hover {background:#27465f;color:white;}
        QListWidget#settingsNavigation::item:selected {background:#275b74;
            border:1px solid #4d9db5;color:#ffffff;font-weight:700;}
        QTabWidget#settingsPages::pane {border:0;background:transparent;}
        QScrollArea#settingsScroll {background:transparent;border:0;}
        QWidget#settingsPageBody {background:transparent;}
        QFrame#settingsCard {background:#1b2a3c;border:1px solid #344d64;
            border-radius:13px;}
        QFrame#settingsFolderRow {background:#203448;border:1px solid #37546b;
            border-radius:10px;}
        QLabel#settingsPageTitle {font-size:21px;font-weight:800;color:#ffffff;}
        QLabel#settingsPageSubtitle {font-size:12px;color:#adc6d9;}
        QLabel#settingsCardTitle {font-size:15px;font-weight:800;color:#f0f6ff;}
        QLabel#settingsCardHint {font-size:12px;color:#aec4d6;}
        QLabel#settingsFolderName {font-size:13px;font-weight:700;color:#ffffff;}
        QLabel#settingsFolderMeta {font-size:11px;color:#abc7dc;}
        QPushButton#settingsAction {background:#263f56;border:1px solid #43627b;
            border-radius:10px;color:#f0f6fd;text-align:left;padding:11px 14px;
            font-size:12px;font-weight:700;}
        QPushButton#settingsAction:hover {background:#326183;border:1px solid #72c4db;}
        QPushButton#settingsAction:pressed {background:#16314a;}
        QPushButton#settingsVisibility {background:#493842;border:1px solid #936879;
            border-radius:9px;color:#ffe0e4;padding:9px 13px;font-weight:700;}
        QPushButton#settingsVisibility:checked {background:#1d594c;
            border:1px solid #45bda0;color:#d9fff2;}
        QPushButton#settingsVisibility:hover {border:1px solid #b4dae8;}
        QPushButton#settingsClose {background:#237d68;border:1px solid #53bca6;
            border-radius:9px;color:white;padding:10px 22px;font-weight:800;}
        QPushButton#settingsClose:hover {background:#329f85;}
        QLineEdit {background:#122337;border:1px solid #42637e;border-radius:8px;
            color:white;padding:10px;}
        QComboBox {background:#132639;border:1px solid #496782;border-radius:8px;
            color:white;padding:8px;}
        QSlider::groove:horizontal {height:7px;background:#344c62;border-radius:3px;}
        QSlider::handle:horizontal {background:#50c4d3;border:2px solid #b1eff4;
            width:16px;margin:-6px 0;border-radius:8px;}
        QGroupBox {border:1px solid #3c5872;border-radius:9px;margin-top:12px;
            padding-top:10px;font-weight:700;color:#d8efff;}
        QGroupBox::title {subcontrol-origin:margin;left:12px;padding:0 5px;}
        QCheckBox {color:#b5eedc;font-size:12px;font-weight:700;spacing:9px;}
        QScrollBar:vertical {background:#1a2837;width:11px;}
        QScrollBar::handle:vertical {background:#47758c;border-radius:5px;min-height:28px;}
    )CSS");

    auto* base=new QVBoxLayout(settingsDialog_);
    base->setContentsMargins(17,16,17,14);
    base->setSpacing(12);
    auto* header=new QFrame(settingsDialog_);
    header->setObjectName("settingsHeader");
    auto* headerRow=new QHBoxLayout(header);
    headerRow->setContentsMargins(16,10,16,10);
    auto* headerTexts=new QVBoxLayout;
    headerTexts->setSpacing(3);
    auto* brand=new QLabel("CATARINA  /  CENTRAL DE CONFIGURAÇÕES",header);
    brand->setObjectName("settingsBrand");
    auto* tagline=new QLabel("Escolha uma área ou pesquise pelo ajuste desejado.",header);
    tagline->setObjectName("settingsHeaderText");
    headerTexts->addWidget(brand);headerTexts->addWidget(tagline);
    headerRow->addLayout(headerTexts,1);
    auto* version=new QLabel("1.0.17",header);
    version->setObjectName("settingsTag");
    headerRow->addWidget(version,0,Qt::AlignVCenter);
    base->addWidget(header);

    auto* contentRow=new QHBoxLayout;
    contentRow->setSpacing(13);
    auto* sidebar=new QFrame(settingsDialog_);
    sidebar->setMinimumWidth(242);
    sidebar->setMaximumWidth(265);
    auto* sideLayout=new QVBoxLayout(sidebar);
    sideLayout->setContentsMargins(0,0,0,0);
    sideLayout->setSpacing(8);
    auto* sideCaption=new QLabel("ÁREAS DE CONFIGURAÇÃO",sidebar);
    sideCaption->setStyleSheet("font-size:11px;font-weight:800;color:#8ab0c9;padding:5px 8px;");
    sideLayout->addWidget(sideCaption);
    auto* settingsSearch=new QLineEdit(sidebar);
    settingsSearch->setObjectName("settingsSearch");
    settingsSearch->setPlaceholderText("Buscar ajuste...");
    settingsSearch->setClearButtonEnabled(true);
    sideLayout->addWidget(settingsSearch);
    auto* nav=new QListWidget(sidebar);
    nav->setObjectName("settingsNavigation");
    nav->setIconSize(QSize(21,21));
    nav->setSpacing(1);
    nav->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    sideLayout->addWidget(nav,1);
    auto* sideFooter=new QLabel("",sidebar);
    sideFooter->setWordWrap(true);
    sideFooter->setStyleSheet("font-size:11px;color:#89aec4;padding:8px;");
    sideLayout->addWidget(sideFooter);
    contentRow->addWidget(sidebar);

    settingsTabs_=new QTabWidget(settingsDialog_);
    settingsTabs_->setObjectName("settingsPages");
    settingsTabs_->setDocumentMode(true);
    settingsTabs_->tabBar()->hide();
    contentRow->addWidget(settingsTabs_,1);
    base->addLayout(contentRow,1);

    auto makePage=[this](const QString& section,const QString& title,const QString& help){
        auto* scroll=new QScrollArea(settingsTabs_);
        scroll->setObjectName("settingsScroll");
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        auto* body=new QWidget(scroll);
        body->setObjectName("settingsPageBody");
        auto* layout=new QVBoxLayout(body);
        layout->setContentsMargins(9,5,10,8);
        layout->setSpacing(12);
        auto* heading=new QLabel(title,body);
        heading->setObjectName("settingsPageTitle");
        layout->addWidget(heading);
        auto* detail=new QLabel(help,body);
        detail->setObjectName("settingsPageSubtitle");
        detail->setWordWrap(true);
        layout->addWidget(detail);
        scroll->setWidget(body);
        settingsTabs_->addTab(scroll,section);
        return layout;
    };
    auto makeCard=[](QVBoxLayout* page,const QString& title,const QString& subtitle)->QVBoxLayout*{
        auto* card=new QFrame;
        card->setObjectName("settingsCard");
        auto* contents=new QVBoxLayout(card);
        contents->setContentsMargins(17,15,17,17);
        contents->setSpacing(10);
        auto* name=new QLabel(title,card);
        name->setObjectName("settingsCardTitle");
        contents->addWidget(name);
        if(!subtitle.isEmpty()){
            auto* hint=new QLabel(subtitle,card);
            hint->setObjectName("settingsCardHint");
            hint->setWordWrap(true);
            contents->addWidget(hint);
        }
        page->addWidget(card);
        return contents;
    };
    // Ferramentas em mosaicos de duas colunas quando houver varias acoes;
    // os cards com uma unica acao ocupam a largura inteira.
    QHash<QVBoxLayout*,QList<QPushButton*>> actionGroups;
    auto addTool=[this,&actionGroups](QVBoxLayout* dest,const QString& iconId,
                        const QString& title,const QString& hint,
                        const std::function<void()>& callback){
        auto* b=new QPushButton(title+"\n"+hint,settingsDialog_);
        b->setObjectName("settingsAction");
        b->setIcon(catarina::icons::icon(iconId));
        b->setIconSize(QSize(30,30));
        b->setMinimumHeight(52);
        b->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Preferred);
        dest->addWidget(b);
        actionGroups[dest].append(b);
        connect(b,&QPushButton::clicked,this,[callback]{callback();});
    };
    auto addInfo=[](QVBoxLayout* dest,const QString& description){
        auto* info=new QLabel(description);
        info->setWordWrap(true);
        info->setStyleSheet("background:#233c4d;border-left:3px solid #58c7b4;"
                            "border-radius:6px;padding:12px;color:#c9e6ed;font-size:12px;");
        dest->addWidget(info);
    };
    auto addNavigation=[nav](const QString& name,const QString& iconId){
        auto* item=new QListWidgetItem(catarina::icons::icon(iconId),name,nav);
        item->setSizeHint(QSize(210,36));
        item->setData(Qt::UserRole,nav->count()-1); // ID estável da página.
    };

    // Os indices de navegacao correspondem as paginas na mesma ordem.
    addNavigation("Áudio e Mixer","headphones");
    auto* mixer=makePage("ÁUDIO E MIXER","Saídas e volumes","Cinco saídas: AR, pré-escuta, botões e duas auxiliares selecionáveis na botoneira.");
    auto* mixerCard=makeCard(mixer,"Canais de áudio","Cada saída mantém seu próprio dispositivo, volume e MUTE.");
    mixerPanel_->setParent(settingsDialog_);
    mixerCard->addWidget(mixerPanel_);
    addInfo(mixerCard,"O MUTE da saída AR não interfere na pré-escuta. Os ajustes são independentes.");
    mixer->addStretch();

    addNavigation("Mixagem e Passagens","notes");
    auto* mix=makePage("MIXAGEM","Passagens da programação","Sobreposição entre todos os itens, respeitando os marcadores e sem reduzir o volume.");
    auto* mixControls=makeCard(mix,"Mixagem da GRADE e MAPA","Modo operacional já aprovado na R21C e preservado na R21E.");
    mixControls->addWidget(mixOnPlay_);
    addInfo(mixControls,"As sobreposições seguem o Mixer e os ajustes individuais. Sem fade-in, fade-out ou ducking.");
    auto* mixTools=makeCard(mix,"Configuração e prévias","Ajuste os tempos e escute o resultado antes de colocar no AR.");
    addTool(mixTools,"notes","MIXAGEM GLOBAL","Tempos por categoria de áudio",[this]{showGlobalMixDialog(this);});
    mix->addStretch();

    addNavigation("Biblioteca e Pastas","folder");
    auto* acervo=makePage("BIBLIOTECA","Biblioteca de áudios","Cadastre, personalize e escolha quais pastas aparecem no painel do estúdio.");
    auto* acervoCard=makeCard(acervo,"Gerenciamento do acervo","Pastas cadastradas, comandos da grade e banco de ícones ilustrados.");
    auto* folderHeader=new QHBoxLayout;
    auto* folderCount=new QLabel("Carregando as pastas...",settingsDialog_);
    folderCount->setObjectName("settingsCardHint");
    folderHeader->addWidget(folderCount,1);
    auto* reloadButton=new QPushButton("ATUALIZAR LISTA",settingsDialog_);
    reloadButton->setObjectName("settingsClose");
    folderHeader->addWidget(reloadButton);
    acervoCard->addLayout(folderHeader);
    addTool(acervoCard,"folder","CADASTRAR / EDITAR PASTAS",
            "Códigos, caminhos e ícones",[this]{
        const auto stampEpoch=catarina::stampaudio::cacheEpoch();
        showAcervoDialog(this,arOutput_->device().id());
        refreshHoraCertaBanks();
        if(stampEpoch!=catarina::stampaudio::cacheEpoch()){refreshStampFuture();markerForecastReady_=false;refreshPlaylist();refreshPremiumWaveTrack();}
        if(libraryPanel_)libraryPanel_->refreshRegistrations(true);
        refreshPlaylist();refreshNowPlaying();
        if(refreshSettingsFolders_)refreshSettingsFolders_();
    });
    addTool(acervoCard,"clock","HORA CERTA — CADASTRAR VOZES",
            "Adicione uma pasta por locutor (Carlos, Júlia...) com Organização: HORA CERTA",[this]{
        const auto stampEpoch=catarina::stampaudio::cacheEpoch();
        showAcervoDialog(this,arOutput_->device().id());
        refreshHoraCertaBanks();
        if(stampEpoch!=catarina::stampaudio::cacheEpoch()){refreshStampFuture();markerForecastReady_=false;refreshPlaylist();refreshPremiumWaveTrack();}
        if(libraryPanel_)libraryPanel_->refreshRegistrations(true);
        refreshPlaylist();refreshNowPlaying();
        if(refreshSettingsFolders_)refreshSettingsFolders_();
    });
    addTool(acervoCard,"music","RECARREGAR BIBLIOTECA",
            "Recarregar as pastas do estúdio",[this]{
        if(libraryPanel_)libraryPanel_->refreshRegistrations(true);
        refreshPlaylist();refreshNowPlaying();
        if(refreshSettingsFolders_)refreshSettingsFolders_();
    });
    auto* visibilityCard=makeCard(acervo,"Visibilidade individual das pastas",
        "Cada pasta tem seu controle. Ocultar não exclui arquivos nem altera os áudios já programados na GRADE/MAPA.");
    auto* folderList=new QVBoxLayout;
    folderList->setSpacing(8);
    visibilityCard->addLayout(folderList);
    addInfo(visibilityCard,"PASTA OCULTA = fora da Biblioteca visual. Continua cadastrada e os áudios da grade permanecem disponíveis.");

    refreshSettingsFolders_=[this,folderList,folderCount]{
        // Ler o registro real: nunca derivar as pastas do painel, pois ele omite as ocultas.
        while(auto* item=folderList->takeAt(0)){
            if(auto* w=item->widget())delete w;
            delete item;
        }
        catarina::catalog::FolderRegistry registry;
        std::string error;
        if(!registry.load(registeredFoldersFile(),error)){
            folderCount->setText("Cadastro indisponível: " + catarinaText(error));
            return; // Protecao: nao alterar a lista de ocultas se o registro falhar.
        }
        const auto hidden=QSettings().value("biblioteca/ocultas").toStringList();
        int count=0;
        auto addFolder=[this,folderList,hidden,&count](const QString& id,const QString& name,
                           const QString& type,const QString& path){
            ++count;
            auto* folderRow=new QFrame(settingsDialog_);
            folderRow->setObjectName("settingsFolderRow");
            auto* row=new QHBoxLayout(folderRow);
            row->setContentsMargins(12,9,12,9);
            row->setSpacing(12);
            auto* picture=new QLabel(folderRow);
            picture->setFixedSize(34,34);
            picture->setPixmap(catarina::icons::icon(
                catarina::icons::readFolder(id,type)).pixmap(33,33));
            row->addWidget(picture);
            auto* texts=new QVBoxLayout;
            texts->setSpacing(3);
            auto* folderName=new QLabel(name.isEmpty()?type:name,folderRow);
            folderName->setObjectName("settingsFolderName");
            texts->addWidget(folderName);
            auto* meta=new QLabel(type+"  •  "+path,folderRow);
            meta->setObjectName("settingsFolderMeta");
            meta->setToolTip(path);
            meta->setTextInteractionFlags(Qt::TextSelectableByMouse);
            texts->addWidget(meta);
            row->addLayout(texts,1);
            auto* toggle=new QPushButton(folderRow);
            toggle->setObjectName("settingsVisibility");
            toggle->setCheckable(true);
            toggle->setMinimumWidth(122);
            toggle->setChecked(!hidden.contains(id));
            toggle->setText(toggle->isChecked()?"◉  MOSTRAR":"◯  OCULTA");
            toggle->setToolTip("Mostrar ou ocultar somente esta pasta na Biblioteca");
            row->addWidget(toggle,0,Qt::AlignVCenter);
            connect(toggle,&QPushButton::toggled,settingsDialog_,[this,toggle,id](bool shown){
                QSettings settings;
                auto list=settings.value("biblioteca/ocultas").toStringList();
                list.removeAll(id);
                if(!shown)list.append(id);
                list.removeDuplicates();
                settings.setValue("biblioteca/ocultas",list);
                settings.sync();
                toggle->setText(shown?"◉  MOSTRAR":"◯  OCULTA");
                if(libraryPanel_){
                    libraryPanel_->refreshRegistrations(true);
                    libraryPanel_->showRoot();
                }
            });
            folderList->addWidget(folderRow);
        };
        for(const auto& f:registry.folders()){
            const QString path=catarinaText(f.path);
            QString name=QSettings().value("biblioteca/pastas/"+catarinaText(f.id)+"/nome").toString().trimmed();
            if(name.isEmpty())name=QFileInfo(path).fileName();
            if(name.isEmpty())name=catarinaText(f.code);
            addFolder(catarinaText(f.id),name,catarinaText(f.category),path);
        }
        // LEITURA/TXT tambem e uma pasta exibida na biblioteca mesmo sem cadastro manual.
        const QString txt=leituraTxtFolder();
        const bool isRegistered=std::any_of(registry.folders().begin(),registry.folders().end(),
            [&](const catarina::catalog::FolderEntry& f){
                return QDir::cleanPath(catarinaText(f.path)).compare(
                    QDir::cleanPath(txt),Qt::CaseInsensitive)==0;
            });
        if(!isRegistered)addFolder("LEITURA_TXT_PADRAO","LEITURA / TXT","LEITURA",txt);
        folderCount->setText(QString("%1 pastas disponíveis para configurar").arg(count));
        if(count==0){
            auto* empty=new QLabel("Nenhuma pasta cadastrada. Use o botão de cadastro acima.",settingsDialog_);
            empty->setStyleSheet("font-size:12px;color:#abc9dc;padding:15px;");
            folderList->addWidget(empty);
        }
    };
    connect(reloadButton,&QPushButton::clicked,settingsDialog_,[this]{
        if(refreshSettingsFolders_)refreshSettingsFolders_();
    });
    acervo->addStretch();

    addNavigation("Playlist e Mapa","playlist");
    auto* grade=makePage("PLAYLIST E MAPA","Programação e grade","Ferramentas para revisar blocos, horários e os arquivos de leitura.");
    auto* gradeTools=makeCard(grade,"Operação da grade","As ações seguem as proteções de itens em execução e histórico.");
    addTool(gradeTools,"txt","LEITURA / MINI PLAYLIST","Textos e leitura da programação",[this]{
        showLeituraMiniPlaylist(this,preOutput_->device(),preVolume_->value()/100.0,
            !preOutput_->device().isNull()&&preOutput_->device().id()!=arOutput_->device().id());
    });
    addTool(gradeTools,"clock","ANALISAR TEMPOS","Durações e previsão dos blocos",[this]{beginDurationScan();});
    addTool(gradeTools,"txt","ABRIR TXT DE HOJE","Editar GRADE/dd-mm-aaaa.txt sem modificar o modelo",[this]{openEditableGradeToday();});
    addTool(gradeTools,"playlist","ATUALIZAR GRADE AGORA","Aplicar as edicoes do TXT de hoje aos blocos ainda nao executados",[this]{
        checkExternalTxt(true); // operacao explicita: tambem reconcilia versoes antigas do TXT
    });
    auto* syncIntervalLabel=new QLabel("CONFERIR ALTERACOES DO TXT A CADA (SEGUNDOS)",settingsDialog_);
    syncIntervalLabel->setObjectName("settingsCardHint");
    gradeTools->addWidget(syncIntervalLabel);
    auto* syncInterval=new QSpinBox(settingsDialog_);
    syncInterval->setRange(10,300);
    syncInterval->setSuffix(" s");
    syncInterval->setValue(std::clamp(QSettings().value("txt/atualizacao_segundos",30).toInt(),10,300));
    connect(syncInterval,QOverload<int>::of(&QSpinBox::valueChanged),this,[this](int sec){
        QSettings().setValue("txt/atualizacao_segundos",sec);
        if(syncTimer_)syncTimer_->setInterval(sec*1000);
    });
    gradeTools->addWidget(syncInterval);
    auto* fixedCard=makeCard(grade,"HORÁRIOS FIXOS","! rígido interrompe no horário; ~ flexível aguarda o fim do áudio até a tolerância.");
    auto* fixedWait=new QComboBox(settingsDialog_);
    for(int seconds:{15,30,60,120,180,300,0})fixedWait->addItem(seconds?QString::number(seconds)+" s":QStringLiteral("Sempre aguardar o fim"),seconds);
    fixedWait->setCurrentIndex(std::max(0,fixedWait->findData(QSettings().value("fixed/waitSeconds",120).toInt())));
    fixedCard->addWidget(new QLabel("Tolerância geral do FIXO flexível",settingsDialog_));fixedCard->addWidget(fixedWait);
    connect(fixedWait,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[fixedWait](int idx){if(idx>=0)QSettings().setValue("fixed/waitSeconds",fixedWait->itemData(idx));});
    auto* fixedPause=new QCheckBox("Disparar durante PAUSA programada",settingsDialog_);fixedPause->setChecked(QSettings().value("fixed/programmedPause",true).toBool());fixedCard->addWidget(fixedPause);
    connect(fixedPause,&QCheckBox::toggled,this,[](bool v){QSettings().setValue("fixed/programmedPause",v);});
    auto* fixedVisual=new QCheckBox("Exibir contagem regressiva",settingsDialog_);fixedVisual->setChecked(QSettings().value("fixed/indicator",true).toBool());fixedCard->addWidget(fixedVisual);
    connect(fixedVisual,&QCheckBox::toggled,this,[this](bool v){QSettings().setValue("fixed/indicator",v);refreshFixedIndicator();});
    auto* fixedLead=new QComboBox(settingsDialog_);
    for(int minutes:{1,3,5,10,15})fixedLead->addItem(QString::number(minutes)+" min",minutes);
    const int fixedLeadIndex=fixedLead->findData(QSettings().value("fixed/warningMinutes",5).toInt());
    fixedLead->setCurrentIndex(fixedLeadIndex>=0?fixedLeadIndex:2);
    fixedLead->setEnabled(fixedVisual->isChecked());
    fixedCard->addWidget(new QLabel("Antecedência do aviso de horário FIXO",settingsDialog_));
    fixedCard->addWidget(fixedLead);
    connect(fixedVisual,&QCheckBox::toggled,fixedLead,&QWidget::setEnabled);
    connect(fixedLead,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this,fixedLead](int idx){
        if(idx>=0){QSettings().setValue("fixed/warningMinutes",fixedLead->itemData(idx));refreshFixedIndicator();}
    });
    auto* gradeMaintenance=makeCard(grade,"Manutenção de blocos","Ações de correção da programação; use apenas quando necessário.");
    addTool(gradeMaintenance,"playlist","RESTAURAR BLOCO FUTURO PELO TXT",
        "Corrigir um bloco com duplicacoes antigas, substituindo sua lista pelo TXT do dia apos confirmacao",
        [this]{restoreFutureBlockFromTxt();});
    addTool(gradeMaintenance,"playlist","REGERAR DIA FUTURO","Atualizar programação futura",[this]{regenerateFutureDay();});
    addTool(gradeTools,"file","CONFERIR TXT","Visualizar TXT da programação",[this]{
        showTxtPreview(this,[this](const QString& date,int days){return loadPreparedTxt(date,days);});
    });
    addTool(gradeMaintenance,"pause","ESVAZIAR BLOCO","Limpar o bloco selecionado",[this]{clearSelectedBlock();});
    addTool(gradeTools,"folder","PASTA DE COMPROVAÇÃO","Abrir registros da programação",[this]{
        const QString folder=loadedTxtFolder();
        if(QDir().mkpath(folder))QDesktopServices::openUrl(QUrl::fromLocalFile(folder));
    });
    grade->addStretch();

    addNavigation("Estúdio e Visual","radio");
    auto* panels=makePage("ESTÚDIO","Painéis e aparência","Personalização do ambiente de trabalho, identidade da rádio e organização visual.");
    auto* panelTools=makeCard(panels,"Organização dos painéis","Layout da Playlist, Biblioteca e botões de disparo.");
    addTool(panelTools,"pause","TRAVAR / LIBERAR PAINÉIS","Movimentação dos módulos",[this]{
        setPanelsLocked(!panelsLocked_);
    });
    addTool(panelTools,"playlist","RESTAURAR POSIÇÕES","Voltar ao layout padrão",[this]{resetPanelLayout();});
    auto* dockWidthText=new QLabel("LARGURA DA PLAYLIST (arraste o divisor ou use este controle)",settingsDialog_);
    panelTools->addWidget(dockWidthText);
    auto* widthSlider=new QSlider(Qt::Horizontal,settingsDialog_);
    // Antes: mínimo de 230 px. Agora permite largura compacta de 160 px.
    // A barra de comandos é rolável, impedindo que seus botões forcem o dock.
    widthSlider->setRange(160,900);
    widthSlider->setValue(std::clamp(QSettings().value("studio/playlist_largura",550).toInt(),160,900));
    panelTools->addWidget(widthSlider);
    connect(widthSlider,&QSlider::valueChanged,this,[this,dockWidthText](int width){
        QSettings().setValue("studio/playlist_largura",width);
        dockWidthText->setText(QString("LARGURA DA PLAYLIST: %1 px (pode arrastar o divisor)").arg(width));
        if(studioHost_&&playlistDock_&&libraryDock_&&buttonsDock_)
            studioHost_->resizeDocks({playlistDock_,libraryDock_,buttonsDock_},
                {width,850,320},Qt::Horizontal);
    });

    auto* visual=makeCard(panels,"Personalização geral","Temas claros e escuros, dimensões e cores. As escolhas da playlist continuam independentes.");
    auto* themeBox=new QComboBox(settingsDialog_);
    for(const auto& t: QList<QPair<QString,QString>>{{"Azul original","original"},{"Grafite","grafite"},{"Preto","preto"},{"Cinza claro","cinza"},{"Branco","branco"},{"Creme","creme"}})themeBox->addItem(t.first,t.second);
    themeBox->setCurrentIndex(std::max(0,themeBox->findData(catarina::visual::themeId(QSettings{}))));
    visual->addWidget(themeBox);
    connect(themeBox,qOverload<int>(&QComboBox::currentIndexChanged),this,[this,themeBox](int){
        QSettings().setValue("visual/tema",themeBox->currentData());applyStudioVisual();refreshPlaylist();
        for(auto* swatch:settingsDialog_->findChildren<QPushButton*>("paletteColorButton"))for(const auto& o:catarina::ui::playlistPaletteOptions()){
            if(swatch->property("paletteKey").toString()!=QLatin1String(o.key))continue;
            const auto c=catarina::ui::playlistColor(QSettings{},o.key,o.fallback);swatch->setText(c.name().toUpper());
            swatch->setStyleSheet(QString("QPushButton{background:%1;color:%2;border:2px solid #668599;border-radius:8px;font-weight:800;}").arg(c.name(),catarina::visual::foreground(c.name())));break;
        }
    });
    auto chooseVisualColor=[this,visual](const QString& label,const QString& key,const QString& fallback){
        auto* b=new QPushButton(label,settingsDialog_);visual->addWidget(b);
        connect(b,&QPushButton::clicked,this,[this,key,fallback,label]{
            const QColor c=QColorDialog::getColor(QColor(catarina::visual::color(QSettings{},key,fallback)),settingsDialog_,label);
            if(c.isValid()){QSettings().setValue(key,c.name());applyStudioVisual();refreshPlaylist();}
        });
    };
    const auto t=catarina::visual::base(QSettings{});
    chooseVisualColor("Fundo do estúdio","visual/fundo",t.bg);
    chooseVisualColor("Fundo dos painéis","visual/painel",t.panel);
    chooseVisualColor("Texto geral","visual/texto",t.text);
    chooseVisualColor("Cabeçalhos","visual/cabecalho",t.header);
    chooseVisualColor("Fundo do Acervo","visual/acervo_fundo",t.panel);
    chooseVisualColor("Texto do Acervo","visual/acervo_texto",t.text);
    chooseVisualColor("Seleção do Acervo","visual/acervo_selecao",t.selection);
    chooseVisualColor("Fundo dos comandos","visual/comandos_fundo",t.header);
    chooseVisualColor("Ícones da pré-escuta","visual/preview_icones","#79d6ff");
    chooseVisualColor("Cor da onda superior","visual/onda_cor","#ffa040");
    chooseVisualColor("Cursor da onda superior","visual/onda_cursor","#fff9eb");
    chooseVisualColor("Onda da botoneira","visual/botoneira_onda","#7de6f6");
    auto* individualColors=new QLabel("Cores dos cartões: individuais. Clique com o botão direito no cartão para editar a cor.",settingsDialog_);
    individualColors->setWordWrap(true);visual->addWidget(individualColors);
    chooseVisualColor("Letras dos cartões da botoneira","visual/botoneira_texto","#f6fcff");
    auto visualSize=[this,visual](const QString& label,const QString& key,int lo,int hi,int value){
        auto* box=new QSpinBox(settingsDialog_);box->setRange(lo,hi);box->setPrefix(label+": ");box->setSuffix(" px");
        box->setValue(catarina::visual::number(QSettings{},key,value,lo,hi));box->setProperty("visualDefault",value);visual->addWidget(box);
        connect(box,qOverload<int>(&QSpinBox::valueChanged),this,[this,key](int v){QSettings().setValue(key,v);applyStudioVisual();refreshPlaylist();});
    };
    visualSize("Fonte da playlist","visual/lista_fonte",10,20,12);
    visualSize("Altura das linhas","visual/lista_altura",25,55,30);
    visualSize("Fonte dos cartões AGORA/PRÓXIMO","visual/agora_fonte",12,24,16);
    visualSize("Borda do AGORA","visual/agora_borda",2,6,3);
    visualSize("Altura extra do AGORA","visual/agora_altura",0,60,0);
    visualSize("Fonte do Acervo","visual/acervo_fonte",10,20,12);
    visualSize("Altura dos cartões da botoneira","visual/botoneira_altura",25,200,122);
    visualSize("Altura dos atalhos TTS","visual/tts_altura",25,200,64);
    visualSize("Fonte dos cartões da botoneira","visual/botoneira_fonte",10,18,13);
    for(const auto& pair:QList<QPair<QString,QString>>{{"Playlist em negrito","visual/lista_negrito"},{"AGORA/PRÓXIMO em negrito","visual/agora_negrito"},{"Acervo em negrito","visual/acervo_negrito"},{"Botoneira em negrito","visual/botoneira_negrito"}}){
        auto* b=new QCheckBox(pair.first,settingsDialog_);b->setChecked(QSettings().value(pair.second,pair.second=="visual/agora_negrito"||pair.second=="visual/botoneira_negrito").toBool());b->setProperty("visualDefault",pair.second=="visual/agora_negrito"||pair.second=="visual/botoneira_negrito");visual->addWidget(b);
        connect(b,&QCheckBox::toggled,this,[this,key=pair.second](bool v){QSettings().setValue(key,v);applyStudioVisual();refreshPlaylist();});
    }
    auto* reorder=new QCheckBox("Personalizar ordem dos comandos da pré-escuta (arrastar)",settingsDialog_);
    reorder->setChecked(QSettings().value("visual/preview_reordenar",false).toBool());reorder->setProperty("visualDefault",false);visual->addWidget(reorder);
    connect(reorder,&QCheckBox::toggled,this,[this](bool v){QSettings().setValue("visual/preview_reordenar",v);if(libraryPanel_)libraryPanel_->applyCommandAppearance();});
    auto* seekOn=new QCheckBox("Permitir avançar/retroceder a música NO AR pelo progresso do cartão",settingsDialog_);
    seekOn->setChecked(QSettings().value("operacao/seek_ar",true).toBool());visual->addWidget(seekOn);
    connect(seekOn,&QCheckBox::toggled,this,[](bool v){QSettings().setValue("operacao/seek_ar",v);});
    auto* resetVisual=new QPushButton("Restaurar personalização geral (não altera cores individuais da playlist)",settingsDialog_);visual->addWidget(resetVisual);
    connect(resetVisual,&QPushButton::clicked,this,[this,themeBox]{if(QMessageBox::question(settingsDialog_,"Restaurar aparência","Restaurar os ajustes visuais gerais?")!=QMessageBox::Yes)return;QSettings().remove("visual");themeBox->setCurrentIndex(0);
        for(auto* box:settingsDialog_->findChildren<QSpinBox*>())if(box->property("visualDefault").isValid()){const QSignalBlocker b(box);box->setValue(box->property("visualDefault").toInt());}
        for(auto* box:settingsDialog_->findChildren<QCheckBox*>())if(box->property("visualDefault").isValid()){const QSignalBlocker b(box);box->setChecked(box->property("visualDefault").toBool());}
        applyStudioVisual();refreshPlaylist();});

    auto* appearance=makeCard(panels,"Marca da emissora","Logo exibido no estúdio.");
    addTool(appearance,"radio","ESCOLHER LOGO DA RÁDIO","Imagem principal do estúdio",[this]{
        const auto file=QFileDialog::getOpenFileName(this,"Logo do estúdio",{},
            "Imagens (*.png *.jpg *.jpeg *.webp)");
        if(!file.isEmpty()){
            QSettings().setValue("studio/logo",file);refreshStudioBrand();
        }
    });
    // R21Z18C — ajustes em tempo real; salvos via QSettings para o proximo inicio.
    auto* topVisual=makeCard(panels,"TOPO COMPACTO E VU ESTÉREO",
        "Marca ampliada, VU medido no sinal AR, cartões menores e relógio compacto.");
    auto addVisualSlider=[this,topVisual](const QString& text,const QString& key,
                                         int min,int max,int fallback,auto apply){
        auto* label=new QLabel(topVisual->parentWidget());
        auto* slider=new QSlider(Qt::Horizontal,topVisual->parentWidget());
        slider->setRange(min,max);slider->setValue(std::clamp(QSettings().value(key,fallback).toInt(),min,max));
        auto update=[this,label,text,key,apply](int v){
            label->setText(QString("%1: %2 px").arg(text).arg(v));
            QSettings().setValue(key,v);apply();
        };
        topVisual->addWidget(label);topVisual->addWidget(slider);
        connect(slider,&QSlider::valueChanged,this,update);
        label->setText(QString("%1: %2 px").arg(text).arg(slider->value()));
    };
    addVisualSlider("ALTURA DO TOPO","studio/topo_altura",84,138,98,[this]{applyTopHeaderAppearance();});
    addVisualSlider("LARGURA DA LOGO","studio/logo_largura",175,320,265,[this]{applyTopHeaderAppearance();});
    addVisualSlider("LARGURA DOS VUs","studio/vu_largura",160,270,210,[this]{applyTopHeaderAppearance();});
    addVisualSlider("ALTURA DOS COMANDOS DA PLAYLIST","studio/comandos_altura",51,94,61,[this]{
        if(studioCommandBar_)studioCommandBar_->applyAppearance();
        if(libraryPanel_)libraryPanel_->applyCommandAppearance();
    });
    auto* vuVisibility=new QCheckBox("Mostrar VU estéreo L/R no topo",settingsDialog_);
    vuVisibility->setChecked(QSettings().value("studio/vu_visivel",true).toBool());
    topVisual->addWidget(vuVisibility);
    connect(vuVisibility,&QCheckBox::toggled,this,[this](bool shown){
        QSettings().setValue("studio/vu_visivel",shown);applyTopHeaderAppearance();
    });
    auto* vuStyleLabel=new QLabel("MODELO DO VU",settingsDialog_);topVisual->addWidget(vuStyleLabel);
    auto* vuStyle=new QComboBox(settingsDialog_);
    vuStyle->addItems({"LED Broadcast", "Digital Moderno", "Analógico Clássico"});
    vuStyle->setCurrentIndex(std::clamp(QSettings().value("studio/vu_modelo",0).toInt(),0,2));
    topVisual->addWidget(vuStyle);
    connect(vuStyle,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this](int value){
        QSettings().setValue("studio/vu_modelo",value);
        if(studioVu_)studioVu_->setModel(value);
    });
    auto* vuNote=new QLabel("VU: medição dos buffers PCM de AR, Hora Certa e BG (Qt 6.8+). "
        "A pré-escuta não influencia. Confira a resposta no Windows com a saída AR isolada.",settingsDialog_);
    vuNote->setWordWrap(true);vuNote->setStyleSheet("color:#9fc9dd;");
    topVisual->addWidget(vuNote);
    auto* manualWeather=makeCard(panels,"Informação manual","Usada somente com a Meteored desativada.");
    auto* weatherLabel=new QLabel("TEXTO DO TEMPO",settingsDialog_);
    weatherLabel->setObjectName("settingsCardHint");
    manualWeather->addWidget(weatherLabel);
    auto* weather=new QLineEdit(QSettings().value("studio/tempo_manual").toString(),settingsDialog_);
    weather->setPlaceholderText("Ex.: 25°C, ensolarado");
    manualWeather->addWidget(weather);
    connect(weather,&QLineEdit::textChanged,this,[this](const QString& value){
        QSettings().setValue("studio/tempo_manual",value.left(70));refreshStudioBrand();
    });
    auto* premiumOptions=makeCard(panels,"Forma de onda",
        "Cartões independentes e linha de execução panorâmica.");
    auto* waveOn=new QCheckBox("Mostrar forma de onda grande no topo",settingsDialog_);
    waveOn->setChecked(QSettings().value("studio/wave_visivel",true).toBool());
    premiumOptions->addWidget(waveOn);
    connect(waveOn,&QCheckBox::toggled,this,[this](bool state){
        QSettings().setValue("studio/wave_visivel",state);
        if(premiumWaveFrame_)premiumWaveFrame_->setVisible(state&&CatarinaUsers::moduleVisible("wave"));
    });
    auto* waveHeightLabel=new QLabel("ALTURA DA ONDA (120 A 360 PIXELS)",settingsDialog_);
    premiumOptions->addWidget(waveHeightLabel);
    auto* height=new QSlider(Qt::Horizontal,settingsDialog_);
    height->setRange(120,360);height->setValue(QSettings().value("studio/wave_altura",180).toInt());
    premiumOptions->addWidget(height);
    connect(height,&QSlider::valueChanged,this,[this,waveHeightLabel](int value){
        QSettings().setValue("studio/wave_altura",value);
        if(premiumWaveform_)premiumWaveform_->setPanelHeight(value);
        waveHeightLabel->setText(QString("ALTURA DA ONDA: %1 PIXELS").arg(value));
    });
    waveHeightLabel->setText(QString("ALTURA DA ONDA: %1 PIXELS").arg(height->value()));
    auto* weatherOptions=makeCard(panels,"Meteorologia — Meteored",
        "Fonte única de previsão online. Cadastre a chave, pesquise e selecione a cidade.");
    auto* weatherVisual=makeCard(panels,"Aparência da meteorologia","Largura da informação do tempo no cabeçalho.");
    auto* weatherWidthSetting=new QSpinBox(settingsDialog_);
    weatherWidthSetting->setRange(160,320);weatherWidthSetting->setSuffix(" px");
    weatherWidthSetting->setPrefix("Largura da meteorologia: ");
    weatherWidthSetting->setValue(QSettings().value("studio/tempo_largura",200).toInt());
    weatherVisual->addWidget(weatherWidthSetting);
    connect(weatherWidthSetting,qOverload<int>(&QSpinBox::valueChanged),this,[this](int value){
        QSettings().setValue("studio/tempo_largura",value);applyTopHeaderAppearance();
    });
    auto* weatherOn=new QCheckBox("Ativar previsão Meteored",settingsDialog_);
    weatherOn->setChecked(QSettings().value("studio/tempo_online",false).toBool());
    weatherOptions->addWidget(weatherOn);
    connect(weatherOn,&QCheckBox::toggled,this,[this](bool state){
        QSettings().setValue("studio/tempo_online",state);
        if(!state)premiumLastWeatherOnline_.clear();
        refreshStudioBrand();
        if(premiumWeather_)premiumWeather_->refresh(true);
    });
    auto* termLink=new QLabel("<a href='https://dashboard.meteored.com/en/api'>Painel e termos da API Meteored</a>",settingsDialog_);
    termLink->setOpenExternalLinks(true);weatherOptions->addWidget(termLink);
    auto* meteoredConsent=new QCheckBox("Li os termos Meteored e confirmei autorização para uso na rádio",settingsDialog_);
    meteoredConsent->setChecked(QSettings().value("studio/meteored_terms",false).toBool());weatherOptions->addWidget(meteoredConsent);
    connect(meteoredConsent,&QCheckBox::toggled,this,[this](bool b){QSettings().setValue("studio/meteored_terms",b);refreshStudioBrand();if(premiumWeather_)premiumWeather_->refresh(true);});
    auto* keyButton=new QPushButton("CADASTRAR CHAVE METEORED",settingsDialog_);weatherOptions->addWidget(keyButton);
    connect(keyButton,&QPushButton::clicked,this,[this]{bool ok=false;const auto key=QInputDialog::getText(this,"Meteored","Chave API (Windows Credential Manager):",QLineEdit::Password,QString(),&ok);if(ok){const bool saved=StudioWeather::saveMeteoredKey(key.toUtf8());QMessageBox::information(this,"Meteored",saved?"Chave salva com segurança.":"Não foi possível salvar a chave.");if(saved&&premiumWeather_)premiumWeather_->refresh(true);}});
    const QSettings weatherSettings;
    auto* weatherCityCurrent=new QLabel(settingsDialog_);
    weatherCityCurrent->setTextFormat(Qt::PlainText);weatherCityCurrent->setWordWrap(true);
    weatherCityCurrent->setText(weatherSettings.value("studio/meteored_hash").toString().trimmed().isEmpty()
        ?QString("Cidade ativa: nenhuma selecionada")
        :QString("Cidade ativa: ")+weatherSettings.value("studio/tempo_cidade").toString());
    weatherOptions->addWidget(weatherCityCurrent);
    auto* weatherCitySearch=new QLineEdit(weatherSettings.value("studio/meteored_city_name","São João do Sul").toString(),settingsDialog_);
    weatherCitySearch->setPlaceholderText("Nome da cidade");weatherCitySearch->setMaxLength(120);
    weatherOptions->addWidget(weatherCitySearch);
    auto* weatherSearchButton=new QPushButton("PESQUISAR CIDADE",settingsDialog_);weatherOptions->addWidget(weatherSearchButton);
    auto* weatherResults=new QComboBox(settingsDialog_);weatherResults->setPlaceholderText("Selecione cidade, estado e país");
    weatherResults->setEnabled(false);weatherOptions->addWidget(weatherResults);
    auto* weatherSaveCity=new QPushButton("SALVAR CIDADE E ATUALIZAR",settingsDialog_);
    weatherSaveCity->setEnabled(false);weatherOptions->addWidget(weatherSaveCity);
    auto* weatherSearchStatus=new QLabel("Pesquise pelo nome; a cidade atual só muda quando você salvar.",settingsDialog_);
    weatherSearchStatus->setTextFormat(Qt::PlainText);weatherSearchStatus->setWordWrap(true);weatherOptions->addWidget(weatherSearchStatus);
    auto* weatherAdvancedCard=makeCard(panels,"Avançado — Meteored","Unidades e identificador técnico.");
    auto* weatherAdvanced=new QCheckBox("Mostrar ajustes técnicos",settingsDialog_);weatherAdvancedCard->addWidget(weatherAdvanced);
    auto* advancedWeatherBody=new QWidget(settingsDialog_);
    auto* advancedWeatherLayout=new QVBoxLayout(advancedWeatherBody);
    advancedWeatherLayout->setContentsMargins(0,0,0,0);
    weatherAdvancedCard->addWidget(advancedWeatherBody);advancedWeatherBody->hide();
    connect(weatherAdvanced,&QCheckBox::toggled,advancedWeatherBody,&QWidget::setVisible);
    auto* hashEdit=new QLineEdit(weatherSettings.value("studio/meteored_hash").toString(),settingsDialog_);
    hashEdit->setReadOnly(true);hashEdit->setPlaceholderText("Hash obtido pela pesquisa");advancedWeatherLayout->addWidget(hashEdit);
    connect(weatherResults,qOverload<int>(&QComboBox::currentIndexChanged),weatherSaveCity,[weatherSaveCity,weatherResults](int i){
        weatherSaveCity->setEnabled(i>=0&&!weatherResults->currentData().toMap().value("hash").toString().isEmpty());
    });
    connect(weatherCitySearch,&QLineEdit::textChanged,weatherResults,[weatherResults,weatherSaveCity]{
        weatherResults->clear();weatherResults->setEnabled(false);weatherSaveCity->setEnabled(false);
    });
    connect(weatherSearchButton,&QPushButton::clicked,this,[this,weatherCitySearch,weatherSearchButton,weatherResults,weatherSaveCity,weatherSearchStatus]{
        if(!premiumWeather_){weatherSearchStatus->setText("Meteorologia ainda não inicializada.");return;}
        weatherResults->clear();weatherResults->setEnabled(false);weatherSaveCity->setEnabled(false);
        weatherCitySearch->setEnabled(false);weatherSearchButton->setEnabled(false);weatherSearchStatus->setText("Pesquisando na Meteored...");
        premiumWeather_->searchLocations(weatherCitySearch->text(),weatherResults,
            [weatherCitySearch,weatherSearchButton,weatherResults,weatherSearchStatus](const QJsonArray& locations,const QString& error){
                weatherCitySearch->setEnabled(true);weatherSearchButton->setEnabled(true);
                if(!error.isEmpty()){weatherSearchStatus->setText(error);return;}
                QSignalBlocker block(weatherResults);
                for(const auto item:locations){
                    const auto loc=item.toObject();const auto hash=loc.value("hash").toString().trimmed();
                    const auto name=loc.value("name").toString().trimmed();if(hash.isEmpty()||name.isEmpty())continue;
                    QStringList parts{name};const auto description=loc.value("description").toString().trimmed();
                    const auto country=loc.value("country_name").toString().trimmed();
                    if(!description.isEmpty())parts<<description;if(!country.isEmpty())parts<<country;
                    const auto label=parts.join(" — ");
                    weatherResults->addItem(label,QVariantMap{{"hash",hash},{"name",name},{"label",label}});
                }
                weatherResults->setCurrentIndex(-1);weatherResults->setEnabled(weatherResults->count()>0);
                weatherSearchStatus->setText(weatherResults->count()>0
                    ?QString("%1 localização(ões). Escolha a correta e clique em SALVAR CIDADE E ATUALIZAR.").arg(weatherResults->count())
                    :QString("Nenhuma cidade encontrada. Tente outra grafia, com ou sem acentos."));
            });
    });
    connect(weatherCitySearch,&QLineEdit::returnPressed,weatherSearchButton,&QPushButton::click);
    connect(weatherSaveCity,&QPushButton::clicked,this,[this,weatherResults,weatherCityCurrent,weatherSearchStatus,hashEdit]{
        const auto selected=weatherResults->currentData().toMap();const auto hash=selected.value("hash").toString();
        const auto name=selected.value("name").toString();const auto label=selected.value("label").toString();
        if(hash.isEmpty()||name.isEmpty()||label.isEmpty())return;
        QSettings s;const bool changed=s.value("studio/meteored_hash").toString().trimmed()!=hash;
        s.setValue("studio/meteored_hash",hash);s.setValue("studio/meteored_city_name",name);s.setValue("studio/tempo_cidade",label);s.sync();
        weatherCityCurrent->setText("Cidade ativa: "+label);hashEdit->setText(hash);
        weatherSearchStatus->setText("Cidade salva. Confira a previsão no topo quando a consulta for concluída.");
        if(changed)premiumLastWeatherOnline_.clear();
        refreshStudioBrand();
        if(premiumWeather_){if(changed)premiumWeather_->locationChanged();else premiumWeather_->refresh(true);}
    });
    auto* meteoredInterval=new QSpinBox(settingsDialog_);meteoredInterval->setRange(60,1440);meteoredInterval->setSuffix(" min");meteoredInterval->setPrefix("Intervalo Meteored: ");meteoredInterval->setValue(QSettings().value("studio/meteored_minutes",60).toInt());weatherOptions->addWidget(meteoredInterval);
    connect(meteoredInterval,qOverload<int>(&QSpinBox::valueChanged),this,[](int n){QSettings().setValue("studio/meteored_minutes",n);});
    auto* windUnits=new QComboBox(settingsDialog_);windUnits->addItems({"Unidade vento não confirmada","km/h","m/s"});windUnits->setCurrentIndex(qMax(0,windUnits->findText(QSettings().value("studio/meteored_wind_unit").toString())));advancedWeatherLayout->addWidget(windUnits);
    connect(windUnits,qOverload<int>(&QComboBox::currentIndexChanged),this,[windUnits](int i){QSettings().setValue("studio/meteored_wind_unit",i?windUnits->currentText():QString());});
    auto* rainUnits=new QCheckBox("Confirmei que precipitação Meteored é em mm",settingsDialog_);rainUnits->setChecked(QSettings().value("studio/meteored_rain_unit").toString()=="mm");advancedWeatherLayout->addWidget(rainUnits);
    connect(rainUnits,&QCheckBox::toggled,this,[](bool b){QSettings().setValue("studio/meteored_rain_unit",b?QString("mm"):QString());});
    auto* testWeather=new QPushButton("TESTAR / ATUALIZAR PREVISÃO",settingsDialog_);weatherOptions->addWidget(testWeather);
    connect(testWeather,&QPushButton::clicked,this,[this,weatherSearchStatus]{if(premiumWeather_)premiumWeather_->refresh(true);weatherSearchStatus->setText(premiumWeather_?premiumWeather_->status():QStringLiteral("Meteorologia ainda não inicializada."));});
    addInfo(weatherOptions,"Temperatura estimada por modelo, não medida em estação local. "
        "Sem dados válidos da Meteored, o cartão e o TTS ficam sem informação meteorológica online. "
        "O texto manual só é exibido quando a consulta online está desativada.");
    panels->addStretch();

    // R21H - todos os campos de cores são APENAS visuais. Cada botão
    // atualiza a tela imediatamente e salva uma chave própria no QSettings.
    addNavigation("GRADE / MAPA / Playlist","notes");
    auto* palettePage=makePage("PERSONALIZAÇÃO","Cores da Playlist",
        "Defina cada cor independentemente. As mudanças aparecem na GRADE imediatamente e permanecem salvas ao reiniciar.");
    auto* previewCard=makeCard(palettePage,"Prévia das cores",
        "Observe o resultado antes de fechar; os cartões reais terão fundo sólido e texto sem tarja escura.");
    auto* sampleNow=new QLabel("▶  AGORA     Música que está tocando                                     02:18",settingsDialog_);
    auto* sampleNext=new QLabel("⏭  PRÓXIMO    Próxima música da programação                            03:01",settingsDialog_);
    auto* sampleGrade1=new QLabel("♪  MUSICAL / GRADE",settingsDialog_);
    auto* sampleGrade2=new QLabel("03:20     MÚSICA DO PROGRAMA",settingsDialog_);
    auto* sampleGrade3=new QLabel("00:12     VINHETA CATARINA FM",settingsDialog_);
    auto* sampleMap1=new QLabel("◖  COMERCIAL / MAPA",settingsDialog_);
    auto* sampleMap2=new QLabel("00:30     COMERCIAL DE EXEMPLO",settingsDialog_);
    auto* sampleMap3=new QLabel("00:10     VINHETA COMERCIAL",settingsDialog_);
    auto* sampleHistory=new QLabel("✓  ARQUIVO QUE JÁ TOCOU.mp3",settingsDialog_);
    for(auto* label:{sampleNow,sampleNext,sampleGrade1,sampleGrade2,sampleGrade3,
                      sampleMap1,sampleMap2,sampleMap3,sampleHistory}){
        label->setMinimumHeight(33);
        label->setIndent(12);
        label->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Minimum);
        previewCard->addWidget(label);
    }
    auto refreshPreview=[this,sampleNow,sampleNext,sampleGrade1,sampleGrade2,sampleGrade3,
                         sampleMap1,sampleMap2,sampleMap3,sampleHistory]{
        const auto c=catarina::ui::readPlaylistPalette(QSettings{});
        auto html=[](const QColor& c){return c.name(QColor::HexRgb);};
        auto style=[&](QLabel* label,const QColor& bg,const QColor& fg,int radius){
            label->setStyleSheet(QString("background:%1;color:%2;border-radius:%3px;"
                "font-weight:700;padding:5px;").arg(html(bg),html(fg)).arg(radius));
        };
        style(sampleNow,c.nowBg,c.nowText,9);style(sampleNext,c.nextBg,c.nextText,9);
        style(sampleGrade1,c.gradeHeader,c.blockText,6);
        style(sampleGrade2,c.gradeA,c.gradeText,3);
        if(QSettings().value("playlist/highlight_jingles",true).toBool())style(sampleGrade3,c.jingleBg,c.jingleText,3);
        else style(sampleGrade3,c.gradeB,c.gradeText,3);
        style(sampleMap1,c.mapHeader,c.blockText,6);
        style(sampleMap2,c.mapA,c.mapText,3);style(sampleMap3,c.mapB,c.mapText,3);
        style(sampleHistory,c.historyA,c.historyText,4);
    };
    auto* paletteOptions=makeCard(palettePage,"Editor de cores",
        "Clique em uma amostra para escolher a cor. GRADE e MAPA têm cores independentes para as linhas alternadas.");
    const auto addGroup=[this,paletteOptions,refreshPreview](const QString& caption,int first,int last){
        auto* label=new QLabel(caption,settingsDialog_);
        label->setObjectName("settingsCardTitle");
        label->setStyleSheet("color:#87d9ec;padding:10px 0px 2px 0px;font-size:14px;font-weight:800;");
        paletteOptions->addWidget(label);
        auto* grid=new QGridLayout;
        grid->setHorizontalSpacing(12);grid->setVerticalSpacing(9);
        const auto& entries=catarina::ui::playlistPaletteOptions();
        for(int index=first;index<=last;++index){
            const auto entry=entries[index];
            auto* item=new QWidget(settingsDialog_);
            auto* horizontal=new QHBoxLayout(item);
            horizontal->setContentsMargins(0,2,0,2);horizontal->setSpacing(10);
            auto* text=new QLabel(QString::fromUtf8(entry.label),item);
            text->setMinimumWidth(120);
            text->setWordWrap(true);
            horizontal->addWidget(text,1);
            auto* swatch=new QPushButton(item);
            swatch->setObjectName("paletteColorButton");
            swatch->setProperty("paletteKey",QString::fromLatin1(entry.key));
            swatch->setMinimumSize(94,36);
            swatch->setToolTip("Escolher: "+QString::fromUtf8(entry.label));
            auto updateSwatch=[swatch,entry]{
                const auto color=catarina::ui::playlistColor(QSettings{},entry.key,entry.fallback);
                const auto fg=color.lightness()<140?QStringLiteral("#ffffff"):QStringLiteral("#141b25");
                swatch->setText(color.name(QColor::HexRgb).toUpper());
                swatch->setStyleSheet(QString("QPushButton{background:%1;color:%2;"
                    "border:2px solid #668599;border-radius:8px;font-weight:800;}"
                    "QPushButton:hover{border:2px solid #ffffff;}")
                    .arg(color.name(),fg));
            };
            updateSwatch();
            horizontal->addWidget(swatch);
            grid->addWidget(item,(index-first)/2,(index-first)%2);
            connect(swatch,&QPushButton::clicked,settingsDialog_,
                    [this,entry,updateSwatch,refreshPreview]{
                const QColor selected=QColorDialog::getColor(
                    catarina::ui::playlistColor(QSettings{},entry.key,entry.fallback),
                    settingsDialog_,"Cor — "+QString::fromUtf8(entry.label));
                if(!selected.isValid())return;
                QSettings settings;
                settings.setValue(QString::fromLatin1(entry.key),selected.name(QColor::HexRgb));
                settings.sync();
                updateSwatch();
                applyPlaylistAppearance();
                refreshPlaylist();
                refreshPreview();
            });
        }
        paletteOptions->addLayout(grid);
    };
    addGroup("CARTÕES  •  AGORA E PRÓXIMO",0,6);
    addGroup("LISTA  •  FUNDO E SELEÇÃO",7,9);
    addGroup("GRADE MUSICAL  •  ALTERNÂNCIA",10,13);
    addGroup("MAPA COMERCIAL  •  ALTERNÂNCIA",14,17);
    addGroup("HISTÓRICO  •  ARQUIVOS ANTERIORES",18,21);
    addGroup("BLOCOS FIXOS E TÍTULOS",22,23);
    addGroup("CONTORNOS E VINHETAS",24,27);
    auto* outlineCheck=new QCheckBox("Exibir contornos dos blocos",settingsDialog_);
    outlineCheck->setChecked(QSettings().value("playlist/show_block_outline",true).toBool());
    paletteOptions->addWidget(outlineCheck);
    connect(outlineCheck,&QCheckBox::toggled,this,[this](bool b){
        QSettings().setValue("playlist/show_block_outline",b);refreshPlaylist();playlist_->viewport()->update();
    });
    auto* jingleCheck=new QCheckBox("Destacar vinhetas na GRADE",settingsDialog_);
    jingleCheck->setChecked(QSettings().value("playlist/highlight_jingles",true).toBool());
    paletteOptions->addWidget(jingleCheck);
    connect(jingleCheck,&QCheckBox::toggled,this,[this](bool b){
        QSettings().setValue("playlist/highlight_jingles",b);refreshPlaylist();
    });
    auto* restoreColors=new QPushButton("↺  RESTAURAR CORES ORIGINAIS DA PLAYLIST",settingsDialog_);
    restoreColors->setObjectName("settingsAction");
    restoreColors->setMinimumHeight(44);
    palettePage->addWidget(restoreColors);
    connect(restoreColors,&QPushButton::clicked,settingsDialog_,[this,refreshPreview]{
        if(QMessageBox::question(settingsDialog_,"Restaurar aparência",
            "Restaurar somente as cores da Playlist para os valores originais?"
            " A programação e o áudio não serão modificados.")!=QMessageBox::Yes)return;
        QSettings s;
        for(const auto& o:catarina::ui::playlistPaletteOptions())
            s.remove(QString::fromLatin1(o.key));
        s.remove("studio/playlist_cor");
        s.sync();
        for(auto* swatch:settingsDialog_->findChildren<QPushButton*>("paletteColorButton")){
            const QString key=swatch->property("paletteKey").toString();
            for(const auto& o:catarina::ui::playlistPaletteOptions()){
                if(key!=QString::fromLatin1(o.key))continue;
                const QColor color=catarina::ui::playlistColor(s,o.key,o.fallback);
                const auto fg=color.lightness()<140?QStringLiteral("#ffffff"):QStringLiteral("#141b25");
                swatch->setText(color.name().toUpper());
                swatch->setStyleSheet(QString("QPushButton{background:%1;color:%2;"
                    "border:2px solid #668599;border-radius:8px;font-weight:800;}"
                    "QPushButton:hover{border:2px solid #ffffff;}")
                    .arg(color.name(),fg));
                break;
            }
        }
        applyPlaylistAppearance();refreshPlaylist();refreshPreview();
    });
    refreshPreview();
    palettePage->addStretch();

    addNavigation("Atalhos de teclado","playlist");
    auto* shortcutPage=makePage("ATALHOS DE TECLADO","Operação",
        "Enter avança, Esc para a pré-escuta e T centraliza. Os demais começam desativados.");
    auto* shortcutCard=makeCard(shortcutPage,"Teclas","Clique no campo para definir uma tecla ou combinação. Vazio = desativado.");
    const QStringList shortcutIds{"advance","preview_stop","center","pause","advance_fade"};
    const QStringList shortcutNames{"Avançar (direto)","Parar pré-escuta","Centralizar","Pausar / retomar","Avançar com fade"};
    const QStringList shortcutDefaults{"Return","Esc","T","",""};
    QList<QKeySequenceEdit*> shortcutEdits;
    for(int i=0;i<shortcutIds.size();++i){
        auto* line=new QHBoxLayout;
        line->addWidget(new QLabel(shortcutNames.at(i),settingsDialog_),1);
        auto* edit=new QKeySequenceEdit(QKeySequence::fromString(QSettings().value(
            "shortcuts/"+shortcutIds.at(i),shortcutDefaults.at(i)).toString(),QKeySequence::PortableText),settingsDialog_);
        edit->setMaximumSequenceLength(1);edit->setClearButtonEnabled(true);
        edit->setMaximumWidth(220);shortcutEdits.append(edit);line->addWidget(edit);
        shortcutCard->addLayout(line);
    }
    auto* shortcutActions=new QHBoxLayout;
    auto* restoreShortcuts=new QPushButton("RESTAURAR PADRÃO",settingsDialog_);
    auto* saveShortcuts=new QPushButton("SALVAR ATALHOS",settingsDialog_);
    shortcutActions->addWidget(restoreShortcuts);shortcutActions->addWidget(saveShortcuts);
    shortcutCard->addLayout(shortcutActions);
    connect(restoreShortcuts,&QPushButton::clicked,this,[shortcutEdits,shortcutDefaults]{
        for(int i=0;i<shortcutEdits.size();++i)
            shortcutEdits.at(i)->setKeySequence(QKeySequence::fromString(shortcutDefaults.at(i),QKeySequence::PortableText));
    });
    connect(saveShortcuts,&QPushButton::clicked,this,[this,shortcutEdits,shortcutIds]{
        QList<QKeySequence> keys;
        auto normalized=[](QKeySequence k){return k==QKeySequence(Qt::Key_Enter)?QKeySequence(Qt::Key_Return):k;};
        for(auto* editor:shortcutEdits){
            auto key=editor->keySequence();
            if(!key.isEmpty()){
                const auto n=normalized(key);
                if(n==QKeySequence(Qt::Key_Delete)){
                    QMessageBox::warning(settingsDialog_,"Atalhos","Delete é reservado à edição da GRADE.");return;
                }
                for(const auto& old:keys)if(!old.isEmpty()&&normalized(old)==n){
                    QMessageBox::warning(settingsDialog_,"Atalhos","Uma mesma tecla não pode executar duas funções.");return;
                }
            }
            keys.append(key);
        }
        QSettings s;
        for(int i=0;i<keys.size();++i){
            const auto id=shortcutIds.at(i);
            const auto key=keys.at(i);
            s.setValue("shortcuts/"+id,key.toString(QKeySequence::PortableText));
            if(auto* shortcut=findChild<QShortcut*>("operatorShortcut_"+id)){
                if(id=="advance"&&key==QKeySequence(Qt::Key_Return))
                    shortcut->setKeys({key,QKeySequence(Qt::Key_Enter)});
                else shortcut->setKey(key);
            }
        }
        s.sync();
        statusLabel_->setText("Atalhos salvos.");
    });
    shortcutPage->addStretch();

    // R21S - personalizacao da barra principal, independente da operacao do AR.
    addNavigation("Barra de Comandos","playlist");
    auto* commandPage=makePage("BARRA DE COMANDOS","Seu estúdio, seus comandos",
        "Todos os 12 comandos permanecem na mesma barra, com rolagem horizontal. "
        "Arraste os ícones da própria barra para alterar a ordem.");
    auto* commandLook=makeCard(commandPage,"Estilo e dimensões",
        "A personalização é salva automaticamente e não modifica a execução do áudio.");
    auto* styleLine=new QHBoxLayout;
    auto* styleText=new QLabel("Estilo visual:",settingsDialog_);
    auto* commandStyle=new QComboBox(settingsDialog_);
    commandStyle->addItem("Moderno colorido","moderno");
    commandStyle->addItem("Clássico verde","classico");
    commandStyle->addItem("Compacto","compacto");
    commandStyle->addItem("Monocromático","monocromatico");
    commandStyle->addItem("Cores personalizadas","personalizado");
    commandStyle->setCurrentIndex(std::max(0,commandStyle->findData(QSettings().value("barra_comandos/estilo","moderno"))));
    styleLine->addWidget(styleText);styleLine->addWidget(commandStyle,1);commandLook->addLayout(styleLine);
    auto* sizeLine=new QHBoxLayout;
    auto* sizeLabel=new QLabel("Tamanho dos ícones:",settingsDialog_);
    auto* iconSize=new QSlider(Qt::Horizontal,settingsDialog_);
    iconSize->setRange(32,74);iconSize->setValue(std::clamp(QSettings().value("barra_comandos/tamanho",54).toInt(),32,74));
    auto* sizeValue=new QLabel(QString::number(iconSize->value())+" px",settingsDialog_);
    sizeLine->addWidget(sizeLabel);sizeLine->addWidget(iconSize,1);sizeLine->addWidget(sizeValue);
    commandLook->addLayout(sizeLine);
    auto* showNames=new QCheckBox("Mostrar nomes embaixo dos ícones",settingsDialog_);
    showNames->setChecked(QSettings().value("barra_comandos/nomes",false).toBool());
    commandLook->addWidget(showNames);
    auto* showGlow=new QCheckBox("Efeito iluminado",settingsDialog_);
    showGlow->setChecked(QSettings().value("barra_comandos/brilho",true).toBool());
    commandLook->addWidget(showGlow);
    const auto updateCommands=[this]{if(studioCommandBar_)studioCommandBar_->applyAppearance();
        if(libraryPanel_)libraryPanel_->applyCommandAppearance();};
    connect(commandStyle,&QComboBox::currentIndexChanged,settingsDialog_,[commandStyle,updateCommands](int){
        QSettings().setValue("barra_comandos/estilo",commandStyle->currentData());updateCommands();
    });
    connect(iconSize,&QSlider::valueChanged,settingsDialog_,[sizeValue,updateCommands](int size){
        sizeValue->setText(QString::number(size)+" px");QSettings().setValue("barra_comandos/tamanho",size);updateCommands();
    });
    connect(showNames,&QCheckBox::toggled,settingsDialog_,[updateCommands](bool show){
        QSettings().setValue("barra_comandos/nomes",show);updateCommands();
    });
    connect(showGlow,&QCheckBox::toggled,settingsDialog_,[updateCommands](bool enabled){
        QSettings().setValue("barra_comandos/brilho",enabled);updateCommands();
    });
    auto* commandColors=makeCard(commandPage,"Paleta de cores",
        "As cores personalizadas são aplicadas ao selecionar o estilo ‘Cores personalizadas’.");
    auto* chooseColors=new QHBoxLayout;
    auto* chooseGreen=new QPushButton("COR PRINCIPAL",settingsDialog_);
    auto* chooseRed=new QPushButton("COR EXCLUIR",settingsDialog_);
    chooseColors->addWidget(chooseGreen);chooseColors->addWidget(chooseRed);
    commandColors->addLayout(chooseColors);
    connect(chooseGreen,&QPushButton::clicked,settingsDialog_,[this,updateCommands]{
        QColor c=QColorDialog::getColor(QColor(QSettings().value("barra_comandos/cor_principal","#54d566").toString()),
            settingsDialog_,"Cor principal dos comandos");
        if(c.isValid()){QSettings().setValue("barra_comandos/cor_principal",c.name());updateCommands();}
    });
    connect(chooseRed,&QPushButton::clicked,settingsDialog_,[this,updateCommands]{
        QColor c=QColorDialog::getColor(QColor(QSettings().value("barra_comandos/cor_alerta","#ff5656").toString()),
            settingsDialog_,"Cor de exclusão");
        if(c.isValid()){QSettings().setValue("barra_comandos/cor_alerta",c.name());updateCommands();}
    });
    auto* visibility=makeCard(commandPage,"Comandos opcionais e ordem",
        "Arraste os ícones da barra para reorganizar. Os comandos INICIAR, PAUSAR, PRÓXIMO, STOP e EXCLUIR sempre estarão acessíveis.");
    auto* visGrid=new QGridLayout;
    int visIndex=0;
    for(const auto& spec:catarina::commands::specs()){
        auto* option=new QCheckBox(QString::fromUtf8(spec.name),settingsDialog_);
        option->setObjectName("commandVisibility");
        option->setChecked(catarina::commands::visible(spec));option->setEnabled(!spec.essential);
        option->setToolTip(spec.essential?"Comando essencial, sempre acessível":"Mostrar ou ocultar na barra");
        const QString id=QString::fromLatin1(spec.id);
        connect(option,&QCheckBox::toggled,settingsDialog_,[id,updateCommands](bool value){
            QSettings().setValue("barra_comandos/visivel/"+id,value);updateCommands();
        });
        visGrid->addWidget(option,visIndex/3,visIndex%3);++visIndex;
    }
    visibility->addLayout(visGrid);
    auto* resetBar=new QPushButton("RESTAURAR BARRA PADRÃO",settingsDialog_);
    resetBar->setObjectName("settingsAction");commandPage->addWidget(resetBar);
    connect(resetBar,&QPushButton::clicked,settingsDialog_,[=,this]{
        if(QMessageBox::question(settingsDialog_,"Restaurar barra",
            "Restaurar somente a aparência e a ordem da barra de comandos?")!=QMessageBox::Yes)return;
        QSettings().remove("barra_comandos");
        commandStyle->setCurrentIndex(0);iconSize->setValue(54);
        showNames->setChecked(false);showGlow->setChecked(true);
        for(auto* option:settingsDialog_->findChildren<QCheckBox*>("commandVisibility")){
            if(option->isEnabled())option->setChecked(true);
        }
        updateCommands();
    });
    commandPage->addStretch();

    addNavigation("Marcadores","microphone");
    auto* markers=makePage("MARCADORES","Edição individual de áudios",
        "Início útil, final útil, MIX de entrada e MIX de saída por arquivo.");
    auto* markerCard=makeCard(markers,"Marcadores do item selecionado",
        "Os ajustes individuais prevalecem sobre as configurações padrão do Mixer.");
    addTool(markerCard,"microphone","ABRIR EDITOR DE MARCADORES",
        "Pontos do áudio selecionado",[this]{editMarkersSelected();});
    addInfo(markerCard,"As alterações feitas no marcador individual são preservadas no acervo; não movem arquivos de áudio.");
    markers->addStretch();

    addNavigation("Diagnóstico","news");
    auto* diagnose=makePage("DIAGNÓSTICO","Registros e ocorrências",
        "Acompanhe mensagens operacionais para identificar problemas e verificar a execução.");
    auto* diagnoseCard=makeCard(diagnose,"Relatórios operacionais","Consulte as ocorrências registradas pelo Catarina.");
    addTool(diagnoseCard,"file","ABRIR OCORRÊNCIAS",
        "Histórico de eventos do programa",[this]{showOccurrences();});
    addTool(diagnoseCard,"news","MONITOR DE DESEMPENHO",
        "CPU, memória e rotinas lentas",[this]{
        if(auto* existing=settingsDialog_->findChild<QDialog*>("performanceMonitorRev6132")){
            existing->show();existing->raise();existing->activateWindow();return;
        }
        auto* monitor=new catarina::performance::MonitorDialog(settingsDialog_,performanceMonitor_);
        monitor->show();
    });
    auto* labTools=makeCard(diagnose,"Diagnóstico avançado — prévias técnicas","Ferramentas de teste preservadas para manutenção, sem ocupar o Mixer.");
    addTool(labTools,"headphones","TESTAR MIXAGEM","Ouvir a passagem fora do AR",[this]{
        if(airMix_->active()){
            QMessageBox::warning(this,"PLAY MIXADO","Pare o PLAY principal antes da prévia.");return;
        }
        showRealMixPreview(this,arPlayer_,arOutput_);
    });
    addTool(labTools,"playlist","PRÉVIA DA GRADE","Conferir passagens da grade",[this]{previewMixFromGrade();});
    addTool(labTools,"vinyl","PLAYLIST MIXADA — PRÉVIA","Testar uma sequência de áudios",[this]{previewPlaylistMixLab();});
    diagnose->addStretch();

    addNavigation("Sistema e Backup","folder");
    auto* system=makePage("SISTEMA","Backup e protecao do AR",
        "Copias verificaveis de GRADE, MAPA, RDS, cadastros, marcadores e ajustes.");
    auto* systemCard=makeCard(system,"Backup de seguranca",
        "Arquivos de configuracao, incluindo RDS, sem duplicar MP3/WAV da biblioteca.");
    addTool(systemCard,"folder","CRIAR BACKUP AGORA",
        "Escolher destino, copiar TXT, JSON operacional, acervo e ajustes",[this]{backupNow();});
    addTool(systemCard,"folder","ABRIR PASTA DE BACKUPS",
        "Abrir local padrao dos backups",[this]{
            QString folder=QSettings().value("backup/destino").toString();
            if(folder.isEmpty())folder=QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)+
                "/Catarina Automacao FM/Backups";
            QDir().mkpath(folder);
            QDesktopServices::openUrl(QUrl::fromLocalFile(folder));
        });
    addInfo(systemCard,"BACKUP SEM AUDIOS: arquivos JSON, TXT e INI + ajustes. "
        "Armazene em outra unidade; os MP3/WAV devem ser copiados por fora.");
    auto* protectionCard=makeCard(system,"Backup automatico R21Z18",
        "Copia configuracoes sem interromper a programacao e mantem versoes anteriores.");
    auto* backupPath=new QLineEdit(settingsDialog_);
    backupPath->setPlaceholderText("Escolha HD externo, pendrive ou pasta de rede para os dados");
    backupPath->setText(QSettings().value("backup/destino").toString());
    protectionCard->addWidget(backupPath);
    connect(backupPath,&QLineEdit::editingFinished,protectionCard,[backupPath]{
        QSettings().setValue("backup/destino",backupPath->text().trimmed());
    });
    addTool(protectionCard,"folder","ESCOLHER DESTINO DE BACKUP",
        "Selecione uma unidade externa ou de rede",[this,backupPath]{
          const auto folder=QFileDialog::getExistingDirectory(this,"Destino dos backups automaticos",
              backupPath->text(),QFileDialog::ShowDirsOnly|QFileDialog::DontResolveSymlinks);
          if(folder.isEmpty())return;
          backupPath->setText(folder);
          QSettings().setValue("backup/destino",folder);
        });
    auto* autoBackup=new QCheckBox("Backup automatico ativado",settingsDialog_);
    autoBackup->setChecked(QSettings().value("backup/ativo",false).toBool());
    protectionCard->addWidget(autoBackup);
    connect(autoBackup,&QCheckBox::toggled,protectionCard,[](bool value){
       QSettings().setValue("backup/ativo",value);
    });
    auto* interval=new QSpinBox(settingsDialog_);
    interval->setRange(15,1440);interval->setSuffix(" minutos");
    interval->setValue(std::clamp(QSettings().value("backup/intervalo_min",60).toInt(),15,1440));
    interval->setToolTip("Intervalo entre copias completas de dados; nunca inclui MP3/WAV.");
    protectionCard->addWidget(interval);
    connect(interval,QOverload<int>::of(&QSpinBox::valueChanged),protectionCard,[](int n){
       QSettings().setValue("backup/intervalo_min",n);
    });
    addTool(protectionCard,"folder","BACKUP DE DADOS AGORA",
        "Copia para o destino cadastrado em segundo plano",[this]{attemptAutomaticBackup(true);});
    addTool(protectionCard,"folder","VERIFICAR UM BACKUP",
        "Conferir cada arquivo do manifesto e SHA-256",[this]{
           const auto directory=QFileDialog::getExistingDirectory(this,"Pasta do backup a verificar",
               QSettings().value("backup/destino").toString());
           if(directory.isEmpty())return;
           const auto result=CatarinaBackup::verify(directory);
           if(result.ok)QMessageBox::information(this,"BACKUP INTEGRO",
                QString("Manifesto e %1 arquivos verificados. Nenhum arquivo foi modificado.")
                .arg(result.files));
           else QMessageBox::critical(this,"BACKUP INCOMPLETO OU INVALIDO",result.error);
        });
    addTool(protectionCard,"folder","RECUPERAR APOS FORMATACAO",
        "Usar assistente externo com Catarina fechado",[this]{
           QMessageBox::information(this,"Assistente de recuperacao",
              "Feche o Catarina e execute RECUPERAR_DADOS_APOS_FORMATACAO.bat na pasta do programa. "
              "Ele verifica o backup e protege os dados existentes antes da restauracao. "
              "Copie as pastas MP3/WAV separadamente; confira as placas antes do AR.");
        });
    auto* recoveryCard=makeCard(system,"Recuperacao automatica de falhas",
        "Monitor independente do AR, pulso de 5s, travamentos e reinicio limitado.");
    auto* recoveryToggle=new QCheckBox("Monitor externo ativado (proxima abertura)",settingsDialog_);
    recoveryToggle->setChecked(QSettings().value("recuperacao/monitor_ativo",true).toBool());
    recoveryCard->addWidget(recoveryToggle);
    connect(recoveryToggle,&QCheckBox::toggled,recoveryCard,[](bool enabled){
        QSettings().setValue("recuperacao/monitor_ativo",enabled);
    });
    addInfo(recoveryCard,"Apos falha, o Catarina pode reiniciar automaticamente, "
        "mas o AR continua parado ate a confirmacao do operador. "
        "Maximo de 2 reinicios em 10 minutos. O ponto seguro e apresentado na volta.");
    auto* refreshCard=makeCard(system,"Atualizar sem parar o AR",
        "Recarrega Biblioteca e visuais, mantendo o motor de audio rodando.");
    addTool(refreshCard,"refresh","ATUALIZAR INTERFACE (SEM PARAR O AR)",
        "Mesmo comando ↻ do cabeçalho do estúdio",[this]{refreshInterfaceWithoutStoppingAudio();});
    addTool(refreshCard,"refresh","REINICIAR INTERFACE SEM PARAR O AR",
        "Reabre o executavel e reconecta ao motor independente, sem iniciar outro player.",
        [this]{requestInterfaceRestart();});
    addInfo(refreshCard,"Reinicio protegido: disponivel durante musica estavel no motor independente.");
    system->addStretch();

    addNavigation("RDS","radio");
    auto* rdsPage=makePage("RDS / RADIO DATA SYSTEM","Texto enviado ao transmissor",
        "Arquivo local RDS/RDS.txt na raiz do executavel, atualizado com o que realmente esta no AR.");
    auto* rdsCard=makeCard(rdsPage,"Frase fora das musicas",
        "Utilizada em comerciais, vinhetas, pausas, Hora Certa, leituras e antes de iniciar a playlist.");
    auto* rdsPhraseLabel=new QLabel("FRASE PARA INTERVALOS / SEM MUSICA",settingsDialog_);
    rdsPhraseLabel->setObjectName("settingsCardHint");
    rdsCard->addWidget(rdsPhraseLabel);
    auto* rdsPhrase=new QLineEdit(settingsDialog_);
    rdsPhrase->setMaxLength(180);
    rdsPhrase->setPlaceholderText("Catarina FM 87.9 - A radio da nossa terra");
    rdsPhrase->setText(QSettings().value("rds/frase_intervalo",
        QStringLiteral("Catarina FM 87.9 - A rádio da nossa terra")).toString());
    rdsCard->addWidget(rdsPhrase);
    connect(rdsPhrase,&QLineEdit::textChanged,settingsDialog_,[this](const QString& value){
        QSettings().setValue("rds/frase_intervalo",value);
        updateRds(); // se estamos no intervalo, muda o RDS imediatamente
    });
    addInfo(rdsCard,"Durante músicas: ARTISTA – MÚSICA (titulo cadastrado). "
        "O Catarina nunca utiliza a fila do PRÓXIMO nem altera a programação/JSON.");
    addTool(rdsCard,"folder","ABRIR PASTA RDS",
        "RDS/RDS.txt na raiz do programa",[this]{
        const QString directory=QDir(QCoreApplication::applicationDirPath()).filePath("RDS");
        if(QDir().mkpath(directory))QDesktopServices::openUrl(QUrl::fromLocalFile(directory));
    });
    rdsPage->addStretch();

    // R21Z16: catalogo semanal por programa e locucoes A/B sem editar TXT.
    addNavigation("Programacao da Radio","radio");
    auto* radioPage=makePage("PROGRAMACAO DA RADIO","Programas e identidade sonora",
        "Cadastre dias, horarios, BG, ducking, voz da Hora Certa e pasta automatica de locucoes.");
    auto* programCard=makeCard(radioPage,"Programas e trilhas por horario",
        "Cada bloco usa o programa de seu horario planejado. Nunca troca a trilha apenas porque o AR atrasou.");
    addTool(programCard,"radio","CADASTRAR PROGRAMAS E TRILHAS",
        "Nome, codigo, dias, horario, volume BG, voz e ducking",[this]{
        showProgramacaoRadioDialog(settingsDialog_);
        scanAutomaticVoices();
        refreshEstimates();
    });
    // REV6.8: controles compactos de voz TTS e trilha. A voz e processada
    // em segundo plano na geracao; a trilha toca separada em tempo real.
    auto* ttsFxCard=makeCard(radioPage,"Voz TTS e trilha de fundo",
        "Ganho real na sintese WAV e trilha separada com ducking. Nao altera musicas nem comerciais.");
    auto* fxGain=new QSpinBox(settingsDialog_);
    fxGain->setRange(0,24);fxGain->setSuffix(" dB");fxGain->setPrefix("Ganho da voz: +");
    fxGain->setValue(std::clamp(QSettings().value("tts_fx/gain_db_v2",12).toInt(),0,24));
    fxGain->setToolTip("Amplificacao real no WAV, sem reducao global por pico. Ganho excessivo pode saturar. Vale para NOVAS geracoes.");
    connect(fxGain,QOverload<int>::of(&QSpinBox::valueChanged),ttsFxCard,[](int n){
        QSettings().setValue("tts_fx/gain_db_v2",n);
    });
    auto* fxCompressor=new QCheckBox("Compressor de voz (opcional; sem limitador)",settingsDialog_);
    fxCompressor->setChecked(QSettings().value("tts_fx/compressor",true).toBool());
    auto* voiceControls=new QHBoxLayout;
    voiceControls->addWidget(fxGain);voiceControls->addWidget(fxCompressor);
    ttsFxCard->addLayout(voiceControls);
    connect(fxCompressor,&QCheckBox::toggled,ttsFxCard,[](bool state){
        QSettings().setValue("tts_fx/compressor",state);
    });
    auto* normalizeTts=new QCheckBox("Uniformizar volume TTS na reprodução (FFmpeg, cache)",settingsDialog_);
    normalizeTts->setChecked(QSettings().value("tts_fx/auto_normalize_playback",false).toBool());
    ttsFxCard->addWidget(normalizeTts);
    connect(normalizeTts,&QCheckBox::toggled,ttsFxCard,[](bool on){QSettings().setValue("tts_fx/auto_normalize_playback",on);catarina::processing::scan();});
    auto* ttsBedHelp=new QLabel(
        "Trilha TTS opcional: pasta (sorteio a cada fala) OU arquivo fixo. "
        "Volume separado e ducking automatico; nao exige gerar outro WAV.",settingsDialog_);
    ttsBedHelp->setWordWrap(true);ttsFxCard->addWidget(ttsBedHelp);
    auto* ttsBedPath=new QLineEdit(settingsDialog_);
    ttsBedPath->setPlaceholderText("Nenhuma trilha — escolha pasta ou um arquivo de audio");
    ttsBedPath->setText(QSettings().value("tts_fx/bed_path").toString());
    ttsFxCard->addWidget(ttsBedPath);
    connect(ttsBedPath,&QLineEdit::editingFinished,ttsFxCard,[ttsBedPath]{
        QSettings().setValue("tts_fx/bed_path",ttsBedPath->text().trimmed());
    });
    auto* bedBrowse=new QHBoxLayout;
    auto* browseBedFolder=new QPushButton("PASTA DE TRILHAS",settingsDialog_);
    auto* browseBedFile=new QPushButton("TRILHA FIXA",settingsDialog_);
    auto* clearBed=new QPushButton("SEM TRILHA",settingsDialog_);
    bedBrowse->addWidget(browseBedFolder);bedBrowse->addWidget(browseBedFile);bedBrowse->addWidget(clearBed);
    ttsFxCard->addLayout(bedBrowse);
    connect(browseBedFolder,&QPushButton::clicked,ttsFxCard,[this,ttsBedPath]{
        const QString v=QFileDialog::getExistingDirectory(this,"Trilhas para TTS (aleatorias)",
            ttsBedPath->text());
        if(!v.isEmpty()){ttsBedPath->setText(v);QSettings().setValue("tts_fx/bed_path",v);}
    });
    connect(browseBedFile,&QPushButton::clicked,ttsFxCard,[this,ttsBedPath]{
        const QString v=QFileDialog::getOpenFileName(this,"Trilha fixa para TTS",ttsBedPath->text(),
            "Audio (*.mp3 *.wav *.flac *.ogg *.m4a *.aac)");
        if(!v.isEmpty()){ttsBedPath->setText(v);QSettings().setValue("tts_fx/bed_path",v);}
    });
    connect(clearBed,&QPushButton::clicked,ttsFxCard,[ttsBedPath]{
        ttsBedPath->clear();QSettings().remove("tts_fx/bed_path");
    });
    auto* bedLevel=new QSpinBox(settingsDialog_);
    bedLevel->setRange(-42,0);bedLevel->setSuffix(" dB");bedLevel->setPrefix("Volume da trilha: ");
    bedLevel->setValue(std::clamp(QSettings().value("tts_fx/bed_db_v2",-10).toInt(),-42,0));
    connect(bedLevel,QOverload<int>::of(&QSpinBox::valueChanged),ttsFxCard,[](int v){
        QSettings().setValue("tts_fx/bed_db_v2",v);
    });
    auto* duckLevel=new QSpinBox(settingsDialog_);
    duckLevel->setRange(0,30);duckLevel->setSuffix(" dB");duckLevel->setPrefix("Ducking durante voz: -");
    duckLevel->setValue(std::clamp(QSettings().value("tts_fx/duck_db_v2",0).toInt(),0,30));
    connect(duckLevel,QOverload<int>::of(&QSpinBox::valueChanged),ttsFxCard,[](int v){
        QSettings().setValue("tts_fx/duck_db_v2",v);
    });
    auto* aheadItems=new QSpinBox(settingsDialog_);
    aheadItems->setRange(1,3);aheadItems->setPrefix("Preparar Hora Certa: ");
    aheadItems->setSuffix(" audios antes");
    aheadItems->setValue(std::clamp(QSettings().value("tts_fx/hour_lead_items",2).toInt(),1,3));
    aheadItems->setToolTip("Usa a duracao real/estimada dos audios anteriores. Nao gera a hora com base em um horario fixo do bloco.");
    auto* bgControls=new QHBoxLayout;
    bgControls->addWidget(bedLevel);bgControls->addWidget(duckLevel);
    bgControls->addWidget(aheadItems);
    ttsFxCard->addLayout(bgControls);
    connect(aheadItems,QOverload<int>::of(&QSpinBox::valueChanged),ttsFxCard,[](int v){
        QSettings().setValue("tts_fx/hour_lead_items",v);
    });
    addInfo(ttsFxCard,"Hora Certa: prepara pelo tempo restante na sequencia real. "
        "Se a previsao variar ate 3 minutos, a voz pronta permanece valida; nada e regravado durante a reproducao.");
    addInfo(ttsFxCard,"Ganho aplicado apenas aos PROXIMOS WAV TTS gerados. Arquivos PRONTOS nao sao alterados automaticamente. "
        "Sem limitador: ganho excessivo pode saturar. Consulte DETALHES do TTS. A trilha usa outro player em paralelo; ducking 0 dB = sem reducao. Escute em saida de teste antes de transmitir.");
    auto* punctualitySettings=makeCard(radioPage,"CONTROLE DE PONTUALIDADE E PREVISAO ESTENDIDA",
        "Monitora os horarios de inicio de TODOS os programas e a contagem de PAUSA/TRILHA no dia seguinte.");
    auto* horizonChoice=new QComboBox(settingsDialog_);
    for(const int hours:{12,24,48,72})
        horizonChoice->addItem(QString::number(hours)+" horas",hours);
    horizonChoice->setCurrentIndex(horizonChoice->findData(
        catarina::punctuality::QtBridge::readHorizon(QSettings())));
    punctualitySettings->addWidget(new QLabel("HORIZONTE DA GRADE (PADRÃO 24H)",settingsDialog_));
    punctualitySettings->addWidget(horizonChoice);
    connect(horizonChoice,QOverload<int>::of(&QComboBox::currentIndexChanged),settingsDialog_,[this,horizonChoice](int idx){
        if(idx<0)return;
        QSettings settings;
        catarina::punctuality::QtBridge::writeHorizon(settings,horizonChoice->itemData(idx).toInt());
        refreshEstimates();
    });
    addTool(punctualitySettings,"clock","PONTUALIDADE DOS PROGRAMAS",
        "Lista de previsoes, tolerancia e escolha do marco exato de entrada",[this]{
        refreshEstimates();
        if(punctualityPanel_)punctualityPanel_->showDetails();
    });
    addInfo(punctualitySettings,"Contagem e previsao observacionais; apos PAUSA/TRILHA/TXT/FIXO, "
        "a chegada aos programas e CONDICIONAL. Se o dia futuro nao estiver carregado, "
        "o Catarina nao inventa o horario de entrada. Nenhum audio e alterado.");
    auto* voiceCard=makeCard(radioPage,"Locucoes automaticas A/B",
        "Exemplo: 22111500A.mp3 antes do bloco 15h de 22/11; 22111500B.mp3 no fim. O ano e de responsabilidade do operador.");
    addTool(voiceCard,"refresh","VERIFICAR PASTA DE LOCUCOES AGORA",
        "Importa A nos blocos futuros e B tambem no bloco atual, se ainda possivel",[this]{scanAutomaticVoices(true);});
    addInfo(voiceCard,"Funciona com arquivos gravados e arquivos TTS exportados para a pasta escolhida. "
        "Arquivos ainda sendo gravados nao sao importados. Em caso de mais de um A ou B para o mesmo bloco, "
        "o Catarina informa o conflito e nao escolhe ao acaso.");
    radioPage->addStretch();

    // B4: manter IDs originais das páginas para preservar atalhos e preferências.
    auto moveCard=[](QVBoxLayout* from,QVBoxLayout* to,QVBoxLayout* card){
        auto* frame=card->parentWidget();
        from->removeWidget(frame);to->addWidget(frame);
    };
    addNavigation("Meteorologia","cloud"); // 12
    auto* weatherPage=makePage("METEOROLOGIA","Meteorologia — Meteored","Chave, cidade, previsão e aparência.");
    moveCard(panels,weatherPage,weatherOptions);
    moveCard(panels,weatherPage,weatherVisual);
    moveCard(panels,weatherPage,manualWeather);
    moveCard(panels,weatherPage,weatherAdvancedCard);
    weatherPage->addStretch();
    addNavigation("Catarina TTS","microphone"); // 13
    auto* ttsPage=makePage("TTS","Catarina TTS","Locuções automáticas, vozes, prompts, APIs e trilhas.");
    auto* ttsLinks=makeCard(ttsPage,"Produção e cadastros","");
    addTool(ttsLinks,"microphone","ESTÚDIO TTS","Locutores, programas, prompts e produção",[this]{
        if(CatarinaUsers::mayTts())showIntegratedTtsProduction();
    });
    addTool(ttsLinks,"radio","APIs E MODELOS","Chaves Google e OpenAI, modelos e testes",[this]{
        if(CatarinaUsers::mayTts())showIntegratedTtsProduction(QString(),QStringLiteral("apis"));
    });
    moveCard(radioPage,ttsPage,ttsFxCard);
    ttsPage->addStretch();
    addNavigation("Usuários e permissões","radio"); // 14
    auto* userPage=makePage("USUÁRIOS","Usuários e permissões","Perfis de acesso e módulos visíveis.");
    auto* userCard=makeCard(userPage,"Perfis do estúdio","");
    addTool(userCard,"radio","GERENCIAR USUÁRIOS","Permissões, módulos, comandos e pastas por perfil",[this]{manageUsers();});
    userPage->addStretch();
    addNavigation("Emissora","radio"); // 15
    auto* stationPage=makePage("EMISSORA","Identidade da emissora","Logo, contatos e equipe real.");
    moveCard(panels,stationPage,appearance);
    auto* stationCard=makeCard(stationPage,"Dados para locução","Um único cadastro, compartilhado com o Estúdio TTS.");
    addTool(stationCard,"radio","DADOS DA RÁDIO E EQUIPE","Nome, frequência, slogan, telefone, site e apresentadores",[this]{
        if(CatarinaUsers::mayTts())showIntegratedTtsProduction(QString(),QStringLiteral("identidade"));
    });
    stationPage->addStretch();
    addNavigation("Botoneira e leitura","playlist"); // 16
    auto* boardPage=makePage("BOTONEIRA","Botoneira e leitura","Acesse os controles no próprio módulo, sem duplicar cadastros.");
    auto* boardCard=makeCard(boardPage,"Atalhos do estúdio","");
    auto openModule=[this](int index){
        if(!buttonsDock_||!buttonsDock_->isVisible()){
            QMessageBox::information(settingsDialog_,"Módulo oculto","Confira a visibilidade em Usuários e permissões.");return;
        }
        if(auto* moduleTabs=qobject_cast<QTabWidget*>(buttonsDock_->widget())){
            if(index>=0&&index<moduleTabs->count()&&moduleTabs->isTabVisible(index)&&moduleTabs->isTabEnabled(index)){
                moduleTabs->setCurrentIndex(index);settingsDialog_->hide();
            }else QMessageBox::information(settingsDialog_,"Módulo indisponível","Confira as permissões do perfil.");
        }
    };
    addTool(boardCard,"playlist","ABRIR BOTONEIRA","Abas, colunas e atalhos: menu do botão",[openModule]{openModule(0);});
    addTool(boardCard,"txt","ABRIR LEITURA","Textos e mini playlist",[openModule]{openModule(1);});
    addTool(boardCard,"microphone","ABRIR ATALHOS TTS","Criar, editar e arrastar comandos",[openModule]{openModule(2);});
    boardPage->addStretch();
    addNavigation("Streaming e retransmissão","radio"); // 17
    auto* streamPage=makePage("STREAMING","Streaming e retransmissão","Cadastre a fonte externa no Acervo e arraste a fonte salva para a GRADE ou MAPA. O cadastro permanece nos próximos dias.");
    auto* streamCard=makeCard(streamPage,"Retransmissão externa","Use uma URL direta de áudio fornecida pela emissora de origem.");
    addTool(streamCard,"radio","CONFIGURAR RETRANSMISSÃO","Nome, URL, duração, processamento em tempo real e pré-escuta",[this]{configureStreaming();});
    addInfo(streamCard,"Para entrada pontual, use o primeiro item de um bloco FIXO. Se o FX falhar, tenta o streaming original sem tratamento; se a conexão também falhar, a fila continua. Teste em uma saída de pré-escuta separada do AR.");
    streamPage->addStretch();

    addNavigation("Regras musicais","notes");
    auto* rulesPage=makePage("REGRAS MUSICAIS","Regras de programação musical",
        "Verificação de inclusões e movimentos manuais; preferência musical nos novos sorteios de pastas da GRADE.");
    auto* rulesCard=makeCard(rulesPage,"Intervalos mínimos (minutos)",
        "Zero desativa a regra. Artista, dupla e banda são identificados no nome Artista - Música, incluindo participações explícitas.");
    QSettings ruleSettings;
    const auto currentRules=catarina::rules::qt::policy(ruleSettings);
    auto* rulesForm=new QFormLayout;
    auto addRule=[this,rulesForm](const QString& label,const QString& key,int value){
        auto* spin=new QSpinBox(settingsDialog_);spin->setRange(0,1440);spin->setSpecialValueText("Desativada");spin->setValue(value);
        rulesForm->addRow(label,spin);
        connect(spin,qOverload<int>(&QSpinBox::valueChanged),this,[key](int v){QSettings().setValue("regras_musicais/"+key,v);});
    };
    addRule("Mesma música","musica",currentRules.track);
    addRule("Mesmo artista / dupla / banda","artista",currentRules.artist);
    addRule("Mesma pasta musical","pasta",currentRules.folder);
    addRule("Mesma vinheta","vinheta",currentRules.vinheta);
    rulesCard->addLayout(rulesForm);
    auto* checkPast=new QCheckBox("Verificar histórico real de execução",settingsDialog_);checkPast->setChecked(currentRules.past);
    auto* checkFuture=new QCheckBox("Verificar outras músicas programadas",settingsDialog_);checkFuture->setChecked(currentRules.future);
    rulesCard->addWidget(checkPast);rulesCard->addWidget(checkFuture);
    connect(checkPast,&QCheckBox::toggled,this,[](bool on){QSettings().setValue("regras_musicais/historico",on);});
    connect(checkFuture,&QCheckBox::toggled,this,[](bool on){QSettings().setValue("regras_musicais/futuro",on);});
    auto* ruleMode=new QComboBox(settingsDialog_);
    ruleMode->addItem("Avisar e permitir inclusão/movimento", "warn");
    ruleMode->addItem("Bloquear conflito", "block");
    ruleMode->addItem("Somente aviso no rodapé", "visual");
    ruleMode->setCurrentIndex(std::max(0,ruleMode->findData(ruleSettings.value("regras_musicais/modo","visual"))));
    rulesCard->addWidget(ruleMode);
    auto* suspendRules=new QCheckBox("Suspender verificações (mantém intervalos)",settingsDialog_);
    suspendRules->setChecked(ruleSettings.value("regras_musicais/suspensas",false).toBool());
    rulesCard->addWidget(suspendRules);
    auto* smartDrawRules=new QCheckBox("Sorteios inteligentes de novas músicas na GRADE",settingsDialog_);
    smartDrawRules->setChecked(ruleSettings.value("regras_musicais/sorteios_inteligentes",true).toBool());
    rulesCard->addWidget(smartDrawRules);
    connect(smartDrawRules,&QCheckBox::toggled,this,[](bool on){QSettings().setValue("regras_musicais/sorteios_inteligentes",on);});
    addInfo(rulesCard,"Nos novos sorteios de pastas musicais, considera os áudios anteriores da montagem com horários estimados. Se não houver opção ideal, escolhe a menos repetitiva. Não altera sorteios já fixados, comerciais ou músicas explícitas. A verificação de histórico real e de itens posteriores permanece nas edições manuais.");

    connect(suspendRules,&QCheckBox::toggled,this,[](bool on){QSettings().setValue("regras_musicais/suspensas",on);});
    auto* highlightRules=new QCheckBox("Destacar mesma música e mesmo artista ao selecionar uma faixa",settingsDialog_);
    highlightRules->setChecked(ruleSettings.value("regras_musicais/destaque",true).toBool());
    rulesCard->addWidget(highlightRules);
    connect(highlightRules,&QCheckBox::toggled,this,[this](bool on){
        QSettings().setValue("regras_musicais/destaque",on);
        if(playlist_){playlist_->setProperty("catarinaMusicHighlight",on);playlist_->viewport()->update();}
    });
    addInfo(rulesCard,"Faixa lateral vermelha: mesma música. Faixa lateral laranja: mesmo artista. O destaque não altera a ordem ou o áudio.");
    connect(ruleMode,&QComboBox::currentIndexChanged,this,[ruleMode](int){QSettings().setValue("regras_musicais/modo",ruleMode->currentData());});
    addInfo(rulesCard,"Horários futuros são estimativas; pausas, trilhas, durações desconhecidas e mixagem podem alterar o intervalo. O histórico de artistas passa a ser registrado a partir desta revisão. Sem identificação no nome não há como confirmar o artista.");
    rulesPage->addStretch();

    // Organizar conjuntos de atalhos em grade visual, sem criar barras de botoes gigantes.
    for(auto it=actionGroups.begin();it!=actionGroups.end();++it){
        if(it.value().size()<2)continue;
        auto* parentLayout=it.key();
        auto* grid=new QGridLayout;
        grid->setHorizontalSpacing(10);
        grid->setVerticalSpacing(10);
        for(int i=0;i<it.value().size();++i){
            auto* button=it.value().at(i);
            parentLayout->removeWidget(button);
            grid->addWidget(button,i/2,i%2);
        }
        parentLayout->addLayout(grid);
    }

    settingsTabs_->tabBar()->hide();
    const QStringList names={"Áudio e saídas","Mixagem e passagens","Acervo e pastas","GRADE e MAPA",
        "Aparência do estúdio","Cores da playlist","Barra de comandos","Marcadores","Avançado / diagnóstico",
        "Sistema e backup","RDS","Programas e horários","Meteorologia","Catarina TTS",
        "Usuários e permissões","Emissora","Botoneira e leitura","Streaming e retransmissão","Regras musicais"};
    const QStringList keywords={
        "mixer volume mute dispositivo placa som saída ar pré escuta fone",
        "crossfade transição sobreposição fade mix tempo categoria",
        "biblioteca acervo pasta arquivo áudio cadastro código ocultar hora certa gravada",
        "grade mapa playlist txt sincronização atualizar restaurar dia bloco programação manutenção",
        "layout aparência painel posição largura altura onda vu relógio dimensão",
        "paleta cor cores cartão agora próximo histórico grade mapa",
        "barra comandos iniciar pausar stop próximo ícone botões ordem tamanho",
        "marcador começo início fim final útil mix entrada saída áudio",
        "diagnóstico erro falha relatório ocorrência prévia teste laboratório",
        "sistema backup cópia segurança restauração recuperação monitor travamento",
        "rds transmissão transmissor texto frase intervalo",
        "programa programação horário bg pontualidade horizonte locução automática a/b",
        "meteorologia tempo meteored clima previsão cidade temperatura chuva sensação umidade vento hash lua api",
        "tts voz locutor prompt google openai api modelos ganho volume compressor trilha ducking hora certa geração",
        "usuário perfil acesso administração permissão visibilidade módulo",
        "emissora rádio logo marca identidade frequência slogan whatsapp telefone endereço site instagram equipe apresentador",
        "botoneira disparo botão aba colunas atalho leitura txt mini playlist tts",
        "streaming retransmissão voz brasil url internet rádio ao vivo transmissão externa",
        "regra repetição música artista cantor banda dupla intervalo pasta vinheta histórico conflito"};
    const QList<int> order={15,0,1,2,7,3,18,11,16,13,12,4,5,6,17,10,14,9,8};
    QList<QListWidgetItem*> items;
    while(nav->count())items.append(nav->takeItem(0));
    for(int id:order){
        auto* item=items.at(id);
        item->setText(names.at(id));item->setToolTip(keywords.at(id));nav->addItem(item);
    }
    auto normalize=[](const QString& input){
        QString out;
        for(QChar c:input.normalized(QString::NormalizationForm_D).toCaseFolded()){
            if(c.category()!=QChar::Mark_NonSpacing&&c.category()!=QChar::Mark_SpacingCombining&&c.category()!=QChar::Mark_Enclosing)out.append(c);
        }
        return out.simplified();
    };
    auto selectPage=[nav](int index){
        for(int row=0;row<nav->count();++row){
            if(nav->item(row)->data(Qt::UserRole).toInt()==index){nav->setCurrentRow(row);return;}
        }
    };
    auto navigate=[this,nav](int row){
        if(row<0||!settingsTabs_)return;
        auto* item=nav->item(row);if(!item||item->isHidden())return;
        const int id=item->data(Qt::UserRole).toInt();
        if(id<0||id>=settingsTabs_->count())return;
        settingsTabs_->setCurrentIndex(id);
        QSettings().setValue("ajustes/secao",id);
        if(id==2&&refreshSettingsFolders_)refreshSettingsFolders_();
    };
    connect(nav,&QListWidget::currentRowChanged,settingsDialog_,navigate);
    connect(nav,&QListWidget::itemClicked,settingsDialog_,[this,nav,navigate](QListWidgetItem* item){
        if(item&&settingsTabs_->currentIndex()!=item->data(Qt::UserRole).toInt())navigate(nav->row(item));
    });
    connect(settingsTabs_,&QTabWidget::currentChanged,settingsDialog_,[nav,settingsSearch,selectPage](int index){
        for(int row=0;row<nav->count();++row){
            if(nav->item(row)->data(Qt::UserRole).toInt()==index&&nav->item(row)->isHidden()){
                settingsSearch->clear();break;
            }
        }
        selectPage(index);
    });
    connect(settingsSearch,&QLineEdit::textChanged,settingsDialog_,[this,nav,sideFooter,keywords,normalize,selectPage](const QString& text){
        auto words=normalize(text).split(' ',Qt::SkipEmptyParts);
        for(const QString& ignored:{QString("de"),QString("da"),QString("do"),QString("das"),QString("dos"),QString("e")})words.removeAll(ignored);
        int visible=0;
        const QSignalBlocker blocker(nav);
        for(int row=0;row<nav->count();++row){
            auto* item=nav->item(row);const int id=item->data(Qt::UserRole).toInt();
            const QString haystack=normalize(item->text()+" "+keywords.value(id));
            bool matches=true;for(const auto& word:words)if(!haystack.contains(word)){matches=false;break;}
            item->setHidden(!matches);
            if(matches)++visible;
        }
        sideFooter->setText(words.isEmpty()?QString("%1 áreas de configuração").arg(visible):
            visible?QString("%1 área(s) encontrada(s)").arg(visible):QString("Nenhum ajuste encontrado. Tente outro termo."));
        // A seleção acompanha a página real, mesmo após limpar um filtro.
        nav->setCurrentRow(-1);
        for(int row=0;row<nav->count();++row){
            auto* item=nav->item(row);
            if(!item->isHidden()&&item->data(Qt::UserRole).toInt()==settingsTabs_->currentIndex()){
                selectPage(settingsTabs_->currentIndex());break;
            }
        }
        // Filtrar não altera a página ou seus dados. Clique no resultado para abrir.
    });
    const int index=std::clamp(QSettings().value("ajustes/secao",15).toInt(),0,settingsTabs_->count()-1);
    sideFooter->setText(QString("%1 áreas de configuração").arg(nav->count()));
    selectPage(index);
    if(refreshSettingsFolders_&&index!=2)refreshSettingsFolders_();

    auto* bottom=new QHBoxLayout;
    auto* footer=new QLabel("CATARINA FM  •  Configurações salvas automaticamente",settingsDialog_);
    footer->setStyleSheet("font-size:11px;color:#93b8cf;");
    bottom->addWidget(footer,1);
    auto* close=new QPushButton("FECHAR CONFIGURAÇÕES",settingsDialog_);
    close->setObjectName("settingsClose");
    close->setMinimumHeight(39);
    connect(close,&QPushButton::clicked,settingsDialog_,&QDialog::hide);
    bottom->addWidget(close);
    base->addLayout(bottom);
}

void MainWindow::setPanelsLocked(bool locked){
    panelsLocked_=locked;QSettings().setValue("studio/painel_travado",locked);
    QDockWidget::DockWidgetFeatures features=QDockWidget::NoDockWidgetFeatures;
    if(!locked)features=QDockWidget::DockWidgetMovable|QDockWidget::DockWidgetFloatable;
    for(auto* d:{playlistDock_,libraryDock_,buttonsDock_})if(d){
        d->setFeatures(features);
        // No modo de operacao, remover apenas a tarja redundante.
        // Desbloquear restaura a barra nativa para arrastar/flutuar os paineis.
        if(locked && !d->titleBarWidget()){
            auto* emptyTitle=new QWidget(d);
            emptyTitle->setFixedHeight(0);
            emptyTitle->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
            d->setTitleBarWidget(emptyTitle);
        }else if(!locked && d->titleBarWidget()){
            auto* oldTitle=d->titleBarWidget();
            d->setTitleBarWidget(nullptr);
            oldTitle->deleteLater();
        }
    }
    if(panelsLockButton_)panelsLockButton_->setText(locked?"🔒":"🔓");
}
void MainWindow::resetPanelLayout(){
    if(!studioHost_)return;
    for(auto* d:{playlistDock_,libraryDock_,buttonsDock_}){
        if(d->isFloating())d->setFloating(false);
        studioHost_->removeDockWidget(d);
    }
    studioHost_->addDockWidget(Qt::LeftDockWidgetArea,playlistDock_);
    studioHost_->splitDockWidget(playlistDock_,libraryDock_,Qt::Horizontal);
    studioHost_->splitDockWidget(libraryDock_,buttonsDock_,Qt::Horizontal);
    studioHost_->resizeDocks({playlistDock_,libraryDock_,buttonsDock_},{550,690,300},Qt::Horizontal);
    for(auto* d:{playlistDock_,libraryDock_,buttonsDock_})d->show();
    if(!CatarinaUsers::name().isEmpty())applyModuleVisibility();
    QSettings().setValue("studio/painel_estado",studioHost_->saveState(1));
}
void MainWindow::refreshMoonAppearance(){
    if(!studioMoonIcon_||!studioMoonPhase_)return;
    const double day=QDateTime::currentDateTimeUtc().toMSecsSinceEpoch()/86400000.0+2440587.5;
    const auto moon=catarina::astro::moonPhaseFromJulianDay(day);
    const bool waxing=moon.cycle<0.5;
    QString simple="LUA CRESCENTE";
    QString exact="Lua gibosa crescente";
    if(moon.cycle<0.035 || moon.cycle>=0.965){simple="LUA NOVA";exact="Lua nova";}
    else if(moon.cycle<0.215){simple="LUA CRESCENTE";exact="Lua crescente";}
    else if(moon.cycle<0.285){simple="QUARTO CRESCENTE";exact="Quarto crescente";}
    else if(moon.cycle<0.465){simple="LUA CRESCENTE";exact="Lua gibosa crescente";}
    else if(moon.cycle<0.535){simple="LUA CHEIA";exact="Lua cheia";}
    else if(moon.cycle<0.715){simple="LUA MINGUANTE";exact="Lua gibosa minguante";}
    else if(moon.cycle<0.785){simple="QUARTO MINGUANTE";exact="Quarto minguante";}
    else{simple="LUA MINGUANTE";exact="Lua minguante";}
    studioMoonPhase_->setText(simple);
    const QString info=QString("%1 • aproximadamente %2% de iluminação. "
        "Fase calculada astronomicamente, sem depender de internet.")
        .arg(exact).arg(qRound(moon.illumination*100));
    studioMoonIcon_->setToolTip(info);
    studioMoonPhase_->setToolTip(info);
    // Representacao local da Lua (hemisferio Sul: crescente iluminada a esquerda).
    QPixmap moonPixmap(26,26);moonPixmap.fill(Qt::transparent);
    QPainter painter(&moonPixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    const QRectF circle(2,2,22,22);
    painter.setPen(QPen(QColor("#98aec7"),0.8));
    painter.setBrush(QColor("#34475c"));painter.drawEllipse(circle);
    QPainterPath illuminated;
    const double cx=13.0,cy=13.0,r=11.0;
    const double terminator=std::cos(2*3.14159265358979323846*moon.cycle);
    auto outer=[r](double y){return std::sqrt(std::max(0.0,r*r-y*y));};
    constexpr int steps=48;
    for(int i=0;i<=steps;++i){
        const double y=-r+2*r*i/steps;
        const QPointF point(cx+(waxing?-1:1)*outer(y),cy+y);
        if(i==0)illuminated.moveTo(point);else illuminated.lineTo(point);
    }
    for(int i=steps;i>=0;--i){
        const double y=-r+2*r*i/steps;
        illuminated.lineTo(cx+(waxing?-terminator:terminator)*outer(y),cy+y);
    }
    illuminated.closeSubpath();
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor("#f7e5a8"));painter.drawPath(illuminated);
    painter.end();
    studioMoonIcon_->setPixmap(moonPixmap.scaled(studioMoonIcon_->size(),Qt::KeepAspectRatio,Qt::SmoothTransformation));
}

void MainWindow::applyTopHeaderAppearance(){
    const QSettings settings;
    const int h=std::clamp(settings.value("studio/topo_altura",98).toInt(),84,138);
    int logoWidth=std::clamp(settings.value("studio/logo_largura",265).toInt(),175,320);
    int vuWidth=std::clamp(settings.value("studio/vu_largura",210).toInt(),160,270);
    // Em janela estreita, preservar o acesso aos comandos de usuario e a
    // leitura dos cartoes. A preferencia de tamanho permanece salva intacta.
    using CatarinaUsers::moduleVisible;
    bool showWeather=moduleVisible("weather");
    int metricCount=0;
    if(topHeader_)for(auto* card:topHeader_->findChildren<QFrame*>()){
        const auto key=card->property("moduleKey").toString();
        if(!key.isEmpty()){const bool show=moduleVisible(key);card->setVisible(show);if(show)++metricCount;}
    }
    if(punctualityPanel_)punctualityPanel_->setVisible(moduleVisible("punctuality"));
    if(clockWrapper_)clockWrapper_->setVisible(moduleVisible("clock"));
    const int budget=std::max(1050,width()-24);
    int clockWidth=budget>=1500?218:178;
    const bool compactPunctuality=budget<1370;
    if(punctualityPanel_){
        punctualityPanel_->setCompact(compactPunctuality);
        punctualityPanel_->setFixedWidth(compactPunctuality?38:132);
    }
    const int weatherWidth=std::clamp(settings.value("studio/tempo_largura",200).toInt(),160,320);
    const int fixed=metricCount*118 + (moduleVisible("punctuality")?(compactPunctuality?38:132):0) + (showWeather?weatherWidth:0) + 112 + (moduleVisible("clock")?clockWidth:0) + 49;
    int available=budget-fixed;
    if(available<335&&showWeather){showWeather=false;available+=weatherWidth;}
    if(available<335&&moduleVisible("clock")){available+=clockWidth-155;clockWidth=155;}
    if(logoWidth+vuWidth>available){
        int excess=logoWidth+vuWidth-available;
        const int shrinkLogo=std::min(logoWidth-175,(excess+1)/2);
        logoWidth-=shrinkLogo;excess-=shrinkLogo;
        const int shrinkVu=std::min(vuWidth-160,excess);
        vuWidth-=shrinkVu;excess-=shrinkVu;
        logoWidth-=std::min(logoWidth-175,excess);
    }
    if(topHeader_)topHeader_->setFixedHeight(h);
    if(studioLogo_)studioLogo_->setFixedSize(logoWidth,std::max(36,h-24));
    if(title_)title_->setFixedWidth(logoWidth);
    if(studioVu_){
        studioVu_->setFixedSize(vuWidth,std::max(68,h-3));
        studioVu_->setVisible(moduleVisible("vu")&&settings.value("studio/vu_visivel",true).toBool());
    }
    if(weatherCard_){weatherCard_->setFixedWidth(weatherWidth);weatherCard_->setVisible(showWeather);}
    if(clockWrapper_){
        clockWidth=std::min(300,clockWidth+std::max(0,available-logoWidth-vuWidth));
        clockWrapper_->setFixedWidth(clockWidth);
        clockWrapper_->setFixedHeight(std::max(68,h-3));
        // Size by both the available width and height; no clipping at small resolutions.
        const int pixels=std::clamp(std::min((clockWidth-8)/5,h-35),26,58);
        if(studioClock_)studioClock_->setStyleSheet(QString("background:transparent;color:#f9fcff;font-size:%1px;font-weight:900;").arg(pixels));
    }
    // Reescala sempre a imagem original, nunca o pixmap ja reduzido.
    refreshStudioBrand();
}

void MainWindow::resizeEvent(QResizeEvent* event){
    QMainWindow::resizeEvent(event);
    if(topHeader_)applyTopHeaderAppearance();
}

void MainWindow::refreshStudioBrand(){
    if(studioWeather_){
        const QSettings settings;
        const QString manual=settings.value("studio/tempo_manual").toString().trimmed();
        const bool online=settings.value("studio/tempo_online",false).toBool()
            && premiumWeather_ && premiumWeather_->hasDisplayForecast() && !premiumLastWeatherOnline_.isEmpty();
        const bool olderCache=online&&premiumWeather_->displayFromOlderCache();
        const bool stale=!online&&premiumWeather_&&premiumWeather_->hasLastReading();
        QString temperature="—°C";
        QString description="SEM DADOS";
        QString symbol;
        QString source=settings.value("studio/tempo_online",false).toBool()?QString("Meteored"):QString();
        if(online){
            temperature=QString("%1°C").arg(premiumWeather_->celsius(),0,'f',0);
            description=premiumWeather_->condition();
            symbol=premiumWeather_->symbolCode();
            source=QString("%1 %2").arg(CatarinaWeatherPrompt::values.value("FONTE_TEMPO").toString())
                .arg(premiumWeather_->forecastTimeUtc().toLocalTime().toString("HH:mm"));
        }else if(stale){
            temperature=QString("%1°C").arg(premiumWeather_->celsius(),0,'f',0);
            description="DESATUALIZADO";
        }else if(!settings.value("studio/tempo_online",false).toBool()&&!manual.isEmpty()){
            const QRegularExpression pattern("(-?\\d+(?:[.,]\\d+)?)\\s*°?\\s*[cC]?");
            const auto match=pattern.match(manual);
            if(match.hasMatch()){
                temperature=match.captured(1).replace(',', '.')+"°C";
                description=manual.mid(match.capturedEnd()).remove(QRegularExpression("^[,;\\s-]+"));
                if(description.isEmpty())description="INFORMAÇÃO MANUAL";
            }else description=manual.left(27).toUpper();
            source="VALOR MANUAL";
            const auto lower=description.toLower();
            if(lower.contains("chuv")||lower.contains("garoa"))symbol="rain";
            else if(lower.contains("nublado")||lower.contains("nuvem"))symbol="cloudy";
            else if(lower.contains("sol")||lower.contains("ensolar"))symbol="clearsky_day";
        }
        studioWeather_->setText(temperature);
        studioWeather_->setStyleSheet(stale?"color:#b5b8be;font-size:31px;font-weight:900;":"color:#ffe1a3;font-size:31px;font-weight:900;");
        const auto weatherValues=online?premiumWeather_->displayValues():QJsonObject();
        const auto compactValue=[&weatherValues](const QString& key,const QString& suffix){
            const auto raw=weatherValues.value(key).toString().trimmed();
            if(raw.isEmpty())return QString();
            const auto number=raw.section(' ',0,0);
            bool ok=false;number.toDouble(&ok);
            return ok?number+suffix:QString();
        };
        const auto feels=compactValue("SENSACAO_TERMICA","°C");
        const auto minimum=compactValue("TEMPERATURA_MINIMA","°");
        const auto maximum=compactValue("TEMPERATURA_MAXIMA","°");
        const auto rain=compactValue("CHANCE_CHUVA_HOJE","%");
        const bool active=settings.value("studio/tempo_online",false).toBool();
        const QString fullCity=active&&settings.value("studio/meteored_hash").toString().trimmed().isEmpty()
            ?QString("SELECIONE A CIDADE")
            :settings.value("studio/tempo_cidade","São João do Sul / SC").toString();
        // Nome curto no topo; identificação administrativa completa no tooltip.
        QString city=fullCity;
        if(active&&!settings.value("studio/meteored_hash").toString().trimmed().isEmpty())
            city=settings.value("studio/meteored_city_name",fullCity).toString().trimmed();
        const int contentWidth=weatherCard_?std::max(1,weatherCard_->width()-6):154;
        if(studioWeatherCity_){
            studioWeatherCity_->setText(QFontMetrics(studioWeatherCity_->font()).elidedText(city.toUpper(),Qt::ElideRight,contentWidth));
        }
        if(studioWeatherCondition_){
            studioWeatherCondition_->setText(online?QString("<span style='font-size:8px;font-weight:400'>SENSAÇÃO</span><br/><span style='font-size:15px;font-weight:700'>%1</span>").arg(feels.isEmpty()?QString("—"):feels.toHtmlEscaped()):QString());
            studioWeatherCondition_->setVisible(online);
        }
        QString dailyLine=description.toUpper();
        if(online){
            dailyLine=QString("MÍN %1  /  MÁX %2").arg(minimum.isEmpty()?QString("—"):minimum,maximum.isEmpty()?QString("—"):maximum);
        }
        if(studioWeatherDaily_){
            studioWeatherDaily_->setText(QFontMetrics(studioWeatherDaily_->font()).elidedText(dailyLine,Qt::ElideRight,contentWidth));
        }
        if(studioWeatherRain_)studioWeatherRain_->setText(online?(olderCache?QString("PREVISÃO EM CACHE"):QString("CHUVA HOJE %1").arg(rain.isEmpty()?QString("—"):rain)):stale?QString("ÚLTIMA PREVISÃO %1").arg(premiumWeather_->forecastTimeUtc().toLocalTime().toString("HH:mm")):(!active&&!manual.isEmpty()?QString("VALOR MANUAL"):QString()));
        // REV6.13.7A: nunca mostrar o despejo de campos da API no hover.
        // Limitar o número de linhas, o comprimento e a fonte mesmo sobre
        // o QLabel de temperatura (31 px, negrito). Os dados TTS são intactos.
        const auto shortLine=[](const QString& value){
            const QString clean=value.simplified();
            return (clean.size()>44?clean.left(43)+QStringLiteral("…"):clean).toHtmlEscaped();
        };
        QStringList tooltipLines;
        tooltipLines<<shortLine(fullCity);
        if(online){
            tooltipLines<<shortLine(QString("Meteored • previsão %1").arg(
                premiumWeather_->forecastTimeUtc().toLocalTime().toString("dd/MM HH:mm")));
            tooltipLines<<shortLine(QString("Temperatura %1 | Sensação %2").arg(temperature,feels.isEmpty()?QString("—"):feels));
            tooltipLines<<shortLine(QString("%1 | Chuva %2").arg(dailyLine,rain.isEmpty()?QString("—"):rain));
        }else{
            if(!source.isEmpty())tooltipLines<<shortLine(source);
            tooltipLines<<shortLine(description);
        }
        if(olderCache)tooltipLines<<QStringLiteral("Previsão em cache, dentro da validade informada pelo provedor; não usada pelo TTS.");
        if(active&&!premiumWeatherStatus_.isEmpty())tooltipLines<<premiumWeatherStatus_.toHtmlEscaped();
        const QString detail=QStringLiteral("<qt><span style='font-size:11px;font-weight:normal'>")
            +tooltipLines.join(QStringLiteral("<br/>"))+QStringLiteral("</span></qt>");
        if(weatherCard_)weatherCard_->setToolTip(detail);
        for(auto* label:{studioWeather_,studioWeatherCity_,studioWeatherCondition_,
                         studioWeatherDaily_,studioWeatherRain_,studioWeatherIcon_}){
            if(label)label->setToolTip(detail);
        }
        if(studioWeatherSource_){
            // Espaço menor: a fonte e o horário continuam disponíveis no tooltip.
            const bool wide=contentWidth>=224;
            studioWeatherSource_->setFixedWidth(wide?90:52);
            studioWeatherSource_->setText(wide?source:(active?QString("Meteored"):QString()));
            studioWeatherSource_->setToolTip(detail);
            studioWeatherSource_->setVisible((wide&&!source.isEmpty())||(contentWidth>=184&&active));
        }
        if(studioWeatherIcon_){
            studioWeatherIcon_->setVisible(!symbol.isEmpty());
            if(!symbol.isEmpty()){
                QString iconId="weather";
                if(symbol.contains("thunder")||symbol.contains("rain")||symbol.contains("sleet")||symbol.contains("drizzle"))iconId="rain";
                else if(symbol.contains("cloudy")||symbol.contains("fog"))iconId="cloud";
                else if(symbol.contains("clearsky")||symbol.contains("fair"))iconId="sun";
                studioWeatherIcon_->setPixmap(catarina::icons::icon(iconId).pixmap(24,24));
            }
        }
    }
    if(studioLogo_){
        QPixmap image(QSettings().value("studio/logo").toString());
        if(image.isNull())image.load(":/icons/catarina_app.png");
        if(!image.isNull()){
            studioLogo_->setStyleSheet("background:transparent;border:0;");
            studioLogo_->setPixmap(image.scaled(
                studioLogo_->size(),Qt::KeepAspectRatio,Qt::SmoothTransformation));
        }else{
            studioLogo_->setPixmap(QPixmap());
            studioLogo_->setText("CATARINA FM");
            studioLogo_->setStyleSheet("background:transparent;border:0;color:#d7f0ff;"
                "font-weight:900;font-size:20px;letter-spacing:.6px;");
        }
    }
}
void MainWindow::closeEvent(QCloseEvent* e){
    const bool onAir=timeline_.hasStarted() ||
        (arPlayer_ && arPlayer_->playbackState()!=QMediaPlayer::StoppedState) ||
        (airMix_ && airMix_->active()) || programmedLeituraActive() || horaCertaActive_;
    if(onAir&&!CatarinaUsers::mayStop()){
        QMessageBox::information(this,"Encerramento bloqueado",
            "Este usuário não pode fechar o Catarina enquanto a programação estiver no AR. Troque para um usuário autorizado.");
        e->ignore();return;
    }
    const QString message=onAir?
        "A programacao esta em execucao. FECHAR O CATARINA IRA INTERROMPER O AUDIO NO AR.\n\n"
        "Deseja realmente encerrar o programa?":
        "Deseja realmente encerrar o Catarina Automacao FM?";
    if(QMessageBox::warning(this,"CONFIRMAR ENCERRAMENTO",message,
        QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes){
        e->ignore();return;
    }
    updateRds(true); // ao sair, o RDS nao deixa ultimo titulo de musica no ar
    if(studioHost_)QSettings().setValue("studio/painel_estado",studioHost_->saveState(1));
    QMainWindow::closeEvent(e);
}

void MainWindow::buildConnections() {
    connect(arVolume_, &QSlider::valueChanged, this, [this](int value) {
        if(fixedFading_)applyFixedFadeVolume();
        else {
            if (!transitioning_) arOutput_->setVolume(catarina::filevolume::output(value/100.0,directVolumePercent_));
            airMix_->setMasterVolume(arOutput_->isMuted()?0.:value/100.0);
            if(streamFx_)streamFx_->setMaster(arOutput_->isMuted()?0.:value/100.);
            if(horaMix_)horaMix_->setMasterVolume(arOutput_->isMuted()?0.0:value/100.0);
            if(voiceBackground_)voiceBackground_->setMaster(value/100.0,arOutput_->isMuted());
            updateProgrammedLeituraVolume(arOutput_->isMuted()?0.0:value/100.0);
        }
        updateArQuickRoute();
    });
    connect(preVolume_, &QSlider::valueChanged, this, [this](int value) {
        preOutput_->setVolume(catarina::filevolume::output(value/100.0,previewVolumePercent_));
        if(previewBackground_)previewBackground_->setMaster(value/100.0,preOutput_->isMuted());
        if(quickBoard_)quickBoard_->setChannelState(2,preOutput_->device(),value/100.0,preOutput_->isMuted());
    });
    connect(buttonVolume_, &QSlider::valueChanged, this, [this](int value) {
        buttonsOutput_->setVolume(value / 100.0);
        if(quickBoard_)quickBoard_->setChannelState(1,buttonsOutput_->device(),value/100.0,buttonsOutput_->isMuted());
    });
    connect(arOutput_,&QAudioOutput::mutedChanged,this,[this](bool muted){
        if(fixedFading_){applyFixedFadeVolume();return;}
        if(streamFx_)streamFx_->setMaster(muted?0.:arVolume_->value()/100.);
        if(dynamic_cast<RemoteAirMixSession*>(airMix_))airMix_->setMasterVolume(muted?0.:arVolume_->value()/100.);
        if(horaMix_)horaMix_->setMasterVolume(muted?0.0:arVolume_->value()/100.0);
        if(voiceBackground_)voiceBackground_->setMaster(arVolume_->value()/100.0,muted);
        updateProgrammedLeituraVolume(muted?0.0:arVolume_->value()/100.0);
    });
    arOutput_->setVolume(catarina::filevolume::output(arVolume_->value()/100.0,directVolumePercent_));
    preOutput_->setVolume(preVolume_->value()/100.0);
    buttonsOutput_->setVolume(buttonVolume_->value()/100.0);
    if(quickBoard_){
        updateArQuickRoute();
        quickBoard_->setChannelState(1,buttonsOutput_->device(),buttonVolume_->value()/100.0,buttonsOutput_->isMuted());
        quickBoard_->setChannelState(2,preOutput_->device(),preVolume_->value()/100.0,preOutput_->isMuted());
    }
    // Evitar reentrada no backend durante a notificacao de dispositivos.
    connect(mediaDevices_, &QMediaDevices::audioOutputsChanged, this,
        [this] { refreshDevices(); }, Qt::QueuedConnection);
    auto switchOutput = [this](QComboBox* combo, QAudioOutput* output) {
        const QByteArray id=combo->currentData().toByteArray();
        for(const auto& device:mediaDevices_->audioOutputs()){
            if(device.id()!=id)continue;
            if(output->device().id()!=id)output->setDevice(device);
            QSettings().setValue(output==preOutput_?"audio/placa_pre_id":"audio/placa_botoes_id",id);
            QSettings().sync();
            if(quickBoard_)quickBoard_->setChannelState(output==buttonsOutput_?1:2,
                device,(output==preOutput_?preVolume_:buttonVolume_)->value()/100.0,output->isMuted());
            return;
        }
    };
    // Somente uma escolha do operador pode mudar a saida oficial.
    connect(arDevice_, &QComboBox::activated, this, [this](int){selectArDevice();});
    connect(preDevice_, &QComboBox::currentIndexChanged, this, [this,switchOutput](int) {
        stopLibraryPreview(); // não mudar a placa de uma prévia em andamento
        switchOutput(preDevice_,preOutput_);
    });
    connect(buttonDevice_, &QComboBox::currentIndexChanged, this, [this,switchOutput](int) { switchOutput(buttonDevice_, buttonsOutput_); });

    connect(fade_, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        if (transitioning_) arOutput_->setVolume(value.toDouble());
    });
    connect(fade_, &QVariantAnimation::finished, this, [this] {
        if (transitioning_) advanceNow();
    });
    connect(arPlayer_, &QMediaPlayer::playbackStateChanged, this,
        [this](QMediaPlayer::PlaybackState state){
            if(state!=QMediaPlayer::PlayingState || !pendingDirectAudioStart_ ||
               !timeline_.hasStarted() || airMix_->active() || horaCertaActive_ ||
               arPlayer_->error()!=QMediaPlayer::NoError)return;
            const auto current=timeline_.current();
            if(!current || current->id!=pendingDirectAudioStart_->id ||
               !matchesDirectSource(toQt(pendingDirectAudioStart_->path)))return;
            const auto item=*pendingDirectAudioStart_;
            pendingDirectAudioStart_.reset(); // nao registrar retomada de pausa
            recordPlaylistAudioStart(item);
        });
    connect(arPlayer_, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus status) {
        if(!streamId_.isEmpty()){
            if(streamFxEnabled_)return;
            if(status==QMediaPlayer::EndOfMedia||status==QMediaPlayer::InvalidMedia)streamFault_=true;
            return;
        }
        if(airMix_->active())return;
        if (status != QMediaPlayer::EndOfMedia || transitioning_ || programmedPause_) return;
        if(horaCertaActive_)return; // trechos controlados por horaMix_
        const auto cur = timeline_.current();
        if(!cur || !matchesDirectSource(toQt(cur->path)))return;
        if(voiceBackground_ && voiceBackground_->hasVoice(toQt(cur->id))){
            if(pendingVoiceOutroId_==toQt(cur->id))return;
            pendingVoiceOutroId_=toQt(cur->id);
            const auto delay=voiceBackground_->outroFor(toQt(cur->id));
            voiceBackground_->finishVoice(toQt(cur->id));
            QTimer::singleShot(std::max(0,delay),this,[this,id=cur->id]{
                if(pendingVoiceOutroId_!=toQt(id))return;
                pendingVoiceOutroId_.clear();
                if(!airMix_->active() && timeline_.current() && timeline_.current()->id==id)
                    advanceNow();
            });
            return;
        }
        advanceNow();
    });
    connect(arPlayer_, &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error error, const QString& explanation) {
        if(!streamId_.isEmpty()){
            if(streamFxEnabled_)return;
            if(error!=QMediaPlayer::NoError){streamFault_=true;streamFailureReason_=explanation;}
            return;
        }
        if(airMix_->active() || horaCertaActive_)return;
        if (error == QMediaPlayer::NoError || !timeline_.hasStarted()) return;
        if(horaCertaActive_){
            appendOccurrence("HORA_CERTA_ERRO_AUDIO",horaCertaOcorrencia_+" | "+explanation);
            horaCertaActive_=false;horaCertaTrechos_.clear();
            statusLabel_->setText("HORA CERTA INTERROMPIDA: audio falhou; avancando com seguranca. "+explanation);
            advanceNow();return;
        }
        const auto cur = timeline_.current();
        if (!cur || !matchesDirectSource(toQt(cur->path))) return;
        missingItems_.insert(toQt(cur->id));
        statusLabel_->setText("FALHA NO AR: " + explanation + " — pulando item com erro");
        appendOccurrence("FALHA_AUDIO", toQt(cur->code)+" "+explanation);
        advanceNow();
    });
    connect(arPlayer_, &QMediaPlayer::durationChanged, this, [this](qint64 duration) { updateDuration(duration); });
    // No multimedia decoder for duration probing inside the GUI.
    durationProbeTimeout_=new QTimer(this);
    durationProbeTimeout_->setSingleShot(true);
    connect(durationProbeTimeout_,&QTimer::timeout,this,[this]{
        if(durationProbe_)completeDurationProbe(durationProbe_,0,true);
    });
    refreshTimer_ = new QTimer(this);
    refreshTimer_->setInterval(1000);
    connect(refreshTimer_, &QTimer::timeout, this, [this] {
    catarina::performance::Scope monitorScope(performanceMonitor_,catarina::performance::Operation::Refresh);
        tickStreaming();
        const bool streamActive=!streamId_.isEmpty();
        const qint64 position = streamActive?std::max<qint64>(0,streamStart_.msecsTo(QDateTime::currentDateTime())): horaMix_&&horaMix_->active()?horaMix_->currentPosition():
            (airMix_->active()?airMix_->currentPosition():arPlayer_->position());
        const qint64 duration = streamActive?std::max<qint64>(0,streamStart_.msecsTo(streamEnd_)):horaMix_&&horaMix_->active()?horaMix_->currentDuration():
            (airMix_->active()?airMix_->currentDuration():arPlayer_->duration());
        elapsedLabel_->setText(QString("DECORRIDO  %1 / %2")
            .arg(clockForSeconds(static_cast<int>(position/1000)))
            .arg(clockForSeconds(static_cast<int>(duration/1000))));
        progress_->setValue(duration > 0 ? static_cast<int>(std::clamp(position*1000/duration, qint64(0), qint64(1000))) : 0);
        // R21F: contador grande do cartao NO AR, sem sondar disco nem recriar tabela.
        if(gradeNowTime_ && gradeNowProgress_ && !programmedPause_ && !fixedWaiting_){
            gradeNowTime_->setText(duration>0 ?
                clockForSeconds(static_cast<int>(std::max<qint64>(0,duration-position+999)/1000)) : "--:--");
            if(!playlist_->seekingOnAir())gradeNowProgress_->setValue(progress_->value());
        }
        QString introText="INTRO/LOCUÇÃO: —";
        const auto onAir=timeline_.current();
        if(onAir && onAir->type==ItemType::Music && timeline_.hasStarted() &&
           gradeIntroMarks_.contains(toQt(onAir->id)) &&
           (airMix_->active() || arPlayer_->playbackState()!=QMediaPlayer::StoppedState)){
            const auto marks=gradeIntroMarks_.value(toQt(onAir->id));
            const qint64 markerMs=airMix_->active()?marks.second:marks.first;
            const qint64 msLeft=std::max<qint64>(0,markerMs-position);
            introText=msLeft>0?QString("FIM DA INTRO EM: %1").arg(
                clockForSeconds(static_cast<int>((msLeft+999)/1000)))
                :"FIM DA INTRO / ENTRADA DO VOCAL";
        }
        if(streamActive&&streamFx_&&streamFx_->playing())introText=streamFx_->meters();
        if(auto* remote=dynamic_cast<RemoteAirMixSession*>(airMix_);streamActive&&remote&&remote->streamMode()&&remote->streamConnected())introText=remote->streamMeters();
        introLabel_->setText(introText);
        refreshPremiumTimer(position,duration);
        updateRds(); // verifica o NO AR real; so grava em caso de mudanca
        // Texto técnico oculto. Falhas de operação continuam visíveis.
        if(statusLabel_){
            const QString warning=statusLabel_->text().toUpper();
            const bool urgent=warning.contains("ERRO")||warning.contains("FALHA")||
                warning.contains("BLOQUEADO")||warning.contains("NÃO ENCONTRADO")||
                warning.contains("INDISPONÍVEL")||warning.contains("AUSENTE")||
                warning.startsWith("REINÍCIO")||warning.startsWith("REINICIO");
            statusLabel_->setVisible(urgent);
            if(urgent){
                const QString style="color:#ffe7bc;background:#653426;border-radius:6px;padding:4px 9px;font-weight:bold;";
                if(statusLabel_->styleSheet()!=style)statusLabel_->setStyleSheet(style);
            }
        }
        refreshFixedIndicator(); // Atualiza somente estado interno de horários FIXOS.
        static int tick = 0;
        if (++tick % 5 == 0 && !QApplication::activeModalWidget() && !(manualForecastTimer_&&manualForecastTimer_->isActive())) refreshEstimates();
    });
    refreshTimer_->start();
    auto* clockIndexTimer=new QTimer(this);
    clockIndexTimer->setInterval(30000);
    connect(clockIndexTimer,&QTimer::timeout,this,[this]{refreshHoraCertaBanks();});
    clockIndexTimer->start();
    QTimer::singleShot(0,this,[this]{refreshHoraCertaBanks();});
    syncTimer_ = new QTimer(this);
    syncTimer_->setInterval(std::clamp(QSettings().value("txt/atualizacao_segundos",30).toInt(),10,300)*1000);
    connect(syncTimer_, &QTimer::timeout, this, [this]{ checkExternalTxt(); });
    syncTimer_->start();
    fixedTimer_=new QTimer(this);
    fixedTimer_->setInterval(100); // reagir a hora FIXA mesmo com playback longo
    fixedTimer_->setTimerType(Qt::PreciseTimer);
    connect(fixedTimer_, &QTimer::timeout, this, [this]{tickFixedSchedule();});
    fixedTimer_->start();
}

bool MainWindow::arRouteBusy() const {
    return !gradeIsStopped() || programmedLeituraActive() || horaCertaActive_ ||
        !streamId_.isEmpty() || (quickBoard_ && quickBoard_->routeActive(0));
}

bool MainWindow::arRouteReady() const {
    if(arDeviceNeedsConfirmation_ || arSelectedDeviceId_.isEmpty() ||
       arOutput_->device().id()!=arSelectedDeviceId_)return false;
    const auto devices=mediaDevices_->audioOutputs();
    return std::any_of(devices.begin(),devices.end(),[this](const QAudioDevice& d){
        return d.id()==arSelectedDeviceId_;});
}

void MainWindow::updateArQuickRoute(){
    if(quickBoard_)quickBoard_->setChannelState(0,
        arDeviceNeedsConfirmation_?QAudioDevice():arOutput_->device(),
        arVolume_->value()/100.0,arOutput_->isMuted());
}

void MainWindow::restoreArDeviceSelection(){
    const QSignalBlocker guard(arDevice_);
    int index=arDevice_->findData(arSelectedDeviceId_);
    if(index<0 && !arSelectedDeviceId_.isEmpty()){
        arDevice_->addItem("Dispositivo AR desconectado",arSelectedDeviceId_);
        index=arDevice_->count()-1;
    }
    arDevice_->setCurrentIndex(index);
}

void MainWindow::selectArDevice(){
    using namespace catarina::air_route;
    const auto requested=arDevice_->currentData().toByteArray();
    const auto devices=mediaDevices_->audioOutputs();
    const auto found=std::find_if(devices.begin(),devices.end(),[&](const QAudioDevice& d){return d.id()==requested;});
    switch(select(arRouteBusy(),requested==arSelectedDeviceId_,
                  !requested.isEmpty()&&found!=devices.end(),arDeviceNeedsConfirmation_)){
    case Selection::Keep: restoreArDeviceSelection();return;
    case Selection::Block:
        restoreArDeviceSelection();
        statusLabel_->setText("BLOQUEADO: troca da saída AR durante execução. Use STOP antes de trocar.");
        arDevice_->setToolTip(statusLabel_->text());
        appendOccurrence("PLACA_AR_TROCA_BLOQUEADA","Saida AR e reproducao mantidas.");
        return;
    case Selection::Unavailable:
        restoreArDeviceSelection();
        statusLabel_->setText("SAÍDA AR INDISPONÍVEL: selecione uma placa conectada.");return;
    case Selection::Apply: break;
    }
    if(preOutput_->device().id()==requested)stopLibraryPreview();
    if(arOutput_->device().id()!=requested || arDeviceNeedsConfirmation_)arOutput_->setDevice(*found);
    arSelectedDeviceId_=requested;
    QSettings().setValue("audio/placa_ar_id",requested);
    QSettings().sync();
    arDeviceNeedsConfirmation_=false;
    restoreArDeviceSelection();updateArQuickRoute();
    arDevice_->setToolTip("Saída oficial. Troca permitida somente com AR parado.");
    statusLabel_->setText("SAÍDA AR selecionada: "+found->description());
    appendOccurrence("PLACA_AR_SELECIONADA",found->description());
}

void MainWindow::refreshDevices() {
    catarina::performance::Scope monitorScope(performanceMonitor_,catarina::performance::Operation::Devices);
    using namespace catarina::air_route;
    const auto devices=mediaDevices_->audioOutputs();
    auto populate=[&](QComboBox* box){
        box->clear();
        for(const auto& d:devices)box->addItem(d.description(),d.id());
    };
    if(arSelectedDeviceId_.isEmpty()){
        const auto saved=QSettings().value("audio/placa_ar_id").toByteArray();
        if(!saved.isEmpty()){
            arSelectedDeviceId_=saved;
            for(const auto& d:devices)if(d.id()==saved){arOutput_->setDevice(d);break;}
        }
    }
    const bool available=std::any_of(devices.begin(),devices.end(),[this](const QAudioDevice& d){
        return d.id()==arSelectedDeviceId_;});
    const auto action=refresh(!arSelectedDeviceId_.isEmpty(),
        available && arOutput_->device().id()==arSelectedDeviceId_,arDeviceNeedsConfirmation_);
    {
        const QSignalBlocker guard(arDevice_);
        populate(arDevice_);
        if(action==Refresh::Initial && !devices.empty()){
            int chosen=arDevice_->findData(arOutput_->device().id());
            if(chosen<0)chosen=0;
            const auto& device=devices[chosen];
            arOutput_->setDevice(device); // fixa a placa explicitamente na primeira enumeracao
            arSelectedDeviceId_=device.id();
            QSettings().setValue("audio/placa_ar_id",arSelectedDeviceId_);
            arDevice_->setToolTip("Saída oficial. Troca permitida somente com AR parado.");
        }
        restoreArDeviceSelection();
    }
    if(action==Refresh::Missing || (action==Refresh::Initial && devices.empty())){
        const bool busy=arRouteBusy();
        arDeviceNeedsConfirmation_=true;
        updateArQuickRoute();
        if(busy)stopOnAir();
        appendOccurrence("PLACA_AR_DESCONECTADA","Saida oficial indisponivel; sem migracao automatica.");
    }
    if(arDeviceNeedsConfirmation_){
        arDevice_->setToolTip("Saída AR indisponível. Selecione uma placa conectada antes de iniciar.");
        statusLabel_->setText("SAÍDA AR INDISPONÍVEL: confirme uma placa conectada antes de iniciar.");
    }
    updateArQuickRoute();
    auto update = [&](QComboBox* box, QAudioOutput* output) {
        const QString key=output==preOutput_?"audio/placa_pre_id":"audio/placa_botoes_id";
        const QByteArray saved=QSettings().value(key).toByteArray();
        const QByteArray previous=saved.isEmpty()?box->currentData().toByteArray():saved;
        const QSignalBlocker guard(box);
        populate(box);
        int chosen=box->findData(previous);
        if(chosen<0&&!previous.isEmpty()){
            box->addItem("Dispositivo desconectado",previous);
            box->setCurrentIndex(box->count()-1);
            if(output==preOutput_)stopLibraryPreview();
            output->setMuted(true);
            if(quickBoard_)quickBoard_->setChannelState(output==buttonsOutput_?1:2,QAudioDevice(),0.0,true);
            return;
        }
        if(chosen<0)chosen=box->findData(output->device().id());
        if(chosen<0 && !devices.empty())chosen=0;
        box->setCurrentIndex(chosen);
        if(chosen>=0){
            const auto& device=devices[chosen];
            if(output->device().id()!=device.id()){
                if(output==preOutput_)stopLibraryPreview();
                output->setDevice(device);
            }
            if(quickBoard_)quickBoard_->setChannelState(output==buttonsOutput_?1:2,
                device,(output==preOutput_?preVolume_:buttonVolume_)->value()/100.0,output->isMuted());
        }
    };
    update(preDevice_,preOutput_);
    update(buttonDevice_,buttonsOutput_);
    refreshAuxiliaryOutputs();
    if(prePlayer_ && !preOutput_->device().isNull() &&
       preOutput_->device().id()==arOutput_->device().id() &&
       !prePlayer_->source().isEmpty())stopLibraryPreview();
}

void MainWindow::refreshAuxiliaryOutputs(){
    const auto devices=mediaDevices_->audioOutputs();
    for(int i=0;i<2;++i){
        auto* box=auxiliaryDevice_[i];if(!box)continue;
        const auto saved=QSettings().value(catarina::audio_routes::key(i+catarina::audio_routes::firstAux,"dispositivo")).toByteArray();
        {
            const QSignalBlocker guard(box);
            box->clear();box->addItem("Não configurada",QByteArray());
            for(const auto& device:devices)box->addItem(device.description(),device.id());
            int chosen=box->findData(saved);
            if(chosen<0&&!saved.isEmpty()){
                box->addItem("Dispositivo desconectado",saved);chosen=box->count()-1;
            }
            box->setCurrentIndex(std::max(0,chosen));
        }
        applyAuxiliaryOutput(i);
    }
}

void MainWindow::applyAuxiliaryOutput(int i){
    if(i<0||i>=2||!quickBoard_||!auxiliaryDevice_[i]||!auxiliaryVolume_[i]||!auxiliaryMute_[i])return;
    const auto id=auxiliaryDevice_[i]->currentData().toByteArray();
    QAudioDevice device;
    if(!id.isEmpty())for(const auto& candidate:mediaDevices_->audioOutputs()){
        if(candidate.id()==id){device=candidate;break;}
    }
    quickBoard_->setChannelState(i+catarina::audio_routes::firstAux,device,
        auxiliaryVolume_[i]->value()/100.0,auxiliaryMute_[i]->isChecked());
}

void MainWindow::markManualBlock(const std::string& id) {
    if(!id.empty())manualBlockIds_.insert(toQt(id));
}

void MainWindow::sealThroughCurrentBlock() {
    const auto current=timeline_.currentBlockId();
    if(!current)return;
    bool changed=false;
    for(const auto& block:timeline_.blocks()) {
        const QString id=toQt(block.id);
        if(!sealedBlockIds_.contains(id)) {
            sealedBlockIds_.insert(id);
            changed=true;
        }
        if(block.id==*current)break;
    }
    if(changed && !savePlan()) {
        statusLabel_->setText("FALHA AO SALVAR HISTÓRICO: sincronização externa suspensa.");
    }
}

namespace {
QString dailyGradePath(const QString& folder,const QDate& day){
    const QDir dir(folder);
    const QString full=day.toString("dd-MM-yyyy"), shortDate=day.toString("dd-MM-yy");
    for(const QString& name:{full,"Grade"+full,shortDate,"Grade"+shortDate}){
        const QString path=dir.filePath(name+".txt");
        if(QFileInfo::exists(path))return path;
    }
    return dir.filePath(full+".txt");
}
// Reconcile a changed weekly model into the auto-generated daily TXT.
 // Only future rows are affected and only while the daily file still matches
 // the last export. An external publication is NEVER overwritten.
void refreshOwnedGradeModel(const QString& folder,const QDate& day){
    const QString iso=day.toString(Qt::ISODate);
    const auto model=catarina::txt::readWindow(catarinaPathFromQt(folder),{},toStd(iso),1,true);
    if(!model.errors.empty()||model.blocks.empty())return;
    QJsonObject rows;
    for(const auto& block:model.blocks){
        const QString time=QTime(block.minuteOfDay/60,block.minuteOfDay%60).toString("HH:mm");
        QString line=(block.hardStart?(block.flexibleStart?"~":"!"):"")+time;
        if(!block.program.empty())line+=" ("+toQt(block.program)+")";
        if(!block.codes.empty())line+=" "+toQt(block.codes);
        rows.insert(time,line);
    }
    QSettings s;
    const QString modelKey="txt/model_snapshot/"+iso,ownerKey="txt/grade_owned/"+iso;
    const QByteArray newSnapshot=QJsonDocument(rows).toJson(QJsonDocument::Compact);
    const QByteArray oldSnapshot=s.value(modelKey).toByteArray();
    if(oldSnapshot.isEmpty()){s.setValue(modelKey,newSnapshot);return;}
    if(newSnapshot==oldSnapshot)return;
    const auto previous=QJsonDocument::fromJson(oldSnapshot).object();
    const QString path=dailyGradePath(folder,day);
    QFile f(path);
    if(!f.exists()){s.setValue(modelKey,newSnapshot);return;} // normal reader uses model
    if(QFileInfo(path).isSymLink()||!f.open(QIODevice::ReadOnly)||f.size()>1024*1024)return;
    const auto old=f.readAll();f.close();
    const auto oldHash=QCryptographicHash::hash(old,QCryptographicHash::Sha256).toHex();
    if(s.value(ownerKey).toByteArray()!=oldHash)return;
    const QString now=QTime::currentTime().toString("HH:mm");
    QMap<QString,QString> daily;
    const QRegularExpression heading("^([!~]?)([0-9]{2}:[0-9]{2})(?:[!~]?)(?:[ \\t].*)?$");
    for(const QString& raw:QString::fromUtf8(old).split('\n')){
        const auto line=raw.trimmed();if(line.isEmpty())continue;
        const auto m=heading.match(line);
        if(!m.hasMatch()||daily.contains(m.captured(2)))return;
        daily.insert(m.captured(2),line);
    }
    for(auto i=rows.begin();i!=rows.end();++i){
        if(i.key()<=now||previous.value(i.key())==i.value())continue;
        daily.insert(i.key(),i.value().toString());
    }
    // Do not delete a previously planned block implicitly: keep it available
    // until a deliberate edit of the daily file confirms its removal.
    QStringList lines;
    for(auto i=daily.begin();i!=daily.end();++i)lines<<i.value();
    const QByteArray out=lines.join('\n').toUtf8()+"\n";
    if(out!=old){
        // Recheck the live file just before the atomic replacement.
        QFile verify(path);if(!verify.open(QIODevice::ReadOnly)||verify.readAll()!=old)return;verify.close();
        const QString backups=QDir(folder).filePath("../BACKUP_GRADE_TXT");
        if(!QDir().mkpath(backups)||!QFile::copy(path,QDir(backups).filePath(
            day.toString("dd-MM-yyyy")+"_modelo_"+QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss_zzz")+".txt")))return;
        QSaveFile write(path);
        if(!write.open(QIODevice::WriteOnly)||write.write(out)!=out.size()||!write.commit())return;
        s.setValue(ownerKey,QCryptographicHash::hash(out,QCryptographicHash::Sha256).toHex());
    }
    s.setValue(modelKey,newSnapshot);
}

QByteArray fingerprintFor(const catarina::direct::Request& request,bool legacyResolver=false) {
    const QString grade=qtFileName(request.gradeFolder);
    const QString mapa=qtFileName(request.mapaFolder);
    if(grade.isEmpty() || mapa.isEmpty())return {};
    QCryptographicHash hash(QCryptographicHash::Sha256);
    // Reconciliar uma vez as fontes ja salvas com o resolvedor anterior.
    if(!legacyResolver)hash.addData(QByteArrayLiteral("CATARINA_RESOLVER_1_0_12|"));
    hash.addData(QByteArray::fromStdString(request.fromDate));
    auto includeFile=[&](const QString& fileName, qint64 limit)->bool {
        QFileInfo info(fileName);
        if(!info.isFile() || info.isSymLink() || info.size()>limit)return false;
        QFile file(fileName);
        if(!file.open(QIODevice::ReadOnly))return false;
        hash.addData(QFileInfo(fileName).absoluteFilePath().toUtf8());
        while(!file.atEnd()) {
            const auto bytes=file.read(65536);
            if(bytes.isEmpty() && file.error()!=QFile::NoError)return false;
            hash.addData(bytes);
        }
        return file.error()==QFile::NoError;
    };
    for(const QString& folder:{grade,mapa}) {
        const QDir dir(folder);
        if(!dir.exists())return {};
        hash.addData(dir.absolutePath().toUtf8());
        const auto files=dir.entryInfoList(QDir::Files|QDir::NoSymLinks, QDir::Name);
        if(files.size()>2000)return {};
        for(const auto& info:files) {
            if(!info.fileName().endsWith(".txt",Qt::CaseInsensitive))continue;
            if(!includeFile(info.absoluteFilePath(),1024*1024))return {};
        }
    }
    if(!includeFile(qtFileName(request.catalogFile),64LL*1024*1024) ||
       !includeFile(qtFileName(request.foldersFile),8LL*1024*1024))return {};
    const QString validity=qtFileName(catarina::catalog::Catalog::validityFile(request.catalogFile));
    if(QFileInfo::exists(validity) && !includeFile(validity,16LL*1024*1024))return {};
    // Journal so entra no digest quando existe; novo acervo pode ainda
    // nao ter criado o arquivo de selecoes.
    const QString journal=qtFileName(request.selectionsFile);
    if(QFileInfo::exists(journal) && !includeFile(journal,16LL*1024*1024))return {};
    return hash.result();
}
catarina::direct::Request syncReadRequest(const QString& ttsFolder){
    const QSettings settings;
    catarina::direct::Request request;
    request.gradeFolder=catarinaPathFromQt(settings.value("txt/gradeFolder").toString().trimmed());
    request.mapaFolder=catarinaPathFromQt(settings.value("txt/mapaFolder").toString().trimmed());
    request.catalogFile=catalogDataFile();request.foldersFile=registeredFoldersFile();
    request.selectionsFile=fixedSelectionsFile();request.ttsAudioFolder=toStd(ttsFolder);
    request.fromDate=QDate::currentDate().toString("yyyy-MM-dd").toStdString();
    request.days=3;request.allowPartialForSync=true;
    return request;
}
bool sameSyncReadRequest(const catarina::direct::Request& a,const catarina::direct::Request& b){
    return a.gradeFolder==b.gradeFolder&&a.mapaFolder==b.mapaFolder&&
        a.catalogFile==b.catalogFile&&a.foldersFile==b.foldersFile&&
        a.selectionsFile==b.selectionsFile&&a.ttsAudioFolder==b.ttsAudioFolder&&a.fromDate==b.fromDate;
}
}
QByteArray MainWindow::sourceFingerprint(bool legacyResolver) const {
    return fingerprintFor(syncReadRequest(QString()),legacyResolver);
}

bool MainWindow::ensureEditableGradeDay(const QDate& day,QString* issue,bool regenerate){
    if(issue)issue->clear();
    const QString folder=QSettings().value("txt/gradeFolder").toString().trimmed();
    if(folder.isEmpty() || !QFileInfo(folder).isDir()){
        if(issue)*issue="Configure primeiro a pasta GRADE nos Ajustes.";
        return false;
    }
    const QString target=dailyGradePath(folder,day);
    if(QFileInfo::exists(target)){
        if(QFileInfo(target).isSymLink() || !QFileInfo(target).isFile()){
            if(issue)*issue="TXT do dia nao e arquivo regular: "+target;
            return false;
        }
        // Um TXT existente so e substituido pela ACAO EXPLICITA do
        // administrador; no startup, sincronizacao e save jamais sobrescrever.
        if(!regenerate)return true;
    }
    if(unsavedChanges_ || timeline_.blocks().empty()){
        if(issue)*issue="Programacao ainda nao foi confirmada e salva.";
        return false;
    }
    const auto content=catarina::dailyEditableGradeTxt(timeline_.blocks(),
                                                        day.toString("yyyy-MM-dd").toStdString());
    if(content.empty()){
        if(issue)*issue="Nao ha GRADE musical exportavel para esta data.";
        return false;
    }
    if(regenerate && QFileInfo::exists(target)){
        // Backup fora da pasta GRADE para nao influenciar a descoberta de
        // modelos/assinaturas. Uma copia nunca e sobrescrita.
        const QString backupDir=QDir(folder).filePath("../BACKUP_GRADE_TXT");
        if(!QDir().mkpath(backupDir)){
            if(issue)*issue="Nao foi possivel criar a pasta de backup do TXT.";
            return false;
        }
        const QString suffix=QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss_zzz");
        const QString previous=QDir(backupDir).filePath(day.toString("dd-MM-yyyy")+"_"+suffix+".txt");
        if(!QFile::copy(target,previous)){
            if(issue)*issue="Falha no backup: o TXT anterior nao foi substituido.";
            return false;
        }
    }
    QSaveFile output(target);
    if(!output.open(QIODevice::WriteOnly)){
        if(issue)*issue="Nao foi possivel criar "+target;
        return false;
    }
    const QByteArray bytes(content.data(),static_cast<qsizetype>(content.size()));
    if(output.write(bytes)!=bytes.size() || !output.commit()){
        output.cancelWriting();
        if(issue)*issue="Falha ao gravar TXT da data; modelos preservados.";
        return false;
    }
    // Remember ownership so a later model change cannot overwrite a Maker
    // publication or a manual daily TXT edit.
    QSettings().setValue("txt/grade_owned/"+day.toString(Qt::ISODate),
        QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex());
    // Arquivo validado gerado a partir da grade salva: guardar fingerprint,
    // evitando sincronizacao fantasma de uma mudanca que o proprio app gerou.
    const QByteArray fingerprint=sourceFingerprint();
    if(!fingerprint.isEmpty()){
        const QByteArray old=lastSourceFingerprint_;
        lastSourceFingerprint_=fingerprint;
        if(!savePlan())lastSourceFingerprint_=old;
    }
    return true;
}

void MainWindow::openEditableGradeToday(){
    if(!requireAdmin())return;
    QString error;
    const auto day=QDate::currentDate();
    const QString folder=QSettings().value("txt/gradeFolder").toString().trimmed();
    const QString path=dailyGradePath(folder,day);
    if(QFileInfo::exists(path)){
        // O TXT personalizado pode ter ajustes que ainda nao entraram no AR.
        // So gerar de novo se o usuario solicitar expressamente; sempre backup.
        QMessageBox ask(this);
        ask.setWindowTitle("GRADE DO DIA - NOMES E VIRGULAS");
        ask.setText("O TXT desta data ja existe. Como deseja continuar?");
        ask.setInformativeText("Gerar novamente substitui a lista pelo estado salvo da Playlist, "
            "mas guarda uma copia do TXT anterior na pasta BACKUP_GRADE_TXT.");
        auto* open=ask.addButton("Abrir existente",QMessageBox::AcceptRole);
        auto* regenerate=ask.addButton("Gerar novamente (com backup)",QMessageBox::ActionRole);
        ask.addButton("Cancelar",QMessageBox::RejectRole);
        ask.exec();
        if(ask.clickedButton()==regenerate){
            if(!ensureEditableGradeDay(day,&error,true)){
                QMessageBox::warning(this,"TXT da GRADE",error);return;
            }
        }else if(ask.clickedButton()!=open)return;
    }else if(!ensureEditableGradeDay(day,&error)){
        QMessageBox::warning(this,"TXT da GRADE",error);return;
    }
    if(!QDesktopServices::openUrl(QUrl::fromLocalFile(path)))
        QMessageBox::information(this,"TXT da GRADE","Abra manualmente: "+path);
}

void MainWindow::restoreFutureBlockFromTxt() {
    if(!requireAdmin())return;
    // A operacao recupera SOMENTE um bloco ainda nao iniciado. Nunca
    // reinicia o motor, troca a data ou substitui toda a programacao.
    QSettings settings;
    catarina::direct::Request request;
    request.ttsAudioFolder=toStd(ttsAudioDir());
    request.gradeFolder=catarinaPathFromQt(settings.value("txt/gradeFolder").toString().trimmed());
    request.mapaFolder=catarinaPathFromQt(settings.value("txt/mapaFolder").toString().trimmed());
    request.catalogFile=catalogDataFile();
    request.foldersFile=registeredFoldersFile();
    request.selectionsFile=fixedSelectionsFile();
    request.fromDate=QDate::currentDate().toString("yyyy-MM-dd").toStdString();
    request.days=1;
    request.allowPartialForSync=true;
    const QByteArray fingerprint=sourceFingerprint();
    const auto loaded=prepareWithSmartMusic(request);
    if(!loaded.ready()){
        QMessageBox::warning(this,"TXT nao carregado",
            "Nao foi possivel carregar GRADE e MAPA de hoje. Confira o cadastro e os arquivos TXT.");
        return;
    }
    const auto activeBlock=timeline_.currentBlockId();
    bool afterActive=!activeBlock.has_value();
    QStringList labels;
    std::vector<std::string> ids;
    for(const auto& block:timeline_.blocks()){
        if(activeBlock && block.id==*activeBlock){afterActive=true;continue;}
        if(!afterActive || block.date!=request.fromDate)continue;
        if(!activeBlock){
            const int minuteNow=QTime::currentTime().hour()*60+QTime::currentTime().minute();
            if(block.minuteOfDay<=minuteNow)continue;
        }
        const auto source=std::find_if(loaded.prepared.timeline.blocks().begin(),
            loaded.prepared.timeline.blocks().end(),
            [&](const catarina::Block& b){return b.id==block.id;});
        if(source==loaded.prepared.timeline.blocks().end())continue;
        ids.push_back(block.id);
        labels<<QString("%1 %2 | %3 | %4 itens na Playlist / %5 no TXT")
            .arg(QString::number(block.minuteOfDay/60).rightJustified(2,'0')+
                 ":"+QString::number(block.minuteOfDay%60).rightJustified(2,'0'))
            .arg(block.type==catarina::BlockType::Commercial?"MAPA":"GRADE")
            .arg(toQt(block.label))
            .arg(static_cast<qulonglong>(block.items.size()))
            .arg(static_cast<qulonglong>(source->items.size()));
    }
    if(labels.isEmpty()){
        QMessageBox::information(this,"Sem bloco futuro",
            "Nenhum bloco de hoje ainda nao iniciado foi encontrado no TXT. Nada foi alterado.");
        return;
    }
    bool ok=false;
    const QString selected=QInputDialog::getItem(this,"Recuperar um bloco pelo TXT",
        "Selecione SOMENTE o bloco futuro que ficou duplicado:",labels,0,false,&ok);
    if(!ok || selected.isEmpty())return;
    const auto at=labels.indexOf(selected);
    if(at<0 || static_cast<std::size_t>(at)>=ids.size())return;
    const auto& selectedId=ids[static_cast<std::size_t>(at)];
    const auto source=std::find_if(loaded.prepared.timeline.blocks().begin(),
        loaded.prepared.timeline.blocks().end(),
        [&](const catarina::Block& b){return b.id==selectedId;});
    if(source==loaded.prepared.timeline.blocks().end())return;
    const auto pendingForBlock=loaded.prepared.unresolvedSlots.find(selectedId);
    const std::set<std::size_t> pendingIndices=pendingForBlock==loaded.prepared.unresolvedSlots.end()
        ?std::set<std::size_t>{}:pendingForBlock->second;
    // R21Z16: a mesma vinheta pode estar duas vezes no TXT. A restauracao
    // deve fazer exatamente a mesma conciliacao segura da leitura automatica.
    const auto resolvedSource=timeline_.reconcileKnownPending(*source,pendingIndices);
    const std::size_t pendingCount=static_cast<std::size_t>(std::count_if(
        resolvedSource.items.begin(),resolvedSource.items.end(),
        [](const catarina::Item& item){return catarina::forecast::isPendingItem(item);}));
    const std::size_t reusedCount=pendingIndices.size()>=pendingCount?
        pendingIndices.size()-pendingCount:0;
    // A recuperacao e explicita: a ambiguidade da fonte nao pode impedir
    // a REMOCAO das duplicacoes. Em vez de adivinhar qual mp3 escolher,
    // deixamos apenas o item PENDENTE, com duracao zero, sem reproduzir.
    const QString reusedWarning=reusedCount?
        QString("\n%1 referencia(s) reutilizada(s) com correspondencia exata no bloco anterior.")
            .arg(static_cast<qulonglong>(reusedCount)):QString();
    const QString pendingWarning=pendingCount?
        QString("\n\n%1 nome(s) ainda ambiguo(s)/ausente(s) no Acervo. "
                "Estes ficam como ITEM PENDENTE (0 segundos, sem tocar). "
                "Corrija-os no cadastro antes da transmissao oficial.")
            .arg(static_cast<qulonglong>(pendingCount)):QString();
    const QString restoreMessage=QStringLiteral(
        "ATENCAO: o bloco selecionado sera reconstruido conforme o TXT atual.\n\n"
        "Isso pode REMOVER audios inseridos manualmente naquele bloco e corrigir duplicacoes antigas.\n"
        "O NO AR e o historico serao mantidos.\n\n"
        "Uma copia do JSON operacional sera salva antes da alteracao.")
        +reusedWarning+pendingWarning+QStringLiteral("\n\nDeseja restaurar SOMENTE este bloco?");
    if(QMessageBox::warning(this,"Confirmar restauracao do bloco",restoreMessage,
        QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
    if(sourceFingerprint()!=fingerprint || timeline_.currentBlockId()!=activeBlock){
        QMessageBox::warning(this,"Fonte ou reproducao alterada",
            "A programacao ou a posicao NO AR mudou durante a conferencia. Reabra a ferramenta.");
        return;
    }
    auto updated=timeline_;
    std::string reason;
    // Nao reentrar na mesclagem de origem: reconstruir EXATAMENTE a lista
    // do TXT selecionado, inclusive exclusoes; sem duplicacao por indice.
    if(!updated.restoreUnstartedBlock(resolvedSource,request.fromDate,reason)){
        QMessageBox::warning(this,"Bloco preservado",
            "Restauracao nao aplicada: "+toQt(reason)+"\nA Playlist foi mantida.");
        return;
    }
    if(!flushLegacyMirror())return;
    const QString operational=storagePath();
    const QString backup=operational+".antes-restaurar-bloco-"+
        QDateTime::currentDateTime().toString("yyyyMMdd-hhmmsszzz")+".json";
    if(QFileInfo::exists(operational) && !QFile::copy(operational,backup)){
        QMessageBox::critical(this,"Backup falhou","Restauracao cancelada sem alterar a Playlist.");
        return;
    }
    const auto prevTimeline=timeline_;
    const auto prevBaselines=sourceBaselines_;
    const auto prevManual=manualBlockIds_;
    const auto prevSealed=sealedBlockIds_;
    const auto prevManaged=syncManaged_;
    const auto prevFingerprint=lastSourceFingerprint_;
    timeline_=std::move(updated);
    const auto found=std::find_if(timeline_.blocks().begin(),timeline_.blocks().end(),
        [&](const catarina::Block& b){return b.id==selectedId;});
    if(found!=timeline_.blocks().end()){
        auto& signatures=sourceBaselines_[selectedId];
        signatures.clear();
        for(const auto& audio:found->items)
            signatures.push_back(catarina::Timeline::sourceSignature(audio));
    }
    manualBlockIds_.remove(toQt(selectedId));
    sealedBlockIds_.remove(toQt(selectedId));
    syncManaged_=true;
    lastSourceFingerprint_=sourceFingerprint();
    if(!savePlan()){
        timeline_=prevTimeline;sourceBaselines_=prevBaselines;
        manualBlockIds_=prevManual;sealedBlockIds_=prevSealed;
        syncManaged_=prevManaged;lastSourceFingerprint_=prevFingerprint;
        QMessageBox::critical(this,"Falha de gravacao","O bloco foi preservado. Consulte o disco.");
        return;
    }
    missingItems_.clear();
    refreshPlaylist();
    appendOccurrence("BLOCO_RESTAURADO_TXT",toQt(selectedId)+
        QString(" | pendentes: %1").arg(static_cast<qulonglong>(pendingCount)));
    const QString restoreResult=QStringLiteral(
        "O bloco futuro foi substituido pela sequencia atual do TXT, sem usar a "
        "mesclagem anterior. Confira visualmente a Playlist.")
        +(pendingCount?QString("\n\nATENCAO: %1 item(ns) PENDENTE(S) nao executara(ao) e soma(m) ZERO segundos. "
                              "Regularize os nomes no Acervo.")
                          .arg(static_cast<qulonglong>(pendingCount)):QString());
    QMessageBox::information(this,"Bloco reconstruido pelo TXT",restoreResult);
}

std::optional<catarina::radio::Program> MainWindow::radioProgramForItem(const std::string& id) const {
    for(const auto& block:timeline_.blocks())for(const auto& item:block.items){
        if(item.id!=id)continue;
        bool isVoice=item.type==ItemType::Tts || item.code=="AUTOLOC";
        if(item.type!=ItemType::Tts && item.type!=ItemType::Track && item.type!=ItemType::Pause && item.type!=ItemType::Txt && !item.path.empty()){
            const QSettings prefs;const auto k=catarina::fileprefs::key(toQt(item.path));
            const auto mode=prefs.value(k+"mode","default").toString();
            if(mode=="off")return std::nullopt;
            if(mode=="fixed")return catarina::fileprefs::fixedBed(prefs,k);
            if(mode=="inherit")isVoice=true;
        }
        if(!isVoice && item.type==ItemType::Other){
            // Locucoes manuais: reconhecer pelo tipo registrado no Acervo.
            catarina::catalog::FolderRegistry folders;
            std::string error;
            if(folders.load(registeredFoldersFile(),error)){
                const QString itemPath=QDir::cleanPath(toQt(item.path)).toCaseFolded();
                for(const auto& entry:folders.folders()){
                    const QString category=toQt(entry.category).toCaseFolded();
                    if(!category.contains("locu") && !category.contains("locução"))continue;
                    QString folderPath=QDir::cleanPath(toQt(entry.path)).toCaseFolded();
                    if(!folderPath.endsWith('/'))folderPath+='/';
                    if(itemPath.startsWith(folderPath)){
                        isVoice=true;break;
                    }
                }
            }
        }
        if(!isVoice)return std::nullopt;
        // REV6.8: trilha de TTS independente dos programas por horario.
        // Reutiliza ProgramBackground (mesma placa AR, loop e ducking).
        if(item.type==ItemType::Tts && item.code!="AUTOLOC"){
            QSettings fxSettings;
            TtsShortcuts::Entry entry;
            const bool known=ttsShortcuts_&&ttsShortcuts_->byCode(toQt(item.code),entry);
            const auto profile=catarina::ttsbed::resolve(fxSettings,known?entry.programId:QString(),known?entry.id:QString());
            const QString bedPath=profile.path;
            if(profile.mode=="off")return std::nullopt;
            if(!bedPath.isEmpty() && QFileInfo::exists(bedPath)){
                catarina::radio::Program bg;
                bg.code="TTS_BED";bg.name="TRILHA TTS";
                bg.bgFolder=toStd(bedPath);
                bg.bgDb=profile.db;
                bg.duckDb=profile.duck;
                bg.introMs=std::clamp(fxSettings.value("tts_fx/intro_ms",900).toInt(),0,5000);
                bg.outroMs=std::clamp(fxSettings.value("tts_fx/outro_ms",900).toInt(),0,5000);
                bg.attackMs=160;bg.releaseMs=500;bg.pauseMs=400;bg.ducking=bg.duckDb>0;
                return bg;
            }
            // A missing custom track must not choose a different program's track.
            if(known&&(catarina::ttsbed::read(fxSettings,"block",entry.id).mode!="inherit"||
                catarina::ttsbed::read(fxSettings,"program",entry.programId).mode!="inherit"))return std::nullopt;
        }
        const auto programs=readRadioPrograms();
        if(const auto* program=catarina::radio::findProgram(programs,block.date,block.minuteOfDay))
            return *program;
        return std::nullopt;
    }
    return std::nullopt;
}
int MainWindow::backgroundIntroForItem(const std::string& id) const {
    for(const auto& b:timeline_.blocks())for(const auto& item:b.items)if(item.id==id&&isRefrainTts(item))return -1;
    const auto p=radioProgramForItem(id);
    return p&&ProgramBackground::hasTrack(*p)?p->introMs:-1;
}
void MainWindow::beginBackgroundIntro(const std::string& id){
    if(!voiceBackground_)return;
    const auto p=radioProgramForItem(id);
    if(!p)return;
    for(const auto& block:timeline_.blocks())for(const auto& item:block.items)
        if(item.id==id){
            if(isRefrainTts(item))return; // do not overlay the music excerpt with a voice bed
            voiceBackground_->startIntro(toQt(id),*p,toQt(item.path),arOutput_->device());
            return;
        }
}
void MainWindow::beginBackgroundVoice(const std::string& id){
    if(!voiceBackground_)return;
    if(!voiceBackground_->hasVoice(toQt(id)))beginBackgroundIntro(id);
    voiceBackground_->startVoice(toQt(id));
}

void MainWindow::scanAutomaticVoices(bool manual){
    if(automaticVoiceScanRunning_ || loading_ || unsavedChanges_ || transitioning_ ||
       timeline_.blocks().empty()){
        if(manual)statusLabel_->setText("LOCUCOES A/B: verificacao ocupada; tente novamente.");
        return;
    }
    // Only copy lightweight settings on the UI thread. All filesystem traversal,
    // metadata reads and canonicalization run off-thread. One worker at a time.
    const QString folder=radioAutomaticVoiceFolder();
    const auto registryPath=registeredFoldersFile();
    const QString standard=QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("LOCUÇÕES"));
    const auto previous=automaticVoiceObservation_;
    struct VoiceScanResult {
        QHash<QString,QPair<qint64,QDateTime>> observed;
        std::vector<catarina::radio::VoiceFile> available;
        bool accessible=false;
    };
    automaticVoiceScanRunning_=true;
    auto* watcher=new QFutureWatcher<VoiceScanResult>(this);
    connect(watcher,&QFutureWatcherBase::finished,this,[this,watcher,manual,folder]{
        automaticVoiceScanRunning_=false;
        VoiceScanResult scan;
        try{scan=watcher->result();}
        catch(...){
            watcher->deleteLater();
            if(automaticVoiceLastIssue_!="FALHA DE LEITURA"){
                appendOccurrence("LOCUCOES_WORKER_FALHA","Leitura em segundo plano falhou; fila preservada.");
                automaticVoiceLastIssue_="FALHA DE LEITURA";
            }
            return;
        }
        watcher->deleteLater();
        if(folder!=radioAutomaticVoiceFolder())return;
        if(!scan.accessible){
            if(automaticVoiceLastIssue_!="PASTA INDISPONIVEL"){
                appendOccurrence("LOCUCOES_PASTA","Nenhuma pasta de locucoes acessivel.");
                automaticVoiceLastIssue_="PASTA INDISPONIVEL";
            }
            if(manual)statusLabel_->setText("LOCUCOES A/B: nenhuma pasta acessivel.");
            return;
        }
        automaticVoiceObservation_=std::move(scan.observed);
        if(loading_||unsavedChanges_||transitioning_||timeline_.blocks().empty())return;
        auto& available=scan.available;
        if(available.empty()){
            if(manual)statusLabel_->setText("LOCUCOES A/B: aguarde a segunda verificacao dos arquivos.");
            return;
        }
        catarina::performance::Scope monitorScope(performanceMonitor_,catarina::performance::Operation::Voices,!manual);
        // IDs ja importados nao reaparecem apos exclusao manual; o operador
        // gerencia os arquivos e pode renomear para reprogramar.
        QSettings settings;
        QStringList imported=settings.value("radio_programas/locucoes_ja_importadas").toStringList();
        std::vector<std::string> ignored;
        ignored.reserve(imported.size());
        for(const auto& id:imported)ignored.push_back(id.toStdString());
        // Inclui os blocos ja encerrados no cadastro de protecao, inclusive
        // quando o operador apertou STOP e nao ha cursor de audio ativo.
        for(const auto& file:available){
            const auto spec=catarina::radio::parseScheduledFilename(file.filename);
            if(!spec)continue;
            for(const auto& block:timeline_.blocks()){
                if(!sealedBlockIds_.contains(toQt(block.id)) ||
                   block.minuteOfDay!=spec->minuteOfDay ||
                   block.type!=catarina::BlockType::Musical ||
                   block.date.size()!=10)continue;
                const auto current=timeline_.currentBlockId();
                if(spec->position=='B' && timeline_.hasStarted() && current && block.id==*current)
                    continue;
                const int month=std::stoi(block.date.substr(5,2));
                const int day=std::stoi(block.date.substr(8,2));
                if(month==spec->month && day==spec->day)
                    ignored.push_back(catarina::radio::stableVoiceId(block.date,file.path));
            }
        }
        const auto result=catarina::radio::insertScheduledVoices(timeline_,available,
            QDate::currentDate().toString("yyyy-MM-dd").toStdString(),ignored);
        if(result.inserted){
            for(const auto& id:result.insertedIds){
                imported.append(QString::fromStdString(id));
                for(const auto& b:timeline_.blocks())for(const auto& item:b.items)
                    if(item.id==id)markManualBlock(b.id);
            }
            imported.removeDuplicates();
            // Conservar ultimos 4000 IDs, sem bloquear reaproveitamento em outro ano.
            while(imported.size()>4000)imported.removeFirst();
            // Na falha de salvamento nao declarar importacao persistida.
            if(savePlan()){
                settings.setValue("radio_programas/locucoes_ja_importadas",imported);
                appendOccurrence("LOCUCOES_AUTO",QString("Importadas %1 locucoes A/B").arg(result.inserted));
                if(airMix_->active()){
                    QString issue;
                    if(!airMix_->refreshFuture(issue))appendOccurrence("LOCUCOES_PRE_CARGA",issue);
                }
                refreshPlaylist();
            }
        }
        if(!manual){
            QStringList relevant;
            for(const auto& issue:result.diagnostics){
                if(relevant.size()>=8)break;
                relevant<<QString::fromStdString(issue);
            }
            const QString summary=(result.conflicts||result.unassigned||result.protectedBlocks)
                ?QString("Sem bloco=%1 | protegidas=%2 | conflitos=%3 | %4")
                    .arg(result.unassigned).arg(result.protectedBlocks).arg(result.conflicts)
                    .arg(relevant.join(" | ")):QString();
            if(!summary.isEmpty()&&summary!=automaticVoiceLastIssue_)
                appendOccurrence("LOCUCOES_DIAGNOSTICO",summary);
            automaticVoiceLastIssue_=summary;
        }
        if(result.conflicts || (manual && (result.unassigned || result.protectedBlocks))){
            QStringList issues;
            for(const auto& issue:result.diagnostics)if(issues.size()<12)
                issues << QString::fromStdString(issue);
            if(manual)QMessageBox::information(this,"LOCUCOES A/B - RESULTADO",
                QString("Inseridas: %1\nJa existentes: %2\nSem bloco: %3\nProtegidas: %4\nConflitos: %5\n\n%6")
                    .arg(result.inserted).arg(result.alreadyPresent).arg(result.unassigned)
                    .arg(result.protectedBlocks).arg(result.conflicts).arg(issues.join("\n")));
            // Automatic conflicts are recorded once above.
        }else if(manual){
            QMessageBox::information(this,"LOCUCOES A/B",
                QString("Importadas: %1\nJa existentes: %2\nSem bloco: %3")
                    .arg(result.inserted).arg(result.alreadyPresent).arg(result.unassigned));
        }
    });
    watcher->setFuture(QtConcurrent::run([folder,registryPath,standard,previous]{
        VoiceScanResult scan;
        QStringList roots;
        if(!folder.isEmpty())roots<<folder;
        catarina::catalog::FolderRegistry registry;
        std::string error;
        if(registry.load(registryPath,error)){
            for(const auto& entry:registry.folders()){
                const QString category=QString::fromStdString(entry.category).toCaseFolded();
                if(category.contains("locu"))roots<<QString::fromStdString(entry.path);
            }
        }
        roots<<standard;
        QSet<QString> seenRoots;
        const auto now=QDateTime::currentDateTime();
        for(const auto& root:roots){
            const QFileInfo rootInfo(root);
            if(!rootInfo.isDir()||!rootInfo.isReadable())continue;
            const QString canonicalRoot=rootInfo.canonicalFilePath();
            if(canonicalRoot.isEmpty())continue;
            const QString rootKey=QDir::cleanPath(canonicalRoot).toCaseFolded();
            if(seenRoots.contains(rootKey))continue;
            seenRoots.insert(rootKey);
            scan.accessible=true;
            QDirIterator it(canonicalRoot,QDir::Files|QDir::NoDotAndDotDot,QDirIterator::Subdirectories);
            while(it.hasNext()){
                const QFileInfo info(it.next());
                if(!catarina::radio::parseScheduledFilename(info.fileName().toStdString()))continue;
                if(!info.isFile()||info.isSymLink()||!info.isReadable()||info.size()<=0||
                   info.size()>512LL*1024*1024)continue;
                const QString canonical=info.canonicalFilePath();
                if(canonical.isEmpty())continue;
                const QString key=QDir::cleanPath(canonical).toCaseFolded();
                if(scan.observed.contains(key))continue;
                const QPair<qint64,QDateTime> stamp{info.size(),info.lastModified()};
                scan.observed.insert(key,stamp);
                if(previous.contains(key)&&previous.value(key)==stamp&&
                   info.lastModified().msecsTo(now)>=3000)
                    scan.available.push_back({canonical.toStdString(),info.fileName().toStdString()});
            }
        }
        return scan;
    }));
}

void MainWindow::repairStoppedVinhetaReferences() {
    if(timeline_.hasStarted() || unsavedChanges_ || loading_ || timeline_.blocks().empty())return;
    catarina::catalog::Catalog catalog;
    catarina::catalog::FolderRegistry registry;
    std::string error;
    if(!catalog.load(catalogDataFile(),error) || !registry.load(registeredFoldersFile(),error))return;
    const auto aliases=catarina::staging::verifiedVinhetaAliases(catalog,registry);
    if(aliases.empty())return;
    auto candidate=timeline_;
    auto baselines=sourceBaselines_;
    std::set<std::string> sealed;
    for(const auto& id:sealedBlockIds_)sealed.insert(toStd(id));
    const auto now=QDateTime::currentDateTime();
    const auto count=candidate.repairStoppedVinhetas(aliases,toStd(now.date().toString("yyyy-MM-dd")),
        now.time().hour()*60+now.time().minute(),sealed,baselines);
    if(!count)return;
    if(!flushLegacyMirror())return;
    if(QFileInfo::exists(storagePath())){
        const QString backup=storagePath()+".antes-vinhetas-"+now.toString("yyyyMMdd-hhmmsszzz")+".json";
        if(!QFile::copy(storagePath(),backup)){
            appendOccurrence("VINHETAS_RECUPERACAO_FALHA","Backup indisponivel; nada alterado.");return;
        }
    }
    auto previous=timeline_;auto previousBaselines=sourceBaselines_;
    timeline_=std::move(candidate);sourceBaselines_=std::move(baselines);
    if(!savePlan(true)){
        timeline_=std::move(previous);sourceBaselines_=std::move(previousBaselines);
        appendOccurrence("VINHETAS_RECUPERACAO_FALHA","Gravacao recusada; playlist anterior preservada.");return;
    }
    missingItems_.clear();refreshPlaylist();refreshNowPlaying();
    appendOccurrence("VINHETAS_RECUPERADAS",QString("%1 referencia(s) corrigida(s); ordem e historico preservados.").arg(static_cast<qulonglong>(count)));
}

struct MainWindow::AutoTxtRead {
    catarina::direct::Request request;
    QByteArray expectedLast,expectedPending,fingerprint,legacyFingerprint,datedHash;
    QString datedPath;
    QMap<QString,QByteArray> dailyGradeDigests;
    bool datedFile=false,verified=true,bootstrap=false,repair=false,needLegacy=false,force=false;
    qint64 workerMs=0, fingerprintMs=0, prepareMs=0, verifyMs=0;
    std::optional<catarina::direct::Result> original,staged;
};
void MainWindow::checkExternalTxt(bool force,const AutoTxtRead* read) {
    if(txtManualLoadBusy_)return;
    if(autoTxtBusy_){
        if(force){manualTxtPending_=true;statusLabel_->setText("TXT: atualizacao manual na fila da leitura em segundo plano.");}
        return;
    }
    if(read && (!sameSyncReadRequest(read->request,syncReadRequest(ttsAudioDir())) ||
        read->expectedLast!=lastSourceFingerprint_ || read->expectedPending!=pendingSourceFingerprint_ ||
        timeline_.blocks().empty() || !read->verified)){
        if(force)statusLabel_->setText("GRADE nao atualizada: fonte ou contexto mudou durante a leitura. Solicite novamente.");
        return;
    }
    catarina::performance::Scope monitorScope(performanceMonitor_,catarina::performance::Operation::Sync,!force);
    if(unsavedChanges_ || transitioning_) {
        if(force) QMessageBox::warning(this,"GRADE nao atualizada",
            unsavedChanges_ ? "Existem alteracoes da Playlist nao salvas. Confirme o salvamento antes de atualizar o TXT."
                : "A passagem de audio esta em curso. Tente novamente apos a transicao.");
        return;
    }
    if(!read && !force && !timeline_.hasStarted() && !vinhetaRepairChecked_) {
        vinhetaRepairChecked_=true;
        repairStoppedVinhetaReferences();
        if(unsavedChanges_)return;
    }
    if(timeline_.blocks().empty()) {
        if(QFileInfo::exists(storagePath()))return; // arquivo existente tem prioridade
        const QByteArray fingerprint=sourceFingerprint();
        if(fingerprint.isEmpty()){
            if(force)QMessageBox::warning(this,"GRADE nao atualizada",
                "Nao foi possivel ler GRADE, MAPA ou Acervo. Confira os caminhos em Ajustes.");
            return;
        }
        if(force){
            tryPrepareInitialDay(fingerprint);
            if(timeline_.blocks().empty())
                QMessageBox::warning(this,"GRADE nao atualizada",
                    "Nao foi possivel montar a programacao. Confira GRADE/MAPA e Acervo.");
            else QMessageBox::information(this,"GRADE carregada",
                "Programacao inicial carregada do TXT. Confira os proximos itens.");
            return;
        }
        if(fingerprint==pendingSourceFingerprint_)++pendingSourceObservations_;
        else {
            pendingSourceFingerprint_=fingerprint;pendingSourceObservations_=1;
            QTimer::singleShot(1200,this,[this]{checkExternalTxt();});
        }
        if(pendingSourceObservations_>=2) {
            tryPrepareInitialDay(fingerprint);
            pendingSourceFingerprint_.clear();pendingSourceObservations_=0;
        }
        return;
    }
    // A preparacao automatica nunca acessa o MainWindow no worker. A mescla
    // roda na GUI somente depois de a fonte estar estavel e usa o cursor REAL.
    // A primeira carga (AR parado) permanece legada. Conferencia manual
    // de uma grade existente usa o mesmo worker, mesmo com digest identico.
    if(!read){
        const QDate modelDay=QDate::currentDate();
        const QString root=QSettings().value("txt/gradeFolder").toString().trimmed();
        if(!root.isEmpty())refreshOwnedGradeModel(root,modelDay);
        AutoTxtRead task;
        task.force=force;
        if(force)statusLabel_->setText("GRADE: lendo TXT e acervo em segundo plano; NO AR preservado.");
        task.request=syncReadRequest(ttsAudioDir());
        task.expectedLast=lastSourceFingerprint_;task.expectedPending=pendingSourceFingerprint_;
        task.bootstrap=syncManaged_&&sourceBaselines_.empty();
        task.repair=syncManaged_&&!timeline_.hasStarted()&&std::none_of(timeline_.blocks().begin(),timeline_.blocks().end(),
            [&](const auto& b){return b.date==task.request.fromDate;});
        const QDate day=QDate::fromString(toQt(task.request.fromDate),"yyyy-MM-dd");
        const QDir gradeDir(qtFileName(task.request.gradeFolder));
        const QString datedPath=dailyGradePath(gradeDir.absolutePath(),day);
        task.datedPath=QFileInfo(datedPath).absoluteFilePath();
        task.needLegacy=QSettings().value("txt/ultima_grade_diaria_caminho").toString()!=task.datedPath;
        autoTxtBusy_=true;
        auto* watcher=new QFutureWatcher<AutoTxtRead>(this);
        connect(watcher,&QFutureWatcherBase::finished,this,[this,watcher]{
            autoTxtBusy_=false;
            try{
                auto result=watcher->result();
                watcher->deleteLater();
                if(result.workerMs>=250)appendOccurrence("PERF_TXT_WORKER",QString("leitura=%1ms hash=%2ms preparar=%3ms verificar=%4ms (fora da interface)").arg(result.workerMs).arg(result.fingerprintMs).arg(result.prepareMs).arg(result.verifyMs));
                checkExternalTxt(result.force,&result);
            }catch(...){
                watcher->deleteLater();
                appendOccurrence("TXT_WORKER_FALHA","Leitura em segundo plano falhou; fila preservada.");
                statusLabel_->setText("GRADE: leitura falhou; fila preservada.");
            }
            if(manualTxtPending_){
                manualTxtPending_=false;
                QTimer::singleShot(0,this,[this]{checkExternalTxt(true);});
            }
        });
        watcher->setFuture(QtConcurrent::run([task=std::move(task)]() mutable {
            QElapsedTimer timer;timer.start();
            const QFileInfo dated(task.datedPath);
            task.datedFile=dated.isFile()&&!dated.isSymLink();
            if(task.datedFile&&dated.size()<=1024*1024){
                QFile input(task.datedPath);
                if(input.open(QIODevice::ReadOnly))task.datedHash=QCryptographicHash::hash(input.readAll(),QCryptographicHash::Sha256);
            }
            // Capture the exact daily source identity, independently of
            // catalog changes or the weekly models. All I/O stays in worker.
            const QDate first=QDate::fromString(toQt(task.request.fromDate),Qt::ISODate);
            for(int offset=0;offset<task.request.days;++offset){
                const auto day=first.addDays(offset);
                const QFileInfo info(dailyGradePath(qtFileName(task.request.gradeFolder),day));
                if(!info.isFile()||info.isSymLink()||info.size()>1024*1024)continue;
                QFile input(info.absoluteFilePath());
                if(!input.open(QIODevice::ReadOnly))continue;
                const auto body=input.readAll();
                if(input.error()!=QFile::NoError)continue;
                task.dailyGradeDigests.insert(day.toString(Qt::ISODate),
                    QCryptographicHash::hash(info.absoluteFilePath().toUtf8()+QByteArray(1,'\0')+body,QCryptographicHash::Sha256));
            }
            const auto hashStart=timer.elapsed();
            task.fingerprint=fingerprintFor(task.request);
            task.fingerprintMs=timer.elapsed()-hashStart;
            if(!task.fingerprint.isEmpty()){
                const auto prepareStart=timer.elapsed();
                if(task.needLegacy&&task.fingerprint!=task.expectedLast&&!task.datedHash.isEmpty())
                    task.legacyFingerprint=fingerprintFor(task.request,true);
                if(task.bootstrap&&task.fingerprint==task.expectedLast)
                    task.original=catarina::direct::prepare(task.request);
                if(task.force||((task.fingerprint!=task.expectedLast||task.repair)&&task.fingerprint==task.expectedPending))
                    task.staged=prepareWithSmartMusic(task.request);
                // Observation-only results must reach the GUI so it can arm
                // the second pass. Prepared data still requires a fresh hash.
                task.prepareMs=timer.elapsed()-prepareStart;
                const auto verifyStart=timer.elapsed();
                task.verified=(!task.original&&!task.staged)||fingerprintFor(task.request)==task.fingerprint;
                task.verifyMs=timer.elapsed()-verifyStart;
            }
            task.workerMs=timer.elapsed();return task;
        }));
        return;
    }
    // Versoes anteriores podiam carregar a GRADE/MAPA diretamente, mas deixar
    // syncManaged_=false no JSON. Reativar somente com blocos de ambas as
    // fontes oficiais e com o TXT diario presente; nunca sobrepor grade solta.
    const QDate currentDay=QDate::currentDate();
    const QString isoDay=currentDay.toString("yyyy-MM-dd");
    const QString gradeFolder=QSettings().value("txt/gradeFolder").toString().trimmed();
    const QString datedPath=dailyGradePath(gradeFolder,currentDay);
    const QFileInfo datedInfo(datedPath);
    const bool datedFile=read?read->datedFile:(datedInfo.isFile()&&!datedInfo.isSymLink());
    bool hasGrade=false,hasMapa=false;
    for(const auto& b:timeline_.blocks()) {
        if(b.date!=toStd(isoDay))continue;
        hasGrade |= b.id.starts_with("GRADE|");
        hasMapa |= b.id.starts_with("MAPA|");
    }
    const bool missingCivilDay=std::none_of(timeline_.blocks().begin(),timeline_.blocks().end(),
        [&](const auto& b){return b.date==toStd(isoDay);});
    const bool repairCivilDay=missingCivilDay && syncManaged_ && !timeline_.hasStarted();
    if(!syncManaged_ && !(hasGrade && hasMapa)){
        if(force) QMessageBox::warning(this,"ATUALIZAR GRADE",
            "Esta Playlist nao foi carregada como GRADE/MAPA gerenciados por TXT. "
            "Nenhum item foi alterado. Confira a origem da programacao.");
        return;
    }
    // Um digest separado do arquivo com data permite perceber se a edicao
    // veio de GRADE/dd-mm-aaaa.txt e nao apenas de outro modelo ou do acervo.
    QByteArray datedHash=read?read->datedHash:QByteArray{};
    if(!read && datedFile && datedInfo.size()<=1024*1024){
        QFile dated(datedPath);
        if(dated.open(QIODevice::ReadOnly))
            datedHash=QCryptographicHash::hash(dated.readAll(),QCryptographicHash::Sha256);
    }
    const QString digestKey="txt/ultima_grade_diaria_hash";
    const QString pathKey="txt/ultima_grade_diaria_caminho";
    QSettings syncSettings;
    const QString absDatedPath=read?read->datedPath:datedInfo.absoluteFilePath();
    const bool sameDatedPath=syncSettings.value(pathKey).toString()==absDatedPath;
    const QByteArray previousDatedHash=QByteArray::fromHex(
        syncSettings.value(digestKey).toByteArray());
    const auto fingerprint=read?read->fingerprint:sourceFingerprint();
    if(fingerprint.isEmpty()) {
        // Nunca confundir falha de leitura com TXT vazio.
        if(!pendingSourceFingerprint_.isEmpty())pendingSourceFingerprint_.clear();
        pendingSourceObservations_=0;
        if(force) QMessageBox::warning(this,"GRADE nao atualizada",
            "Nao foi possivel ler as fontes TXT ou o cadastro. Confira as pastas GRADE/MAPA e o Acervo em Ajustes.");
        return;
    }
    // Atualizacao R21Z6 -> R21Z7: quando o TXT permanece IDENTICO ao
    // fingerprint que ja estava salvo, temos uma fonte verificada para
    // construir a fotografia base dos blocos manuais antes de qualquer edicao.
    // Sem essa prova, NUNCA inventamos uma origem que poderia ressuscitar
    // conteudo removido pelo operador.
    if(syncManaged_ && sourceBaselines_.empty() &&
       fingerprint==lastSourceFingerprint_) {
        catarina::direct::Request bootstrap;
    bootstrap.ttsAudioFolder=toStd(ttsAudioDir());
        bootstrap.gradeFolder=catarinaPathFromQt(gradeFolder);
        bootstrap.mapaFolder=catarinaPathFromQt(QSettings().value("txt/mapaFolder").toString().trimmed());
        bootstrap.catalogFile=catalogDataFile();
        bootstrap.foldersFile=registeredFoldersFile();
        bootstrap.selectionsFile=fixedSelectionsFile();
        bootstrap.fromDate=isoDay.toStdString();
        bootstrap.days=3;
        // Nomes ambiguos em OUTROS blocos nao podem impedir reconstruir
        // os baselines dos blocos 100% resolvidos da fonte original.
        bootstrap.allowPartialForSync=true;
        const auto original=read?(read->original?*read->original:catarina::direct::Result{}):catarina::direct::prepare(bootstrap);
        if(original.ready() && (read?read->original.has_value():sourceFingerprint()==fingerprint)){
            catarina::Timeline::SourceBaselines restored;
            for(const auto& block:original.prepared.timeline.blocks()) {
                // Uma pendencia NAO e evidencia de qual audio foi usado.
                // Blocos incompletos permanecem sem baseline ate escolha.
                if(original.prepared.unresolvedSlots.contains(block.id))continue;
                auto& signatures=restored[block.id];
                for(const auto& audio:block.items)
                    signatures.push_back(catarina::Timeline::sourceSignature(audio));
            }
            const auto before=sourceBaselines_;
            sourceBaselines_=std::move(restored);
            if(!savePlan())sourceBaselines_=before;
        }
    }
    // Um clique em ATUALIZAR GRADE AGORA deve corrigir a fila mesmo que
    // a versao antiga tenha salvo o fingerprint sem aplicar bloco protegido.
    const bool dailyFileChanged=!datedHash.isEmpty() && datedFile &&
        (!sameDatedPath ? (fingerprint!=lastSourceFingerprint_ &&
            (read?read->legacyFingerprint:sourceFingerprint(true))!=lastSourceFingerprint_) : datedHash!=previousDatedHash);
    // Apenas uma edicao nova precisa acionar o temporizador. O botao
    // manual executa a conferencia mesmo quando o digest e identico.
    const QString dailyDigestPrefix="txt/verified_daily_grade/";
    const auto rememberDailyDigests=[&]{
        if(!read)return;
        for(auto it=read->dailyGradeDigests.cbegin();it!=read->dailyGradeDigests.cend();++it)
            syncSettings.setValue(dailyDigestPrefix+it.key(),it.value().toHex());
    };
    if(fingerprint==lastSourceFingerprint_ && !force && !repairCivilDay) {
        // Migration only: do not acknowledge a changed daily file that
        // could not have been applied by an older version without a refresh.
        if(read)for(auto it=read->dailyGradeDigests.cbegin();it!=read->dailyGradeDigests.cend();++it)
            if(!syncSettings.contains(dailyDigestPrefix+it.key()))
                syncSettings.setValue(dailyDigestPrefix+it.key(),it.value().toHex());
        if(!datedFile&&hasGrade)ensureEditableGradeDay(currentDay);
        if(!datedHash.isEmpty() && (!sameDatedPath || previousDatedHash.isEmpty())){
            syncSettings.setValue(pathKey,absDatedPath);
            syncSettings.setValue(digestKey,datedHash.toHex());
        }
        pendingSourceFingerprint_.clear();pendingSourceObservations_=0;
        return;
    }
    if(!force && fingerprint!=pendingSourceFingerprint_) {
        pendingSourceFingerprint_=fingerprint;
        pendingSourceObservations_=1;
        // Segunda observacao 1,2s apos a primeira; nao esperar mais um tick
        // de 30s. O hash sera conferido ainda uma vez antes do commit.
        QTimer::singleShot(1200,this,[this]{checkExternalTxt();});
        return;
    }
    if(!force && ++pendingSourceObservations_<2)return; // Exige arquivo estavel em duas leituras.
    const QSettings settings;
    catarina::direct::Request request;
    request.ttsAudioFolder=toStd(ttsAudioDir());
    request.gradeFolder=catarinaPathFromQt(settings.value("txt/gradeFolder").toString().trimmed());
    request.mapaFolder=catarinaPathFromQt(settings.value("txt/mapaFolder").toString().trimmed());
    request.catalogFile=catalogDataFile();
    request.foldersFile=registeredFoldersFile();
    request.selectionsFile=fixedSelectionsFile();
    request.fromDate=QDate::currentDate().toString("yyyy-MM-dd").toStdString();
    // Sempre duas datas futuras, inclusive durante a virada de dia.
    request.days=3;
    request.allowPartialForSync=true;
    if(read&&!read->staged){ // worker prepared only after two identical observations
        QTimer::singleShot(1200,this,[this]{checkExternalTxt();});return;
    }
    const auto staged=read?*read->staged:prepareWithSmartMusic(request);
    if(!staged.ready()) {
        const QString detail=staged.prepared.errors.empty() ? QString("TXT ou cadastro incompleto")
            : catarinaText(staged.prepared.errors.front());
        statusLabel_->setText("SINCRONIZACAO BLOQUEADA: "+detail);
        appendOccurrence("TXT_FALHA_CARGA",detail);
        if(force) QMessageBox::warning(this,"GRADE nao atualizada",detail);
        return;
    }
    // Conferir assinatura novamente depois da leitura e resolucao: arquivo
    // gravado no meio da operacao nao pode produzir mesclagem fantasma.
    if(!read&&sourceFingerprint()!=fingerprint){
        if(force)QMessageBox::warning(this,"GRADE nao atualizada",
            "O arquivo TXT foi alterado durante a leitura. Salve o TXT e clique novamente.");
        return;
    }
    std::set<std::string> protectedIds;
    std::set<std::string> mergeableManualIds;
    const auto liveBlockId=timeline_.currentBlockId();
    for(const auto& id:sealedBlockIds_)
        if(!liveBlockId || toStd(id)!=*liveBlockId)protectedIds.insert(toStd(id));
    // Manual e TXT sao origens DISTINTAS. Uma marca antiga de manual
    // so indica conflito se o conteudo local divergir do baseline do TXT.
    // TXT sozinho SUBSTITUI; alteracao simultanea no MESMO slot mescla.
    for(const auto& id:manualBlockIds_) {
        protectedIds.insert(toStd(id));
        if(!sealedBlockIds_.contains(id) || (liveBlockId && toStd(id)==*liveBlockId))
            mergeableManualIds.insert(toStd(id));
    }
    std::set<std::string> authoritativeGradeIds;
    // The Maker writes a dated TXT. Treat verified changes to this file,
    // not changes to a weekly model or catalog, as explicit publication.
    // Manual ATUALIZAR GRADE AGORA also reconciles dated future blocks.
    for(const auto& b:staged.prepared.timeline.blocks()){
        if(!b.id.starts_with("GRADE|"))continue;
        const auto selected=staged.sourceFiles.find(b.id);
        if(selected==staged.sourceFiles.end())continue;
        const auto date=QDate::fromString(toQt(b.date),Qt::ISODate);
        const auto path=QFileInfo(dailyGradePath(gradeFolder,date));
        if(!path.isFile()||path.isSymLink()||
           QFileInfo(toQt(selected->second)).absoluteFilePath().compare(path.absoluteFilePath(),Qt::CaseInsensitive)!=0)continue;
        const QString dateKey=toQt(b.date);
        const auto digest=read?read->dailyGradeDigests.value(dateKey):QByteArray{};
        const auto previous=QByteArray::fromHex(syncSettings.value(dailyDigestPrefix+dateKey).toByteArray());
        const bool changed=!digest.isEmpty()&&digest!=previous&&
            (!previous.isEmpty()||fingerprint!=lastSourceFingerprint_);
        if(force||changed||(b.date==request.fromDate&&dailyFileChanged))
            authoritativeGradeIds.insert(b.id);
    }
    auto candidate=timeline_; // Transacao isolada em memoria, sem mexer no AR.
    catarina::Timeline::SyncReport report;
    std::vector<catarina::Block> todayBlocks;
    for(const auto& b:staged.prepared.timeline.blocks())
        if(b.date==request.fromDate)todayBlocks.push_back(b);
    if(!candidate.synchronizeSources(todayBlocks,request.fromDate,protectedIds,report,
                                    &sourceBaselines_,&mergeableManualIds,false,
                                    &staged.prepared.unresolvedSlots,false,repairCivilDay,QTime::currentTime().hour()*60+QTime::currentTime().minute(),&authoritativeGradeIds)) {
        const QString cause=report.failureReason.empty()?QStringLiteral("conflito de IDs/ordem"):
            toQt(report.failureReason);
        const QString msg="SINCRONIZACAO BLOQUEADA: "+cause+". Playlist preservada.";
        statusLabel_->setText(msg);
        if(force)QMessageBox::warning(this,"GRADE nao atualizada",msg);
        return;
    }
    std::set<std::string> explicitTxtSourceIds;
    // Never open a nested confirmation loop with a moving AR cursor.
    // Unproven legacy edits remain protected during broadcast.
    if(force && !timeline_.hasStarted() && !report.untrackedManualIds.empty()) {
        QMessageBox choice(this);
        choice.setWindowTitle("ORIGEM DA ALTERAÇÃO DA GRADE");
        choice.setIcon(QMessageBox::Question);
        choice.setText(QString("%1 bloco(s) da programação antiga estão marcados como editados "
                       "pelo operador, mas não possuem o histórico necessário para "
                       "comprovar se houve uma edição real na Playlist.")
            .arg(static_cast<qulonglong>(report.untrackedManualIds.size())));
        choice.setInformativeText(
            "Uma marca de versao antiga nao prova que o operador editou a Playlist. "
            "Nesta situacao NAO e seguro mesclar automaticamente: isso poderia "
            "duplicar todas as faixas apos uma vinheta excluida.\n\n"
            "Se editou somente o TXT, escolha USAR TXT. O bloco futuro sera "
            "substituido, preservando NO AR e historico. Se editou a Playlist, "
            "escolha MANTER e confira os dois estados antes de decidir.");
        auto* useTxt=choice.addButton("USAR TXT (SUBSTITUIR)",QMessageBox::AcceptRole);
        auto* cancel=choice.addButton("MANTER COMO ESTÁ",QMessageBox::RejectRole);
        choice.setDefaultButton(cancel);
        const auto beforeChoiceRevision=timeline_.revision();
        const auto beforeChoiceDate=QDate::currentDate();
        choice.exec();
        if(timeline_.hasStarted()||timeline_.revision()!=beforeChoiceRevision||QDate::currentDate()!=beforeChoiceDate){
            statusLabel_->setText("GRADE: estado alterado durante a escolha; solicite novamente.");
            return;
        }
        if(choice.clickedButton()==useTxt) {
            explicitTxtSourceIds=report.untrackedManualIds;
            candidate=timeline_;
            if(!candidate.synchronizeSources(todayBlocks,request.fromDate,protectedIds,report,
                    &sourceBaselines_,&mergeableManualIds,false,
                    &staged.prepared.unresolvedSlots,true,repairCivilDay,QTime::currentTime().hour()*60+QTime::currentTime().minute(),&authoritativeGradeIds)) {
                QMessageBox::warning(this,"GRADE não atualizada",
                    "Falha ao reconciliar o bloco. Playlist anterior preservada.");
                return;
            }
        }
    }
    // R21Z13: reparo de duplicacoes antigas e EXPLICITO POR BLOCO.
    // Um simples UID ~txt nao prova que o item e repeticao indevida; a
    // antiga heuristica poderia apagar insercoes legitimas de operadores.
    // Use "RESTAURAR BLOCO FUTURO PELO TXT" para conferir e recuperar.
    const std::set<std::string> repairedOldMergeIds;
    // Nunca apagar blocos ausentes na fonte. Substituir quando apenas TXT
    // mudou; mesclar SOMENTE posicoes com mudanca comprovada nos dois lados.
    // Dias futuros (amanha e depois) podem ser totalmente reorganizados pela
    // fonte. Dia editado manualmente nao sofre substituicao silenciosa.
    std::size_t regeneratedFutureDays=0, protectedFutureDays=0;
    for(int offset=1;offset<request.days;++offset) {
        const std::string date=QDate::currentDate().addDays(offset)
            .toString("yyyy-MM-dd").toStdString();
        std::vector<catarina::Block> dayBlocks;
        bool hasIncomplete=false;
        for(const auto& b:staged.prepared.timeline.blocks()) {
            if(b.date!=date)continue;
            if(staged.prepared.unresolvedSlots.contains(b.id) && !authoritativeGradeIds.contains(b.id)) {
                // A future block omitted from reconciliation must not advance
                // its baseline as if it had been accepted.
                report.skippedSourceBlockIds.insert(b.id);
                hasIncomplete=true;continue;
            }
            dayBlocks.push_back(b);
        }
        if(dayBlocks.empty()){
            if(hasIncomplete)++protectedFutureDays;
            continue; // TXT ausente ou ambiguo nunca apaga dia futuro
        }
        const auto previousRevision=candidate.revision();
        std::string reason;
        const bool futureHasManual=std::any_of(dayBlocks.begin(),dayBlocks.end(),
            [&](const catarina::Block& b){return mergeableManualIds.contains(b.id);});
        const bool dayHasGrade=std::any_of(dayBlocks.begin(),dayBlocks.end(),[](const auto& b){return b.id.starts_with("GRADE|");});
        const bool dayHasMapa=std::any_of(dayBlocks.begin(),dayBlocks.end(),[](const auto& b){return b.id.starts_with("MAPA|");});
        const bool dailyPublication=std::any_of(dayBlocks.begin(),dayBlocks.end(),
            [&](const auto& b){return authoritativeGradeIds.contains(b.id);});
        if(futureHasManual || hasIncomplete || !dayHasGrade || !dayHasMapa || dailyPublication) {
            // Fonte incompleta: NAO substituir o dia inteiro apagando
            // blocos fora da fotografia; reconciliar somente os validos.
            catarina::Timeline::SyncReport futureReport;
            if(!candidate.synchronizeSources(dayBlocks,request.fromDate,protectedIds,
                    futureReport,&sourceBaselines_,&mergeableManualIds,false,
                    &staged.prepared.unresolvedSlots,false,false,
                    QTime::currentTime().hour()*60+QTime::currentTime().minute(),&authoritativeGradeIds)) {
                ++protectedFutureDays;
                continue;
            }
            report.authoritativeGradeApplied.insert(futureReport.authoritativeGradeApplied.begin(),futureReport.authoritativeGradeApplied.end());
            report.mergedTxtItems+=futureReport.mergedTxtItems;
            report.untrackedManualBlocks+=futureReport.untrackedManualBlocks;
            report.untrackedManualIds.insert(futureReport.untrackedManualIds.begin(),
                                             futureReport.untrackedManualIds.end());
            report.skippedSourceBlockIds.insert(futureReport.skippedSourceBlockIds.begin(),
                                                futureReport.skippedSourceBlockIds.end());
        }else if(!candidate.replaceFutureDay(date,request.fromDate,dayBlocks,
                                       protectedIds,false,reason)) {
            ++protectedFutureDays;
            continue;
        }
        if(candidate.revision()!=previousRevision)++regeneratedFutureDays;
    }
    // Fotografia de origem para a proxima comparacao a tres vias.
    // Nunca alterar baseline ou o manifesto no disco sem commit aprovado.
    auto incomingBaselines=sourceBaselines_;
    for(const auto& b:staged.prepared.timeline.blocks()) {
        if(report.untrackedManualIds.contains(b.id) ||
           report.skippedSourceBlockIds.contains(b.id))continue;
        const auto pending=staged.prepared.unresolvedSlots.find(b.id);
        if(pending==staged.prepared.unresolvedSlots.end()){
            std::vector<std::string> signatures;
            for(const auto& item:b.items)
                signatures.push_back(catarina::Timeline::sourceSignature(item));
            incomingBaselines[b.id]=std::move(signatures);
        }else{
            // Antes, se o TXT acrescentasse uma vinheta no inicio do bloco,
            // o baseline tinha tamanho diferente e FICAVA ANTIGO. O ciclo
            // seguinte tratava toda a fila como edicao manual e duplicava.
            // A origem eh a fonte TXT conciliada com as referencias validas
            // do proprio bloco (ou PENDENTE quando nao ha audio comprovado).
            const auto source=timeline_.reconcileKnownPending(b,pending->second);
            std::vector<std::string> signatures;
            signatures.reserve(source.items.size());
            for(const auto& item:source.items)
                signatures.push_back(catarina::Timeline::sourceSignature(item));
            incomingBaselines[b.id]=std::move(signatures);
        }
    }
    // R21Z13: depois de o operador escolher expressamente USAR TXT,
    // vincular esta nova fotografia do bloco como ponto de partida das
    // proximas sincronizacoes. Isso evita a pergunta legada reaparecer
    // eternamente quando o TXT possui uma vinheta ambigua em outro slot.
    for(const auto& id:repairedOldMergeIds){
        auto found=std::find_if(candidate.blocks().begin(),candidate.blocks().end(),
            [&](const catarina::Block& b){return b.id==id;});
        if(found==candidate.blocks().end())continue;
        auto& sigs=incomingBaselines[id];sigs.clear();
        for(const auto& i:found->items)
            sigs.push_back(catarina::Timeline::sourceSignature(i));
    }
    for(const auto& id:explicitTxtSourceIds) {
        if(report.skippedSourceBlockIds.contains(id))continue;
        auto found=std::find_if(candidate.blocks().begin(),candidate.blocks().end(),
            [&](const catarina::Block& b){return b.id==id;});
        if(found==candidate.blocks().end())continue;
        auto& sigs=incomingBaselines[id];
        sigs.clear();
        for(const auto& i:found->items)
            sigs.push_back(catarina::Timeline::sourceSignature(i));
    }
    const bool baselinesChanged=incomingBaselines!=sourceBaselines_;
    if(force) {
        // Evidencia verificavel: qual TXT foi lido, qual faixa estava na
        // Playlist e qual faixa entrou na reconciliacao. O operador nao
        // precisa mandar JSON operacional, codigo-fonte ou audios privados.
        QStringList lines;
        lines<<"CATARINA AUTOMACAO FM - R21Z16 - DIAGNOSTICO DA SINCRONIZACAO";
        lines<<"Data: "+QDateTime::currentDateTime().toString(Qt::ISODateWithMs);
        lines<<"TXT DIARIO ESPERADO: "+absDatedPath;
        std::set<std::string> uniqueSources;
        for(const auto& [id,file]:staged.sourceFiles)if(uniqueSources.insert(file).second)
            lines<<"FONTE REAL LIDA: "+toQt(file);
        lines<<"Blocos futuros com prioridade do TXT diario: "+QString::number(static_cast<qulonglong>(report.authoritativeGradeApplied.size()));
        lines<<"Arquivo existe: "+QString(datedInfo.isFile()?"SIM":"NAO");
        lines<<"TXT com mudanca detectada: "+QString(dailyFileChanged?"SIM":"NAO");
        lines<<"No ar (item): "+(timeline_.current()?toQt(timeline_.current()->title):QString("SEM ITEM"));
        lines<<"Blocos alterados: "+QString::number(report.updatedBlocks);
        lines<<"Historico protegido: "+QString::number(report.protectedBlocks);
        lines<<"Blocos com pendencias nao conciliados: "+QString::number(report.skippedPendingBlocks);
        lines<<"Blocos em execucao bloqueados: "+QString::number(report.skippedActiveBlocks);
        lines<<"Blocos sem origem comprovada: "+QString::number(report.untrackedManualBlocks);
        lines<<"Escolha USAR TXT para blocos legados: "+QString::number(explicitTxtSourceIds.size());
        lines<<"Blocos recuperados de mesclagem antiga: "+QString::number(repairedOldMergeIds.size());
        lines<<"";
        std::size_t foundDiff=0;
        for(const auto& source:todayBlocks) {
            auto old=std::find_if(timeline_.blocks().begin(),timeline_.blocks().end(),
                [&](const catarina::Block& b){return b.id==source.id;});
            auto after=std::find_if(candidate.blocks().begin(),candidate.blocks().end(),
                [&](const catarina::Block& b){return b.id==source.id;});
            if(old==timeline_.blocks().end())continue;
            const auto pendings=staged.prepared.unresolvedSlots.find(source.id);
            const bool hasPending=pendings!=staged.prepared.unresolvedSlots.end();
            const std::size_t count=std::max(old->items.size(),source.items.size());
            for(std::size_t i=0;i<count;++i){
                if(foundDiff>=120)break;
                const auto get=[](const catarina::Block* b,std::size_t at)->QString{
                    return b && at<b->items.size()?toQt(b->items[at].title):QString("(vazio)");
                };
                const auto was=get(&*old,i),want=get(&source,i);
                const bool pending=hasPending&&pendings->second.contains(i);
                if(!pending && was==want)continue;
                lines<<QString("BLOCO %1 %2 | POS %3 | %4")
                    .arg(toQt(source.date)).arg(source.minuteOfDay/60,2,10,QChar('0'))
                    .arg(static_cast<qulonglong>(i+1))
                    .arg(pending?"NOME AMBIGUO/AUSENTE":"DIFERENCA");
                lines<<"  PLAYLIST ANTES: "+was;
                lines<<"  TXT SOLICITA:   "+want;
                lines<<"  RECONCILIADO:  "+get(after==candidate.blocks().end()?nullptr:&*after,i);
                lines<<"  Protecao manual legada: "+QString(manualBlockIds_.contains(toQt(source.id))?"SIM":"NAO");
                lines<<"  Baseline anterior: "+QString(sourceBaselines_.contains(source.id)?"SIM":"NAO");
                lines<<"  Bloco nao conciliado: "+QString(report.skippedSourceBlockIds.contains(source.id)?"SIM":"NAO");
                lines<<"";
                ++foundDiff;
            }
            if(foundDiff>=120)break;
        }
        if(foundDiff==0)lines<<"Nenhuma divergencia de nomes detectada entre TXT e Playlist no dia atual.";
        lines<<"Este arquivo foi gerado em modo conferencia; a persistencia e confirmada pelo aviso no Catarina.";
        const QString outputDir=loadedTxtFolder();
        if(QDir().mkpath(outputDir)){
            QSaveFile diagnostic(QDir(outputDir).filePath("DIAGNOSTICO_SYNC_R21Z16.txt"));
            const QByteArray bytes=lines.join('\n').toUtf8();
            if(diagnostic.open(QIODevice::WriteOnly) && diagnostic.write(bytes)==bytes.size())
                diagnostic.commit();
        }
    }
    const bool authorityClearsManual=std::any_of(report.authoritativeGradeApplied.begin(),report.authoritativeGradeApplied.end(),
        [&](const auto& id){return manualBlockIds_.contains(toQt(id));});
    if(report.updatedBlocks || regeneratedFutureDays || baselinesChanged || authorityClearsManual) {
        // Uma regeneracao de dia futuro pode retirar blocos. Guardar a
        // versao operacional antiga antes de publicar qualquer alteracao.
        // Nunca esperar um worker de escrita na interface durante a sincronizacao automatica.
        // Repetir a leitura mais tarde preserva a verificacao da assinatura e do cursor.
        if(read&&(regeneratedFutureDays||report.updatedBlocks)&&legacyMirror_.busy()){
            QTimer::singleShot(1200,this,[this,force]{checkExternalTxt(force);});return;
        }
        if((regeneratedFutureDays || report.updatedBlocks) && !flushLegacyMirror())return;
        if((regeneratedFutureDays || report.updatedBlocks) && QFileInfo::exists(storagePath())) {
            const QString backup=storagePath()+".antes-sync-futuro-"+
                QDateTime::currentDateTime().toString("yyyyMMdd-hhmmsszzz")+".json";
            if(!QFile::copy(storagePath(),backup)) {
                statusLabel_->setText("SINCRONIZAÇÃO SUSPENSA: backup da programação falhou.");
                return;
            }
        }
        // Fixar escolhas antes de publicar a nova fila.
        if(staged.selections.changed()) {
            std::string error;
            if(!staged.selections.save(request.selectionsFile,error)) {
                statusLabel_->setText("SINCRONIZAÇÃO BLOQUEADA: não foi possível fixar sorteios.");
                return;
            }
        }
        const auto previous=timeline_;
        const auto previousBaselines=sourceBaselines_;
        const auto previousFingerprint=lastSourceFingerprint_;
        const bool previouslyManaged=syncManaged_;
        const auto oldManualIds=manualBlockIds_;
        // If the selection journal changed, its new digest is checked next tick.
        // Never hash all files a second time on the operational thread.
        lastSourceFingerprint_=read?read->fingerprint:sourceFingerprint();
        timeline_=std::move(candidate);
        // A escolha USAR TXT descarta somente o suposto conflito LEGADO.
        // Nao tocar em marcas de blocos de outras datas.
        for(const auto& id:explicitTxtSourceIds)
            if(!report.skippedSourceBlockIds.contains(id))
                manualBlockIds_.remove(toQt(id));
        for(const auto& id:repairedOldMergeIds)
            manualBlockIds_.remove(toQt(id));
        for(const auto& id:report.authoritativeGradeApplied)
            manualBlockIds_.remove(toQt(id));
        sourceBaselines_=std::move(incomingBaselines);
        syncManaged_=true;
        if(!savePlan()) {
            timeline_=previous;
            sourceBaselines_=previousBaselines;
            lastSourceFingerprint_=previousFingerprint;
            syncManaged_=previouslyManaged;
            manualBlockIds_=oldManualIds;
            if(force)QMessageBox::critical(this,"GRADE nao salva",
                "A mesclagem nao foi persistida; a Playlist anterior foi mantida.");
            return;
        }
        // O salvamento ja publicou o manifesto com estado de fonte verificado.
        if(!datedHash.isEmpty()){
            syncSettings.setValue(pathKey,absDatedPath);
            syncSettings.setValue(digestKey,datedHash.toHex());
        }
        rememberDailyDigests();
        if(!report.authoritativeGradeApplied.empty())
            appendOccurrence("GRADE_DIARIA_PRIORITARIA",QString("%1 bloco(s) futuros conferidos pelo TXT diario.").arg(static_cast<qulonglong>(report.authoritativeGradeApplied.size())));
        missingItems_.clear();
        refreshPlaylist();
        refreshNowPlaying();
        appendOccurrence("SINCRONIZACAO_TXT",QString("blocos de hoje: %1, dias futuros: %2, protegidos: %3")
            .arg(static_cast<qulonglong>(report.updatedBlocks))
            .arg(static_cast<qulonglong>(regeneratedFutureDays))
            .arg(static_cast<qulonglong>(protectedFutureDays)));
        const QString result=QString("GRADE/TXT%5: %1 bloco(s) de hoje, %2 dia(s) futuro(s); %3 audio(s) do TXT incorporado(s) em blocos editados; %4 legado(s) aguardando origem; %6 bloco(s) com conflito real simultâneo. NO AR mantido.")
            .arg(static_cast<qulonglong>(report.updatedBlocks))
            .arg(static_cast<qulonglong>(regeneratedFutureDays))
            .arg(static_cast<qulonglong>(report.mergedTxtItems))
            .arg(static_cast<qulonglong>(report.untrackedManualBlocks))
            .arg(dailyFileChanged?QStringLiteral(" DIARIO"):QString())
            .arg(static_cast<qulonglong>(report.verifiedConcurrentBlocks));
        const QString partial=staged.prepared.unresolvedSlots.empty()?QString():
            QString("\n\nATENCAO: %1 bloco(s) contem nomes/codigos pendentes; %2 audio(s) antigos preservados e %3 bloco(s) nao conciliados.\n%4")
                .arg(static_cast<qulonglong>(staged.prepared.unresolvedSlots.size()))
                .arg(static_cast<qulonglong>(report.preservedPendingItems))
                .arg(static_cast<qulonglong>(report.skippedPendingBlocks))
                .arg(staged.prepared.unresolvedReasons.empty()?QString():
                     catarinaText(staged.prepared.unresolvedReasons.front()));
        const QString recovered=repairCivilDay ?
            QString("DIA ATUAL RECUPERADO: %1 bloco(s); %2 item(ns) pendente(s), sem tocar. Confira a Playlist.")
                .arg(static_cast<qulonglong>(report.updatedBlocks))
                .arg(static_cast<qulonglong>(report.recoveredPendingItems)) : QString();
        statusLabel_->setText(repairCivilDay?recovered:
            report.untrackedManualBlocks?"GRADE REQUER ESCOLHA DE ORIGEM: "+result:result);
        const QString activeWarning=report.skippedActiveBlocks?
            QString("\n\n%1 bloco(s) em execução preservado(s) por não haver "
                    "correspondência segura da faixa NO AR no TXT.")
                .arg(static_cast<qulonglong>(report.skippedActiveBlocks)):QString();
        if(force&&!timeline_.hasStarted())QMessageBox::information(this,"GRADE atualizada (conferencia parcial)",
            (repairCivilDay?recovered+"\n\n":QString())+result+partial+activeWarning+"\n\nConferencia por posicao em COMPROVACAO/DIAGNOSTICO_SYNC_R21Z16.txt.");
    }
    // Mesma fotografia registrada na playlist persistida, inclusive se o
    // unico efeito foi manter blocos protegidos.
    if(!report.updatedBlocks && !regeneratedFutureDays && !baselinesChanged && !authorityClearsManual) {
        const auto previousFingerprint=lastSourceFingerprint_;
        const bool previouslyManaged=syncManaged_;
        // If the selection journal changed, its new digest is checked next tick.
        // Never hash all files a second time on the operational thread.
        lastSourceFingerprint_=read?read->fingerprint:sourceFingerprint();
        syncManaged_=true;
        if(!savePlan()){
            lastSourceFingerprint_=previousFingerprint;
            syncManaged_=previouslyManaged;
            if(force)QMessageBox::critical(this,"GRADE nao salva",
                "Nao foi possivel salvar o estado conferido; Playlist preservada.");
            return;
        }
        if(!datedHash.isEmpty()){
            syncSettings.setValue(pathKey,absDatedPath);
            syncSettings.setValue(digestKey,datedHash.toHex());
        }
        rememberDailyDigests();
        const QString result=QString("GRADE conferida: nenhum bloco futuro alterado. %1 bloco(s) protegido(s) por histórico/edição local; %2 sem origem no TXT preservado(s); %3 bloco(s) legado(s) sem comprovação da origem.")
            .arg(static_cast<qulonglong>(report.protectedBlocks))
            .arg(static_cast<qulonglong>(report.missingSourceBlocksPreserved))
            .arg(static_cast<qulonglong>(report.untrackedManualBlocks));
        statusLabel_->setText(report.untrackedManualBlocks?"GRADE AGUARDANDO ORIGEM LEGADA: "+result:result);
        if(force&&!timeline_.hasStarted()){
            const QString pending=staged.prepared.unresolvedSlots.empty()?QString():
                QString("\n\n%1 bloco(s) com itens AMBIGUOS / NAO ENCONTRADOS. "
                        "Esses itens NAO foram substituidos.\nPrimeiro problema: %2")
                    .arg(static_cast<qulonglong>(staged.prepared.unresolvedSlots.size()))
                    .arg(catarinaText(staged.prepared.unresolvedReasons.front()));
            const QString currentBlock=report.skippedActiveBlocks?
                QString("\n\n%1 bloco(s) em execução não alterado(s), porque a faixa NO AR "
                        "não corresponde à posição no TXT. Preserve a faixa atual "
                        "e ajuste os itens futuros sem deslocar o item NO AR.")
                    .arg(static_cast<qulonglong>(report.skippedActiveBlocks)):QString();
            QMessageBox::information(this,"GRADE conferida",result+pending+currentBlock+
                "\n\nConferencia por posicao em COMPROVACAO/DIAGNOSTICO_SYNC_R21Z16.txt.");
        }
    }
    pendingSourceFingerprint_.clear();
    pendingSourceObservations_=0;
    if(!datedFile)ensureEditableGradeDay(currentDay);
}

QString MainWindow::storagePath() const {
    const auto folder = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(folder);
    return folder + "/playlist_operacional.json";
}

bool MainWindow::savePlan(bool interactiveEdit) {
    catarina::performance::Scope monitorScope(performanceMonitor_,catarina::performance::Operation::Save);
    if (loading_) return false;
    QElapsedTimer perf;perf.start();
    // Transacao incremental: publica apenas os dias alterados;
    // somente depois publica o manifesto oficial. Nunca publica meia grade.
    QString error;
    const QString dataDir=QFileInfo(storagePath()).absolutePath();
    QString committedGeneration;
    QList<QJsonArray> days;
    DailyRepository::CommitTimings timings;
    if(!DailyRepository::commit(dataDir,timeline_,manualBlockIds_,sealedBlockIds_,
                                sourceBaselines_,syncManaged_,lastSourceFingerprint_,
                                dailyGeneration_,committedGeneration,error,interactiveEdit?0:3000,nullptr,&timings,&days)) {
        unsavedChanges_=true;
        statusLabel_->setText("FALHA AO SALVAR DIAS: sincronizacao suspensa! "+error);
        return false;
    }
    const auto manifestMs=perf.elapsed();
    dailyGeneration_=committedGeneration;
    unsavedChanges_=false;
    // Oficial ja confirmado. O espelho legado nao precisa bloquear a UI.
    enqueueLegacyMirror({},days);
    scheduleLoadedTxtExport();
    const auto elapsed=perf.elapsed();
    if(elapsed>=(interactiveEdit?40:250))appendOccurrence("PERF_GRADE",QString("SALVAR total=%1ms manifesto=%2ms preparar=%3ms verificar=%4ms escrever=%5ms sem_mudanca=%6 dias_gravados=%7 dias_reutilizados=%8 dias_preparados=%9 dias_cache=%10 espelho=worker").arg(elapsed).arg(manifestMs).arg(timings.prepareMs).arg(timings.verifyMs).arg(timings.writeMs).arg(timings.unchanged?1:0).arg(timings.daysWritten).arg(timings.daysReused).arg(timings.daysPrepared).arg(timings.daysCached));
    return true;
}

void MainWindow::enqueueLegacyMirror(const QJsonArray& blocks,const QList<QJsonArray>& days){
    // Commits sem mudanca conservam a geracao: nao repetir o espelho.
    const auto last=legacyMirror_.latest();
    if(mirrorGeneration_==dailyGeneration_ && mirrorSubmitted_ &&
       (legacyMirror_.busy()||(last&&last->sequence==mirrorSubmitted_&&last->result.ok)))return;
    auto toArray=[](const QSet<QString>& set){auto sorted=set.values();std::sort(sorted.begin(),sorted.end());QJsonArray arr;for(const auto& id:sorted)arr.append(id);return arr;};
    const QJsonObject legacy{{"schema",2},{"blocks",blocks},{"syncManaged",syncManaged_},{"manualBlocks",toArray(manualBlockIds_)},{"sealedBlocks",toArray(sealedBlockIds_)},{"sourceFingerprint",QString::fromLatin1(lastSourceFingerprint_.toHex())},{"dailyOfficial",true},{"dailyGeneration",dailyGeneration_}};
    mirrorSubmitted_=legacyMirror_.submit({storagePath(),dailyGeneration_,legacy,days});
    mirrorGeneration_=dailyGeneration_;
}
void MainWindow::observeLegacyMirror(){
    const auto completion=legacyMirror_.latest();if(!completion||completion->sequence<=mirrorObserved_)return;
    mirrorObserved_=completion->sequence;if(completion->sequence!=mirrorSubmitted_)return;
    const auto& result=completion->result;
    if(!result.ok){
        appendOccurrence("ESPELHO_LEGADO_FALHA",result.error);
        if(statusLabel_)statusLabel_->setText("DIAS SALVOS; espelho legado pendente (confira log).");
    }
    else if(result.milliseconds>=250)appendOccurrence("PERF_GRADE",QString("ESPELHO worker=%1ms").arg(result.milliseconds));
}
bool MainWindow::flushLegacyMirror(){
    const auto completion=legacyMirror_.flush();observeLegacyMirror();
    if(completion&&!completion->result.ok){if(statusLabel_)statusLabel_->setText("DIAS SALVOS; espelho legado pendente: "+completion->result.error);return false;}return true;
}

QString MainWindow::loadedTxtFolder() const {
    // The installer places the exe in the installation root; a local build
    // may still use dist. Never resolve to C:/ just because the exe is in root.
    QDir root(QCoreApplication::applicationDirPath());
    if(root.dirName().compare("dist",Qt::CaseInsensitive)==0)root.cdUp();
    return root.filePath("COMPROVACAO");
}

void MainWindow::scheduleLoadedTxtExport() {
    if(txtExportTimer_ && !timeline_.blocks().empty() && !unsavedChanges_)
        txtExportTimer_->start();
}

void MainWindow::writeLoadedTxtExport() {
    catarina::performance::Scope monitorScope(performanceMonitor_,catarina::performance::Operation::TxtSnapshot);
    // Nada de percorrer/escrever milhares de linhas na thread da interface.
    // A memoria oficial so entra aqui APOS commit concluido (savePlan).
    if(loading_ || unsavedChanges_ || timeline_.blocks().empty() || !txtExportPool_)return;
    auto snapshot=timeline_.blocks(); // fotografia imutavel da versao salva
    const QString folder=loadedTxtFolder();
    const std::string generatedAt=QDateTime::currentDateTime()
        .toString("yyyy-MM-dd HH:mm:ss").toStdString();
    // Derived TXT only: discard obsolete queued snapshots, never a running
    // job or the official committed generation. One active + one pending.
    txtExportPool_->clear();
    txtExportPool_->start([snapshot=std::move(snapshot),folder,generatedAt]{
        auto reportError=[&folder](const QString& detail){
            // Log de falha escrito pela tarefa; NAO acessa MainWindow/QWidgets.
            const QString parent=QFileInfo(folder).absolutePath();
            if(!QDir().mkpath(parent))return;
            QFile log(QDir(parent).filePath("COMPROVACAO_ERROS.log"));
            if(log.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)){
                const QByteArray line=(QDateTime::currentDateTime().toString(Qt::ISODateWithMs)
                    +" | "+detail+"\n").toUtf8();
                log.write(line);
            }
        };
        if(!QDir().mkpath(folder)){
            reportError("Nao criou pasta " + folder);return;
        }
        for(const auto& day:catarina::loadedProgrammingDates(snapshot)){
            const QString file=QDir(folder).filePath("PROGRAMACAO_CARREGADA_"
                +QString::fromStdString(day)+".txt");
            const std::string body=catarina::loadedProgrammingTxt(snapshot,day,generatedAt);
            const QByteArray bytes(body.data(),static_cast<qsizetype>(body.size()));
            QSaveFile output(file);
            if(!output.open(QIODevice::WriteOnly)){
                reportError("Nao abriu " + file);return;
            }
            if(output.write(bytes)!=bytes.size() || !output.commit()){
                output.cancelWriting();
                reportError("Nao concluiu " + file);return;
            }
        }
    });
}

bool MainWindow::readPlan(const QString& source) {
    if(source.isEmpty()) {
        DailyRepository::State state;
        QString error;
        const auto status=DailyRepository::load(
            QFileInfo(storagePath()).absolutePath(),state,error);
        if(status==DailyRepository::Status::Invalid) {
            // NUNCA carregar espelho legado possivelmente obsoleto: seria
            // capaz de ressuscitar itens que o operador excluiu.
            unsavedChanges_=true;
            QMessageBox::critical(this,"PROGRAMACAO DIARIA PROTEGIDA",
                "Os JSON oficiais nao passaram na verificacao de integridade. "
                "O Catarina NAO carregou uma copia antiga automaticamente.\n\n"+error+
                "\n\nPreserve a pasta programacao_diaria e confira os backups.");
            return false;
        }
        if(status==DailyRepository::Status::Loaded) {
            timeline_=std::move(state.timeline);
            manualBlockIds_=std::move(state.manualBlocks);
            sealedBlockIds_=std::move(state.sealedBlocks);
            sourceBaselines_=std::move(state.sourceBaselines);
            syncManaged_=state.syncManaged;
            lastSourceFingerprint_=state.sourceFingerprint;
            dailyGeneration_=state.generation;
            pendingSourceFingerprint_.clear();pendingSourceObservations_=0;
            unsavedChanges_=false;
            enqueueLegacyMirror(DailyRepository::legacyBlocks(timeline_));
            return true;
        }
    }
    // Migracao de formato legado: somente quando NAO existe manifesto oficial.
    QFile input(source.isEmpty() ? storagePath() : source);
    if (!input.exists()) return false;
    if (!input.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, "Grade", "Não foi possível ler o arquivo da programação.");
        return false;
    }
    QJsonParseError error;
    auto doc = QJsonDocument::fromJson(input.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject() ||
        (doc.object().value("schema").toInt() != 1 && doc.object().value("schema").toInt() != 2)) {
        QMessageBox::warning(this, "Grade", "Arquivo da programação inválido. Nenhum item foi carregado.");
        return false;
    }
    Timeline restored;
    for (const auto& val : doc.object().value("blocks").toArray()) {
        const auto obj = val.toObject();
        Block b;
        b.id = toStd(obj.value("id").toString());
        b.date = toStd(obj.value("date").toString());
        b.minuteOfDay = obj.value("minute").toInt(-1);
        const int bType = obj.value("type").toInt(-1);
        if (bType < 0 || bType > 1) { QMessageBox::warning(this, "Grade", "Tipo de bloco inválido. Arquivo preservado."); return false; }
        b.type = static_cast<BlockType>(bType);
        b.label = toStd(obj.value("label").toString());
        if(obj.contains("hardStart") && !obj.value("hardStart").isBool()) return false;
        b.hardStart = obj.value("hardStart").toBool(false);
        b.flexibleStart=b.hardStart&&obj.value("flexibleStart").toBool(false);
        b.fixedWaitSeconds=std::clamp(obj.value("fixedWaitSeconds").toInt(-1),-1,3600);
        b.fixedOverride=obj.value("fixedOverride").toBool(false);
        for (const auto& itemVal : obj.value("items").toArray()) {
            const auto data = itemVal.toObject();
            const int t = data.value("type").toInt(-1);
            if (t < 0 || t > static_cast<int>(ItemType::Track)) {
                QMessageBox::warning(this, "Grade", "Tipo de item inválido. Arquivo preservado.");
                return false;
            }
            b.items.push_back({toStd(data.value("id").toString()), toStd(data.value("code").toString()),
                               toStd(data.value("title").toString()), toStd(data.value("path").toString()),
                               static_cast<ItemType>(t), data.value("duration").toInt(-1)});
        }
        if (!restored.addBlock(std::move(b))) {
            QMessageBox::warning(this, "Grade", "Programação possui dados repetidos ou inválidos. Arquivo original preservado.");
            return false;
        }
    }
    timeline_ = std::move(restored);
    dailyGeneration_.clear(); // O legado nao possui manifesto diario oficial.
    manualBlockIds_.clear();
    sealedBlockIds_.clear();
    sourceBaselines_.clear();
    syncManaged_ = false;
    const auto root=doc.object();
    if (root.value("schema").toInt()==2 && root.value("syncManaged").toBool(false)) {
        syncManaged_=true;
        for(const auto& val:root.value("manualBlocks").toArray())
            if(val.isString())manualBlockIds_.insert(val.toString());
        for(const auto& val:root.value("sealedBlocks").toArray())
            if(val.isString())sealedBlockIds_.insert(val.toString());
    } else {
        // Formatos importados/anteriores NAO documentavam exclusoes manuais.
        // Bloqueamos todos os blocos em vez de arriscar itens fantasmas.
        for(const auto& b:timeline_.blocks())manualBlockIds_.insert(toQt(b.id));
    }
    if(syncManaged_ && root.value("sourceFingerprint").isString())
        lastSourceFingerprint_=QByteArray::fromHex(root.value("sourceFingerprint").toString().toLatin1());
    else lastSourceFingerprint_=sourceFingerprint();
    pendingSourceFingerprint_.clear();
    pendingSourceObservations_=0;
    unsavedChanges_=false;
    return true;
}

std::string MainWindow::selectedBlockId() const {
    const int row = playlist_->currentRow();
    if (row < 0) return {};
    auto* item = playlist_->item(row, 0);
    return item ? toStd(item->data(Qt::UserRole+1).toString()) : std::string{};
}
std::string MainWindow::selectedItemId() const {
    const int row = playlist_->currentRow();
    if (row < 0) return {};
    auto* item = playlist_->item(row, 0);
    return item && item->data(Qt::UserRole).toString() == "item"
        ? toStd(item->data(Qt::UserRole+2).toString()) : std::string{};
}

void MainWindow::addFilesToSelectedBlock() {
    notePlaylistActivity();
    if(!requireAdmin())return;
    if (selectedBlockId().empty()) {
        QMessageBox::information(this, "Inserção", "Selecione primeiro um bloco ou um áudio da playlist.");
        return;
    }
    const auto files = QFileDialog::getOpenFileNames(this, "Inserir arquivos de áudio", QDir::homePath(), kAudioFilter);
    insertPaths(files);
}

void MainWindow::insertPaths(const QStringList& paths) {
    notePlaylistActivity();
    catarina::performance::Scope editScope(performanceMonitor_,catarina::performance::Operation::ManualEdit);
    if(!requireAdmin())return;
    const std::string blockId = selectedBlockId();
    if (blockId.empty() || paths.isEmpty()) return;
    const std::string target = selectedItemId();
    const auto it = std::find_if(timeline_.blocks().begin(),timeline_.blocks().end(),[&](const Block& b) { return b.id==blockId; });
    if (it == timeline_.blocks().end()) return;
    const auto selectedType=it->type; // iterador anterior nao sobrevive a uma insercao
    const auto originalToken=timeline_.contentToken();
    auto staged=timeline_;
    std::vector<std::string> changed;
    const auto revision=timeline_.revision();
    const auto previousManual=manualBlockIds_;
    auto after = target;
    int count = 0;
    QString catalogError;const bool catalogReady=refreshOperationalCatalog(catalogError);
    for (const auto& path : paths) {
        QFileInfo file(path);
        if (!file.isFile()) continue;
        const bool isTxt=file.suffix().compare("txt",Qt::CaseInsensitive)==0;
        const std::string id = toStd(uniqueId());
        Item i{id, isTxt?"TXT":std::string{}, toStd(file.completeBaseName()),
               toStd(file.absoluteFilePath()), isTxt?ItemType::Txt:
               selectedType == BlockType::Commercial ? ItemType::Commercial : ItemType::Music, 0};
        if(!isTxt&&catalogReady){
            const auto record=operationalAudio(file.absoluteFilePath());
            if(!record.code.isEmpty())i.code=toStd(record.code);
            if(record.category=="MUSICA")i.type=ItemType::Music;
            else if(record.category=="VINHETA")i.type=ItemType::Vinheta;
            else if(record.category=="COMERCIAL")i.type=ItemType::Commercial;
            else if(record.category=="TRILHA")i.type=ItemType::Track;
            else if(!record.id.isEmpty())i.type=ItemType::Other;
        }
        // Primeiro acima do item selecionado. Demais após o recém inserido.
        const bool inserted = staged.insertItem(blockId, std::move(i), after,
                                !target.empty() && after == target ? InsertSide::Before : InsertSide::After);
        if (!inserted) continue;
        changed.push_back(id);
        after = id;
        ++count;
    }
    if (count) {
        QString notice;
        if(!confirmMusicRules(staged,changed,notice)||timeline_.revision()!=revision||timeline_.contentToken()!=originalToken){statusLabel_->setText("Inserção cancelada: conflito ou programação atualizada.");return;}
        auto previous=std::move(timeline_);
        timeline_=std::move(staged);
        markManualBlock(blockId);
        if(!savePlan(true)){
            timeline_=std::move(previous);manualBlockIds_=previousManual;
            statusLabel_->setText("INSERCAO NAO SALVA; lista anterior preservada. "+statusLabel_->text());
            return;
        }
        appendOccurrence("EDICAO_MANUAL",QString("Inseridos %1 audio(s), bloco ").arg(count)+toQt(blockId));
        refreshPlaylist(true);
        if(!notice.isEmpty())statusLabel_->setText(notice);
    }
    if (count != paths.size()) statusLabel_->setText(QString("%1 de %2 arquivos inseridos; posição no ar/histórico é protegida").arg(count).arg(paths.size()));
}

void MainWindow::addSelectedFileFromAcervo() {
    if(!requireAdmin())return;
    if(libraryPanel_)libraryPanel_->insertSelected();
}

void MainWindow::addProgrammedPause() {
    notePlaylistActivity();
    if(!requireAdmin())return;
    const auto blockId = selectedBlockId();
    if (blockId.empty()) {
        QMessageBox::information(this, "Pausa", "Selecione o bloco ou o próximo item para inserir a pausa.");
        return;
    }
    const auto previous=timeline_;
    const auto previousManual=manualBlockIds_;
    const std::string selected = selectedItemId();
    Item pause{toStd(uniqueId()), {}, "PAUSA PROGRAMADA", {}, ItemType::Pause, 0};
    if (!timeline_.insertItem(blockId, std::move(pause), selected, InsertSide::Before)) {
        statusLabel_->setText("Não é possível inserir a pausa no ar/histórico.");
        return;
    }
    markManualBlock(blockId);
    if(!savePlan(true)){
        timeline_=previous;manualBlockIds_=previousManual;
        statusLabel_->setText("PAUSA NAO SALVA; lista anterior preservada. "+statusLabel_->text());
        return;
    }
    refreshPlaylist();
}

void MainWindow::removeSelection() {
    notePlaylistActivity();
    catarina::performance::Scope editScope(performanceMonitor_,catarina::performance::Operation::ManualEdit);
    if(!requireAdmin())return;
    const auto id = selectedItemId();
    if (id.empty()) return;
    const auto successor=timeline_.deletionSuccessor(id);
    const auto previousManual=manualBlockIds_;
    const auto blockId=selectedBlockId();
    const auto deletion=timeline_.deleteItemAndPublish(id,[this,&blockId]{
        markManualBlock(blockId);return savePlan(true);
    });
    if (deletion==Timeline::DeleteResult::Rejected) {
        statusLabel_->setText(airMix_->active() ?
            "EDICAO PROTEGIDA: somente NO AR e historico. "
            "A proxima faixa pode ser excluida ate comecar." :
            "Não é permitido excluir áudio no ar ou do histórico.");
        return;
    }
    if(deletion==Timeline::DeleteResult::PublishFailed){
        manualBlockIds_=previousManual;
        statusLabel_->setText("EXCLUSAO NAO SALVA; item preservado. "+statusLabel_->text());
        return;
    }
    missingItems_.remove(toQt(id));
    appendOccurrence("EDICAO_MANUAL", "Item excluido: "+toQt(id));
    refreshPlaylist(true,successor);
    playlist_->setFocus(Qt::OtherFocusReason);
}

void MainWindow::clearSelectedBlock() {
    notePlaylistActivity();
    if(!requireAdmin())return;
    const auto id=selectedBlockId();
    if(id.empty())return;
    const auto found=std::find_if(timeline_.blocks().begin(),timeline_.blocks().end(),
        [&](const catarina::Block& block){return block.id==id;});
    if(found==timeline_.blocks().end())return;
    if(found->items.empty()){
        statusLabel_->setText("Bloco ja vazio. Se houver desfazer disponivel, use o botao direito.");
        return;
    }
    const auto now=QDateTime::currentDateTimeUtc();
    const auto block= *found; // fotografia COMPLETA: UIDs, codigos, duracoes, ordem
    if(toQt(block.date)<QDate::currentDate().toString("yyyy-MM-dd")){
        QMessageBox::warning(this,"Bloco protegido","Nao e permitido esvaziar blocos de dias anteriores.");
        return;
    }
    if(QMessageBox::question(this,"Esvaziar bloco",
        "Esvaziar todos os itens deste bloco futuro?\n\n"
        "Voce podera RESTAURAR pelo botao direito por ate 5 minutos. "
        "Depois desse prazo, a exclusao torna-se definitiva.\n"
        "O bloco NO AR e o historico nao serao alterados.",
        QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
    const auto previous=timeline_;
    const auto previousManual=manualBlockIds_;
    if(!timeline_.clearBlock(id)){
        statusLabel_->setText("O bloco esta no ar ou no historico; exclusao protegida.");
        return;
    }
    markManualBlock(id);
    if(!savePlan()){
        timeline_=previous;
        manualBlockIds_=previousManual;
        refreshPlaylist();
        QMessageBox::critical(this,"Nao foi possivel esvaziar",
            "A programacao nao foi salva. A Playlist anterior foi restaurada em memoria.");
        return;
    }
    BlockClearUndo snapshot;
    snapshot.original=block;
    snapshot.createdAt=now;
    snapshot.expiresAt=now.addSecs(5*60);
    snapshot.wasManual=previousManual.contains(toQt(id));
    snapshot.wasSealed=sealedBlockIds_.contains(toQt(id));
    const QString key=toQt(id);
    recentBlockClears_.insert(key,std::move(snapshot));
    const QDateTime expires=now.addSecs(5*60);
    QTimer::singleShot(5*60*1000,this,[this,key,now]{
        const auto it=recentBlockClears_.find(key);
        if(it!=recentBlockClears_.end() && it->createdAt==now)
            recentBlockClears_.erase(it);
    });
    appendOccurrence("EDICAO_MANUAL","Bloco esvaziado; desfazer ate "+
        expires.toLocalTime().toString("HH:mm:ss")+": "+key);
    refreshPlaylist();
    statusLabel_->setText("BLOCO ESVAZIADO: botao direito > RESTAURAR BLOCO (05:00). "
        "O desfazer expira automaticamente e nao atravessa a virada do dia.");
}

void MainWindow::restoreRecentlyClearedBlock() {
    notePlaylistActivity();
    if(!requireAdmin())return;
    const QString key=toQt(selectedBlockId());
    auto undo=recentBlockClears_.find(key);
    if(undo==recentBlockClears_.end()){
        QMessageBox::information(this,"Restaurar bloco",
            "Nao existe um esvaziamento recente para este bloco.");
        return;
    }
    if(QDateTime::currentDateTimeUtc()>=undo->expiresAt ||
       undo->createdAt.toLocalTime().date()!=QDate::currentDate()){
        recentBlockClears_.erase(undo);
        QMessageBox::information(this,"Restaurar bloco",
            "Os 5 minutos ja passaram. O esvaziamento esta confirmado.");
        return;
    }
    const auto current=std::find_if(timeline_.blocks().begin(),timeline_.blocks().end(),
        [&](const catarina::Block& b){return toQt(b.id)==key;});
    if(current==timeline_.blocks().end() || !current->items.empty()){
        // Nao sobrescrever insercoes/alteracoes realizadas depois de ESVAZIAR.
        QMessageBox::warning(this,"Bloco ja alterado",
            "Este bloco recebeu novos itens apos ser esvaziado. Restauracao automatica "
            "bloqueada para nao apagar edicoes posteriores.");
        return;
    }
    const BlockClearUndo snapshot=undo.value();
    if(QMessageBox::question(this,"Restaurar bloco esvaziado",
        QString("Restaurar os %1 itens originais deste bloco?\n\n"
                "Restam menos de 5 minutos desde o esvaziamento. "
                "A operacao nao modifica o NO AR ou o historico.")
            .arg(static_cast<qulonglong>(snapshot.original.items.size())),
        QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
    const auto before=timeline_;
    const auto priorManual=manualBlockIds_;
    const auto priorSealed=sealedBlockIds_;
    std::string error;
    const std::string today=QDate::currentDate().toString("yyyy-MM-dd").toStdString();
    if(!timeline_.restoreUnstartedBlock(snapshot.original,today,error)){
        QMessageBox::warning(this,"Bloco protegido",
            "Restauracao nao realizada: "+toQt(error));
        return;
    }
    if(snapshot.wasManual)manualBlockIds_.insert(key);
    else manualBlockIds_.remove(key);
    if(snapshot.wasSealed)sealedBlockIds_.insert(key);
    else sealedBlockIds_.remove(key);
    if(!savePlan()){
        timeline_=before;
        manualBlockIds_=priorManual;
        sealedBlockIds_=priorSealed;
        refreshPlaylist();
        QMessageBox::critical(this,"Restauracao nao salva",
            "Falha na gravacao. A Playlist foi preservada.");
        return;
    }
    recentBlockClears_.remove(key);
    refreshPlaylist();
    appendOccurrence("DESFAZER_ESVAZIAMENTO","Bloco restaurado dentro de 5 min: "+key);
    statusLabel_->setText(QString("BLOCO RESTAURADO: %1 item(ns) na ordem original. "
        "NO AR e historico preservados.")
        .arg(static_cast<qulonglong>(snapshot.original.items.size())));
}

const std::vector<catarina::rules::Key>& MainWindow::musicIdentity(const Item& item) {
    static const std::vector<catarina::rules::Key> empty;
    if(item.type!=ItemType::Music&&item.type!=ItemType::Vinheta)return empty;
    const QString key=QString::number(int(item.type))+QChar(31)+toQt(item.code)+QChar(31)+toQt(item.title)+QChar(31)+toQt(item.path);
    const auto existing=musicRuleIdentityCache_.constFind(key);
    if(existing!=musicRuleIdentityCache_.cend())return existing.value();
    const auto parsed=catarina::rules::qt::keys(item);
    if(musicRuleIdentityCache_.size()>=20000)musicRuleIdentityCache_.clear();
    return musicRuleIdentityCache_.insert(key,parsed).value();
}

bool MainWindow::confirmMusicRules(const Timeline& staged,const std::vector<std::string>& changed,QString& notice) {
    using namespace catarina::rules;
    namespace rq=catarina::rules::qt;
    notice.clear();
    catarina::performance::Scope ruleScope(performanceMonitor_,catarina::performance::Operation::MusicRules);
    if(changed.empty())return true;
    const QSettings settings;
    if(settings.value("regras_musicais/suspensas",false).toBool())return true;
    const auto policy=rq::policy(settings);
    if((!policy.past&&!policy.future)||(!policy.track&&!policy.artist&&!policy.folder&&!policy.vinheta))return true;
    const std::set<std::string> wanted(changed.begin(),changed.end());
    if(musicRuleIdentityCache_.size()>20000)musicRuleIdentityCache_.clear();
    const auto keysFor=[this](const Item& item)->const std::vector<Key>&{return musicIdentity(item);};
    std::set<std::pair<Kind,std::string>> relevantKeys;
    for(const auto& b:staged.blocks())for(const auto& item:b.items)
        if(wanted.count(item.id))for(const auto& key:keysFor(item))
            if(policy.minutes(key.kind)>0)relevantKeys.emplace(key.kind,key.value);
    if(relevantKeys.empty())return true;
    const auto relevant=[&](const Item& item){
        std::vector<Key> keys;
        for(const auto& key:keysFor(item))if(relevantKeys.count({key.kind,key.value}))keys.push_back(key);
        return keys;
    };
    const auto now=QDateTime::currentDateTime();
    const auto current=staged.current();
    bool reached=!current;
    qint64 time=0;
    std::string date;
    const auto nowSeconds=now.toSecsSinceEpoch();
    Index index;
    struct Candidate {std::vector<Key> keys;Entry entry;};
    std::vector<Candidate> candidates;
    for(const auto& block:staged.blocks()){
        if(date!=block.date||block.hardStart||!current){
            const auto d=QDate::fromString(toQt(block.date),"yyyy-MM-dd");
            const qint64 nominal=QDateTime(d,QTime(block.minuteOfDay/60,block.minuteOfDay%60)).toSecsSinceEpoch();
            time=std::max(time,nominal);date=block.date;
        }
        for(const auto& item:block.items){
            const bool isCurrent=current&&item.id==current->id;
            const auto keys=relevant(item);
            // Real execution times matter only for the current item or relevant history.
            const auto actual=(isCurrent||(!reached&&policy.past&&!keys.empty()))?
                musicRuleActualStarts_.value(toQt(item.id)):QDateTime();
            if(!reached&&!isCurrent){
                if(actual.isValid()&&policy.past&&!keys.empty())index.add(keys,{item.id,item.title,actual.toSecsSinceEpoch(),true});
                continue;
            }
            if(isCurrent){
                reached=true;time=actual.isValid()?actual.toSecsSinceEpoch():nowSeconds;
            }
            if(catarina::forecast::isPendingItem(item))continue;
            const auto useful=gradeUsefulDurations_.find(item.id);
            int duration=useful!=gradeUsefulDurations_.end()?useful->second:item.durationSeconds;
            if(duration<=0)duration=probedDurationSeconds_.value(QDir::cleanPath(toQt(item.path)).toCaseFolded(),0);
            if(duration<=0)duration=item.type==ItemType::Music?180:item.type==ItemType::Vinheta?8:30;
            if(!keys.empty()){
                Entry e{item.id,item.title,time,isCurrent&&actual.isValid()};
                if(isCurrent||!current||time>=nowSeconds-60)index.add(keys,e);
                if(wanted.count(item.id))candidates.push_back({keys,e});
            }
            time+=duration;
            if(isCurrent)time=std::max(time,nowSeconds);
        }
    }
    // Persist only the last real execution per identity. Query only candidate keys.
    std::set<QString> queried;
    if(policy.past)for(const auto& candidate:candidates)for(const auto& key:candidate.keys){
        if(policy.minutes(key.kind)<=0)continue;
        const auto storage=rq::historyKey(key);
        if(!queried.insert(storage).second)continue;
        const auto parts=settings.value(storage).toStringList();
        if(parts.size()!=3)continue;
        const auto when=QDateTime::fromString(parts[0],Qt::ISODateWithMs);
        if(when.isValid()&&when<=now)index.add({key},{toStd(parts[2]),toStd(parts[1]),when.toSecsSinceEpoch(),true});
    }
    index.finish();
    QStringList messages;
    int count=0;
    for(const auto& candidate:candidates)for(const auto& conflict:index.check(candidate.keys,candidate.entry,policy)){
        ++count;if(messages.size()>=8)continue;
        const auto timestamp=QDateTime::fromSecsSinceEpoch(conflict.other.seconds).toLocalTime();
        messages<<QString("%1: %2\nConflito: %3 — %4 (%5)\nIntervalo: %6 min; mínimo: %7 min")
            .arg(rq::kindName(conflict.kind),toQt(candidate.entry.title),toQt(conflict.other.title),timestamp.toString("dd/MM HH:mm"),conflict.other.actual?"executado":"previsto")
            .arg(double(conflict.gap)/60.0,0,'f',1).arg(conflict.minimumMinutes);
    }
    if(count==0)return true;
    notice=QString("REGRAS MUSICAIS: %1 conflito(s). %2").arg(count).arg(messages.first().section('\n',0,0));
    const auto mode=settings.value("regras_musicais/modo","visual").toString();
    if(mode=="visual")return true;
    const QString text=messages.join("\n\n")+(count>messages.size()?QString("\n\nMais %1 conflito(s).").arg(count-messages.size()):QString())+
        "\n\nHorários previstos são aproximados; a sequência não será alterada automaticamente.";
    if(mode=="block"){
        QMessageBox::warning(this,"Conflito de programação",text);return false;
    }
    QMessageBox box(QMessageBox::Warning,"Conflito de programação",text,QMessageBox::NoButton,this);
    auto* proceed=box.addButton("INCLUIR / MOVER MESMO ASSIM",QMessageBox::AcceptRole);
    auto* cancel=box.addButton("CANCELAR",QMessageBox::RejectRole);box.setDefaultButton(cancel);box.exec();
    return box.clickedButton()==proceed;
}

void MainWindow::moveSelected(bool up) {
    notePlaylistActivity();
    catarina::performance::Scope editScope(performanceMonitor_,catarina::performance::Operation::ManualEdit);
    if(!requireAdmin())return;
    const auto id = selectedItemId();
    if (id.empty()) return;
    const auto blockId = selectedBlockId();
    for (const auto& block : timeline_.blocks()) {
        if (block.id != blockId) continue;
        for (std::size_t i=0; i<block.items.size(); ++i) {
            if (block.items[i].id != id) continue;
            const auto sibling = up ? (i > 0 ? i - 1 : block.items.size())
                                    : (i + 1 < block.items.size() ? i + 1 : block.items.size());
            if (sibling >= block.items.size()) return;
            const auto originalToken=timeline_.contentToken();
            auto staged=timeline_;
            const auto previousManual=manualBlockIds_;
            const auto revisionBefore=timeline_.revision();
            if (!staged.moveItem(id,blockId,block.items[sibling].id,
                                   up ? InsertSide::Before : InsertSide::After)) {
                statusLabel_->setText(airMix_->active() ?
                    "AUDIO NO AR/HISTORICO PROTEGIDO; o proximo e editavel." :
                    "Somente itens futuros podem ser reorganizados.");
                return;
            }
            if(staged.revision()==revisionBefore)return;
            QString notice;
            if(!confirmMusicRules(staged,{id},notice)||timeline_.revision()!=revisionBefore||timeline_.contentToken()!=originalToken){statusLabel_->setText("Movimento cancelado: conflito ou programação atualizada.");return;}
            auto previous=std::move(timeline_);
            timeline_=std::move(staged);
            markManualBlock(blockId);
            if(!savePlan(true)){
                timeline_=std::move(previous);manualBlockIds_=previousManual;
                statusLabel_->setText("MOVIMENTO NAO SALVO; ordem anterior preservada. "+statusLabel_->text());
                return;
            }
            appendOccurrence("EDICAO_MANUAL","Item movido: "+toQt(id));
            refreshPlaylist(true);
            statusLabel_->setText(notice.isEmpty()?QString("Ordem futura atualizada; bloco protegido contra TXT externo."):notice);
            return;
        }
    }
}

// V0.10: resolver pelo ID gravado em cada linha, jamais pelo numero de linha.
// Uma linha pode ter mudado depois da sincronizacao e antes do drop.
bool MainWindow::resolveDrop(int row, bool after, std::string& blockId,
                            std::string& anchorId, InsertSide& side) const {
    if(!playlist_ || row<0 || row>=playlist_->rowCount())return false;
    std::vector<DropRow> rows;
    const auto* target=playlist_->item(row,0);
    if(!target)return false;
    const QString targetBlock=target->data(Qt::UserRole+1).toString();
    if(targetBlock.isEmpty())return false;
    // A resolucao usa apenas o alvo e, para um cabecalho, as linhas do seu bloco.
    for(int i=row;i<playlist_->rowCount();++i) {
        const auto* cell=playlist_->item(i,0);
        if(!cell || cell->data(Qt::UserRole+1).toString()!=targetBlock)break;
        const auto kind=cell->data(Qt::UserRole).toString();
        const auto type=kind=="item"?DropRowKind::Item:
                         kind=="block"?DropRowKind::BlockHeader:DropRowKind::EmptyBlock;
        rows.push_back({type,toStd(targetBlock),toStd(cell->data(Qt::UserRole+2).toString())});
        if(rows.front().kind!=DropRowKind::BlockHeader || type==DropRowKind::Item)break;
    }
    const auto drop=resolveDropPosition(rows,0,after);
    if(!drop)return false;
    blockId=drop->blockId;anchorId=drop->anchorId;side=drop->side;
    return true;
}

void MainWindow::moveItemByDrop(const QString& draggedId,int row,bool after) {
    notePlaylistActivity();
    catarina::performance::Scope editScope(performanceMonitor_,catarina::performance::Operation::ManualEdit);
    if(!requireAdmin())return;
    std::string dest,anchor;
    InsertSide side=InsertSide::Before;
    if(!resolveDrop(row,after,dest,anchor,side))return;
    const std::string id=toStd(draggedId);
    if(id==anchor)return; // Soltar sobre si proprio nao altera a playlist.
    std::string source;
    for(const auto& b:timeline_.blocks())
        if(std::any_of(b.items.begin(),b.items.end(),
                       [&](const Item& i){return i.id==id;})) {source=b.id;break;}
    if(source.empty())return;
    const auto originalToken=timeline_.contentToken();
    auto staged=timeline_; // rollback integral se o manifesto JSON falhar
    const auto manualBefore=manualBlockIds_;
    const auto revisionBefore=timeline_.revision();
    if(!staged.moveItem(id,dest,anchor,side)) {
        statusLabel_->setText(airMix_->active() ?
            "ARRASTAR PROTEGIDO: somente item NO AR ou historico; "
            "a proxima faixa pode ser movida." :
            "ARRASTAR BLOQUEADO: audio no ar, historico ou destino anterior ao NO AR.");
        return;
    }
    if(staged.revision()==revisionBefore)return; // nao marcar edicao fantasma
    QString notice;
    if(!confirmMusicRules(staged,{id},notice)||timeline_.revision()!=revisionBefore||timeline_.contentToken()!=originalToken){statusLabel_->setText("Movimento cancelado: conflito ou programação atualizada.");return;}
    auto before=std::move(timeline_);
    timeline_=std::move(staged);
    markManualBlock(source);
    markManualBlock(dest); // proteger os DOIS blocos contra reimportacao fantasma
    if(!savePlan(true)) {
        timeline_=std::move(before);
        manualBlockIds_=manualBefore;
        refreshPlaylist();
        QMessageBox::warning(this,"Movimento nao salvo",
            "Nao foi possivel salvar a mudanca. A ordem anterior foi restaurada. \n"
            "Confira a pasta da programacao diaria.");
        return;
    }
    appendOccurrence("ARRASTAR", "Movido item "+draggedId+" de "+toQt(source)+" para "+toQt(dest));
    refreshPlaylist(true);
    statusLabel_->setText(notice.isEmpty()?QString("ITEM MOVIDO E SALVO: blocos protegidos contra sincronizacao externa."):notice);
}

void MainWindow::insertFilesByDrop(const QStringList& paths,int row,bool after) {
    notePlaylistActivity();
    catarina::performance::Scope editScope(performanceMonitor_,catarina::performance::Operation::ManualEdit);
    if(!requireAdmin())return;
    std::string dest,anchor;
    InsertSide side=InsertSide::Before;
    if(!resolveDrop(row,after,dest,anchor,side) || paths.isEmpty())return;
    // Usar codigo individual ja cadastrado quando existir. Sem adivinhar
    // categorias ou criar codigos improvisados para arquivos desconhecidos.
    QString catalogError;
    const bool catalogLoaded=refreshOperationalCatalog(catalogError);
    const auto originalToken=timeline_.contentToken();
    auto staged=timeline_;
    const auto revision=timeline_.revision();
    std::vector<std::string> changed;
    const auto manualBefore=manualBlockIds_;
    const auto hasAllowedExtension=[](const QFileInfo& f){
        const auto suffix=f.suffix().toLower();
        return QStringList{"mp3","wav","flac","ogg","aac","m4a","wma","txt"}.contains(suffix);
    };
    int inserted=0,withoutCode=0;
    auto cursor=anchor;
    auto cursorSide=side;
    for(const auto& path:paths) {
        const QFileInfo file(path);
        if(!file.isFile() || !hasAllowedExtension(file)) {
            statusLabel_->setText("ARRASTAR CANCELADO: arquivo invalido ou formato nao suportado.");
            return;
        }
        const bool isTxt=file.suffix().compare("txt",Qt::CaseInsensitive)==0;
        QString code=isTxt?"TXT":QString();
        auto type=isTxt?ItemType::Txt:ItemType::Other;
        if(!isTxt && catalogLoaded){
            const auto record=operationalAudio(file.absoluteFilePath());
            code=record.code;
            if(record.category=="MUSICA")type=ItemType::Music;
            else if(record.category=="VINHETA")type=ItemType::Vinheta;
            else if(record.category=="COMERCIAL")type=ItemType::Commercial;
            else if(record.category=="TRILHA")type=ItemType::Track;
        }
        if(code.isEmpty() && !isTxt)++withoutCode;
        const std::string uid=toStd(uniqueId());
        Item item{uid,toStd(code),toStd(file.completeBaseName()),
                  toStd(file.absoluteFilePath()),type,0};
        if(!staged.insertItem(dest,std::move(item),cursor,cursorSide)) {
            statusLabel_->setText("ARRASTAR CANCELADO: bloco no ar ou historico protegido. Nada foi inserido.");
            return;
        }
        changed.push_back(uid);
        cursor=uid;
        cursorSide=InsertSide::After;
        ++inserted;
    }
    QString notice;
    if(!confirmMusicRules(staged,changed,notice)||timeline_.revision()!=revision||timeline_.contentToken()!=originalToken){statusLabel_->setText("Inserção cancelada: conflito ou programação atualizada.");return;}
    auto before=std::move(timeline_);
    timeline_=std::move(staged);
    markManualBlock(dest);
    if(!savePlan(true)) {
        timeline_=std::move(before);
        manualBlockIds_=manualBefore;
        refreshPlaylist();
        QMessageBox::warning(this,"Insercao nao salva",
            "Falha ao salvar. Todos os itens arrastados foram retirados da lista.");
        return;
    }
    appendOccurrence("ARRASTAR",QString("Inseridos %1 arquivo(s) no bloco ").arg(inserted)+toQt(dest));
    refreshPlaylist(true);
    statusLabel_->setText(QString("ARRASTAR: %1 item(ns) inseridos e salvos.%2")
       .arg(inserted).arg(withoutCode?QString(" %1 sem codigo do acervo (cadastre a pasta).")
                                            .arg(withoutCode):QString()));
    if(!notice.isEmpty())statusLabel_->setText(notice);
}

void MainWindow::notePlaylistActivity(){
    // Suspend speculative decoding during edits, including when AR is stopped.
    refrainQuietUntil_=QDateTime::currentDateTime().addSecs(30);
    if(refrainAutomatic_&&refrainCancel_)refrainCancel_->store(true);
    if(!playlistIdleTimer_ || !timeline_.current())return;
    if(!playlistEditingHold_){
        playlistEditingHold_=true;
        // Freeze the rolling window at the observed occurrence, not at each new track.
        playlistHeldAirId_=lastObservedAirItemId_;
        if(playlistHeldAirId_.isEmpty())playlistHeldAirId_=toQt(timeline_.current()->id);
    }
    if(const int seconds=QSettings().value("playlist/holdSeconds",120).toInt();seconds>0)playlistIdleTimer_->start(seconds*1000);else playlistIdleTimer_->stop();
}
void MainWindow::clearPlaylistActivity(){
    if(playlistIdleTimer_)playlistIdleTimer_->stop();
    playlistEditingHold_=false;
    playlistHeldAirId_.clear();
}
void MainWindow::centerOnAir() {
    const bool wasHolding=playlistEditingHold_;
    clearPlaylistActivity();
    // T/AGORA sai do modo consulta e retorna ao dia atual, preservando AR.
    if(wasHolding || !playlistFollowOnAir_ || playlistManualMinute_>=0 || !playlistFocusBlockId_.empty() ||
       playlistHistoryItems_!=catarina::kDefaultPlaylistHistoryItems) {
        playlistFollowOnAir_=true;
        playlistManualMinute_=-1;
        playlistFocusBlockId_.clear();
        playlistHistoryItems_=catarina::kDefaultPlaylistHistoryItems;
        playlistAheadHours_=3;
        playlistManualDate_.clear();
        refreshPlaylist();
    }
    const auto current = timeline_.current();
    if (!current || !playlist_) return;
    // Somente rolagem visual. Nao selecionar a linha automaticamente:
    // o operador pode estar editando um item futuro selecionado.
    int onAirRow = -1;
    std::vector<catarina::CentralizarRow> rows;
    rows.reserve(static_cast<std::size_t>(playlist_->rowCount()));
    const QString onAirId = toQt(current->id);
    for (int row = 0; row < playlist_->rowCount(); ++row) {
        const auto* cell = playlist_->item(row, 0);
        const bool isItem = cell && cell->data(Qt::UserRole).toString() == "item";
        rows.push_back({isItem, playlist_->rowHeight(row)});
        if (isItem && cell->data(Qt::UserRole + 2).toString() == onAirId)
            onAirRow = row;
    }
    // Fallback quando o AGORA nao estiver dentro da janela de consulta.
    if(onAirRow<0){
        const auto upcoming=timeline_.upcoming();
        for(int row=0;row<playlist_->rowCount();++row){
            const auto* cell=playlist_->item(row,0);
            if(cell&&upcoming&&cell->data(Qt::UserRole+2).toString()==toQt(upcoming->id)){
                onAirRow=row;break;
            }
            if(cell&&cell->data(Qt::UserRole+6).toString()=="future" && onAirRow<0)
                onAirRow=row;
        }
        if(onAirRow<0)onAirRow=0;
    }
    const int scrollTop = catarina::centralizarScrollTop(
        rows, onAirRow, playlist_->viewport()->height());
    if (scrollTop >= 0) playlist_->verticalScrollBar()->setValue(scrollTop);
}

bool MainWindow::gradeIsStopped() const {
    return !timeline_.hasStarted() && !programmedPause_ && !manuallyPaused_ &&
        !transitioning_ && !fixedWaiting_ && !recoveryReady_ &&
        (!arPlayer_ || arPlayer_->playbackState()==QMediaPlayer::StoppedState) &&
        (!airMix_ || !airMix_->active()) && (!horaMix_ || !horaMix_->active());
}

void MainWindow::openPlaylistHour(){
    const auto now=QDateTime::currentDateTime();
    const auto horizon=now.addSecs(24*3600);
    if(gradeIsStopped() && syncManaged_ &&
       std::none_of(timeline_.blocks().begin(),timeline_.blocks().end(),[&](const auto& b){
           return b.date==toStd(now.date().toString("yyyy-MM-dd"));}))checkExternalTxt();
    QDialog dialog(this);
    dialog.setWindowTitle("IR À HORA — GRADE / MAPA");
    dialog.setMinimumWidth(410);
    auto* layout=new QVBoxLayout(&dialog);
    auto* clock=new QLabel("Agora: "+now.toString("dd/MM/yyyy  HH:mm"),&dialog);
    layout->addWidget(clock);
    auto* form=new QFormLayout;
    auto* date=new QDateEdit(now.date(),&dialog);
    date->setDisplayFormat("dd/MM/yyyy");date->setCalendarPopup(true);
    date->setDateRange(now.date(),horizon.date());
    auto* time=new QTimeEdit(QTime(now.time().hour(),now.time().minute()),&dialog);
    time->setDisplayFormat("HH:mm");
    form->addRow("Data:",date);form->addRow("Horário:",time);
    layout->addLayout(form);
    auto* current=new QPushButton("HORÁRIO ATUAL",&dialog);layout->addWidget(current);
    auto* preview=new QLabel(&dialog);preview->setWordWrap(true);preview->setTextFormat(Qt::PlainText);
    layout->addWidget(preview);
    auto* actions=new QHBoxLayout;
    auto* view=new QPushButton("VISUALIZAR",&dialog);
    auto* start=new QPushButton("INICIAR DAQUI",&dialog);
    auto* cancel=new QPushButton("CANCELAR",&dialog);
    start->setStyleSheet("QPushButton:enabled{background:#17683e;color:white;font-weight:800;}");
    actions->addWidget(view);actions->addWidget(start);actions->addWidget(cancel);layout->addLayout(actions);
    view->setDefault(true);start->setAutoDefault(false);
    QString targetBlock,targetItem;
    const auto update=[&]{
        const auto liveNow=QDateTime::currentDateTime();
        clock->setText("Agora: "+liveNow.toString("dd/MM/yyyy  HH:mm"));
        const auto chosenDate=date->date().toString("yyyy-MM-dd");
        const int minute=time->time().hour()*60+time->time().minute();
        const bool inside=QDateTime(date->date(),time->time())<=horizon;
        const auto id=timeline_.startBlockForTime(toStd(chosenDate),minute);
        targetBlock.clear();targetItem.clear();
        QString desc="Nenhum bloco com itens nesta data.";
        if(id)for(const auto& b:timeline_.blocks())if(b.id==*id && !b.items.empty()){
            targetBlock=toQt(b.id);targetItem=toQt(b.items.front().id);
            desc=QString("Bloco selecionado: %1 — %2 | %3\nPrimeiro item: %4")
                .arg(date->date().toString("dd/MM/yyyy"),QTime(b.minuteOfDay/60,b.minuteOfDay%60).toString("HH:mm"),
                     b.type==catarina::BlockType::Commercial?QString("MAPA"):QString("GRADE"),
                     playlistVisibleTitle(toQt(b.items.front().title)));
            break;
        }
        if(!inside)desc="Horário fora da janela de consulta de 24 horas.";
        else if(!gradeIsStopped())desc+="\nAR em execução ou pausado: somente consulta. Use STOP para iniciar daqui.";
        else if(date->date()!=liveNow.date())desc+="\nOutra data: somente consulta.";
        else if(!CatarinaUsers::mayOperate())desc+="\nOperador sem permissão de reprodução.";
        else if(!targetBlock.isEmpty())desc+="\nInicia agora pelo primeiro item do bloco mostrado. Pode repetir áudios anteriores.";
        preview->setText(desc);
        view->setEnabled(inside && !targetBlock.isEmpty());
        start->setEnabled(inside && !targetBlock.isEmpty() && gradeIsStopped() &&
            CatarinaUsers::mayOperate() && date->date()==liveNow.date() && !unsavedChanges_);
    };
    connect(date,&QDateEdit::dateChanged,&dialog,[&](const QDate&){update();});
    connect(time,&QTimeEdit::timeChanged,&dialog,[&](const QTime&){update();});
    connect(current,&QPushButton::clicked,&dialog,[&]{const auto t=QDateTime::currentDateTime();
        date->setDate(t.date());time->setTime(QTime(t.time().hour(),t.time().minute()));update();});
    QTimer timer(&dialog);connect(&timer,&QTimer::timeout,&dialog,update);timer.start(1000);
    connect(cancel,&QPushButton::clicked,&dialog,&QDialog::reject);
    connect(view,&QPushButton::clicked,&dialog,[&]{update();if(view->isEnabled())dialog.done(1);});
    connect(start,&QPushButton::clicked,&dialog,[&]{update();if(start->isEnabled())dialog.done(2);});
    update();
    const int result=dialog.exec();timer.stop();
    if(result!=1 && result!=2)return;
    const QString chosenDate=date->date().toString("yyyy-MM-dd");
    const int chosenMinute=time->time().hour()*60+time->time().minute();
    if(result==2){
        positionAndPlay(chosenDate,chosenMinute,targetBlock,targetItem);
        return;
    }
    clearPlaylistActivity();
    playlistManualDate_=chosenDate;
    playlistManualMinute_=chosenMinute;
    playlistFocusBlockId_=toStd(targetBlock);
    playlistFollowOnAir_=false;
    playlistHistoryItems_=catarina::kDefaultPlaylistHistoryItems;
    playlistAheadHours_=3;
    refreshPlaylist();
    for(int row=0;row<playlist_->rowCount();++row){
        const auto* cell=playlist_->item(row,0);
        if(cell && cell->data(Qt::UserRole).toString()=="block" &&
           cell->data(Qt::UserRole+1).toString()==targetBlock){
            playlist_->scrollToItem(cell,QAbstractItemView::PositionAtTop);break;
        }
    }
}

void MainWindow::loadMorePlaylistRows(){
    notePlaylistActivity();
    if(playlistAheadHours_>=24)return;
    ++playlistAheadHours_;
    refreshPlaylist();
}

void MainWindow::loadMorePlaylistHistory(){
    notePlaylistActivity();
    if(playlistHistoryItems_>=lastPlaylistVisualTotal_)return;
    playlistHistoryItems_=std::min(lastPlaylistVisualTotal_,playlistHistoryItems_+25);
    refreshPlaylist();
}

bool MainWindow::loadPreparedTxt(const QString& startDate, int days) {
    if(txtManualLoadBusy_)return false;
    QScopedValueRollback<bool> loadGuard(txtManualLoadBusy_,true);
    // O AR pausado tambem esta protegido: "stop" precisa ser explicito.
    auto busy=[this]{
        return timeline_.hasStarted() || programmedPause_ || manuallyPaused_ || transitioning_ ||
               arPlayer_->playbackState()!=QMediaPlayer::StoppedState;
    };
    if(busy()) {
        QMessageBox::warning(this,"AR em execução",
            "Pressione STOP AR antes de carregar outra programação. "
            "Não substituímos o áudio no ar, nem o histórico.");
        return false;
    }
    // Depois da primeira carga do dia, a estrutura jamais pode ser
    // substituida por uma segunda carga completa, mesmo com STOP AR.
    if(!timeline_.blocks().empty()) {
        QMessageBox::warning(this,"Programação diária protegida",
            "Já existe uma programação carregada. A carga completa não pode substituí-la. "
            "Edite os TXT no Bloco de Notas: os itens dos blocos futuros serão sincronizados "
            "automaticamente, preservando os blocos atuais, excluídos e editados no estúdio.");
        return false;
    }
    const QSettings settings;
    catarina::direct::Request request;
    request.ttsAudioFolder=toStd(ttsAudioDir());
    request.gradeFolder=catarinaPathFromQt(settings.value("txt/gradeFolder").toString().trimmed());
    request.mapaFolder=catarinaPathFromQt(settings.value("txt/mapaFolder").toString().trimmed());
    request.catalogFile=catalogDataFile();
    request.foldersFile=registeredFoldersFile();
    request.selectionsFile=fixedSelectionsFile();
    request.fromDate=startDate.toStdString();
    request.days=days;

    auto showProblems=[this](const catarina::direct::Result& result){
        QStringList problems;
        for(const auto& problem:result.prepared.errors)
            problems<<catarinaText(problem);
        QMessageBox::warning(this,"GRADE/MAPA — carga bloqueada",
            "O Catarina NÃO alterou a playlist. Corrija as pendências na conferência:\n\n"+
            problems.join("\n").left(5500));
    };
    // All disk reads and resolution happen outside the GUI thread. STOP and
    // the existing second verification/backup remain mandatory before commit.
    auto prepareAsync=[this,&request]()->std::optional<catarina::direct::Result>{
        QProgressDialog progress("Conferindo programação em segundo plano...","Cancelar",0,0,this);
        progress.setWindowTitle("GRADE / MAPA");progress.setWindowModality(Qt::ApplicationModal);
        progress.setMinimumDuration(0);progress.setAutoClose(false);progress.setAutoReset(false);
        QFutureWatcher<catarina::direct::Result> watcher;
        QObject::connect(&watcher,&QFutureWatcherBase::finished,&progress,&QDialog::accept);
        watcher.setFuture(QtConcurrent::run([request]{return prepareWithSmartMusic(request);}));
        if(!watcher.isFinished())progress.exec();
        if(progress.wasCanceled()||!watcher.isFinished())return std::nullopt;
        try{return watcher.result();}catch(...){return std::nullopt;}
    };
    auto firstResult=prepareAsync();if(!firstResult)return false;
    auto first=std::move(*firstResult);
    if(!first.ready()) {showProblems(first);return false;}
    if(QMessageBox::question(this,"CONFIRMAR — playlist de laboratório",
        QString("Programação conferida: %1 blocos e %2 itens (%3 dia(s) a partir de %4).\n"
                "ÁUDIOS AUSENTES: %5. Esses itens ficam destacados na lista "
                "e serão IGNORADOS no momento de tocar; NÃO haverá substituição automática.\n\n"
                "Esta operação SUBSTITUI a playlist atual SOMENTE NO LABORATÓRIO. "
                "As edições manuais anteriores não serão mescladas. "
                "Um backup da playlist atual será criado.\n\n"
                "O AR está parado. Deseja montar a playlist diretamente, SEM importar JSON?")
                .arg(static_cast<qlonglong>(first.prepared.blockCount))
                .arg(static_cast<qlonglong>(first.prepared.itemCount))
                .arg(days).arg(startDate)
                .arg(static_cast<qlonglong>(first.prepared.missingCount)),
        QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return false;
    if(busy())return false;
    // Ler e validar NOVAMENTE ao confirmar, em caso de modificacao dos arquivos
    // ou dos TXT durante o dialogo. O primeiro preparo jamais escreve no banco.
    auto readyResult=prepareAsync();if(!readyResult)return false;
    auto ready=std::move(*readyResult);
    if(!ready.ready()) {showProblems(ready);return false;}
    if(ready.prepared.blockCount!=first.prepared.blockCount ||
       ready.prepared.itemCount!=first.prepared.itemCount ||
       ready.prepared.missingCount!=first.prepared.missingCount) {
        QMessageBox::warning(this,"Programação alterada",
            "O conteúdo da GRADE/MAPA mudou durante a confirmação. Confira novamente.");
        return false;
    }
    // Identidade, caminho e ordem validos em duas leituras independentes.
    if(!samePlanContent(first.prepared.timeline,ready.prepared.timeline)) {
        QMessageBox::warning(this,"Programação alterada",
            "Os áudios ou a ordem mudaram entre as conferências. Nenhuma alteração foi feita.");
        return false;
    }
    // The nested progress event loop cannot authorize replacing a new timeline.
    if(busy() || !timeline_.blocks().empty())return false;
    // Backup da programacao operacional antes de gravar qualquer playlist.
    if(!flushLegacyMirror())return false;
    const QString current=storagePath();
    QString backup;
    if(QFileInfo::exists(current)) {
        backup=current+".backup-v09-"+
                QDateTime::currentDateTime().toString("yyyyMMdd-hhmmsszzz")+".json";
        if(!QFile::copy(current,backup)) {
            QMessageBox::critical(this,"Backup não realizado",
                "Não foi possível salvar uma cópia da playlist anterior. Carga cancelada.");
            return false;
        }
    } else if(!timeline_.blocks().empty()) {
        QMessageBox::critical(this,"Playlist não persistida",
            "A playlist atual existe na memória, mas não há arquivo salvo para backup. "
            "Carga cancelada para preservar o trabalho.");
        return false;
    }
    // Registrar as escolhas antes de publicar a fila. Se falhar, nao publicar.
    std::string error;
    if(ready.selections.changed() &&
       !ready.selections.save(request.selectionsFile,error)) {
        QMessageBox::critical(this,"Sorteios não persistidos",
            "Não foi possível fixar os sorteios; playlist anterior preservada.\n"+
            catarinaText(error));
        return false;
    }
    if(busy()) {
        QMessageBox::warning(this,"AR foi iniciado",
            "O AR não está parado. A carga foi cancelada antes de substituir a playlist.");
        return false;
    }
    auto previous=std::move(timeline_);
    timeline_=std::move(ready.prepared.timeline);
    const auto oldManual=manualBlockIds_;
    const auto oldSealed=sealedBlockIds_;
    const auto oldBaselines=sourceBaselines_;
    const bool oldManaged=syncManaged_;
    manualBlockIds_.clear();sealedBlockIds_.clear();syncManaged_=true;
    sourceBaselines_.clear();
    for(const auto& block:timeline_.blocks()) {
        auto& dst=sourceBaselines_[block.id];
        for(const auto& item:block.items)
            dst.push_back(catarina::Timeline::sourceSignature(item));
    }
    const auto oldFingerprint=lastSourceFingerprint_;
    lastSourceFingerprint_=sourceFingerprint();
    if(!savePlan()) {
        lastSourceFingerprint_=oldFingerprint;
        timeline_=std::move(previous);
        manualBlockIds_=oldManual;sealedBlockIds_=oldSealed;
        sourceBaselines_=oldBaselines;syncManaged_=oldManaged;
        refreshPlaylist();
        QMessageBox::critical(this,"Falha ao salvar a nova playlist",
            "O salvamento falhou e a programação anterior foi restaurada na memória. "
            "Nenhuma carga foi concluída.");
        return false;
    }
    lastSourceFingerprint_=sourceFingerprint();
    pendingSourceFingerprint_.clear();
    pendingSourceObservations_=0;
    missingItems_.clear();
    refreshPlaylist();
    const QString summary=QString("GRADE/MAPA CARREGADOS: %1 blocos / %2 itens / %3 ÁUDIOS AUSENTES — AR parado.")
        .arg(static_cast<qlonglong>(ready.prepared.blockCount))
        .arg(static_cast<qlonglong>(ready.prepared.itemCount))
        .arg(static_cast<qlonglong>(ready.prepared.missingCount));
    statusLabel_->setText(summary);
    ensureEditableGradeDay(QDate::currentDate());
    QMessageBox::information(this,"Playlist montada com segurança",
        summary+"\n\nO JSON foi salvo automaticamente pelo Catarina; "
        "você NÃO precisou importar um arquivo manualmente.\n\n"
        "O áudio não foi iniciado. Verifique a lista antes de pressionar PLAY."+
        (backup.isEmpty()?QString():"\n\nBackup anterior: "+backup));
    return true;
}

void MainWindow::regenerateFutureDay() {
    if(!requireAdmin())return;
    // A data atual NUNCA pode ser regenerada, mesmo que o AR esteja em STOP.
    const QDate today=QDate::currentDate();
    QStringList days;
    for(int n=1;n<=14;++n)days<<today.addDays(n).toString("yyyy-MM-dd");
    bool picked=false;
    const QString choice=QInputDialog::getItem(this,"Regenerar programação FUTURA",
        "Selecione uma data futura (hoje não pode ser refeito):",
        days,0,false,&picked);
    if(!picked || choice.isEmpty())return;
    const auto initialFingerprint=sourceFingerprint();
    if(initialFingerprint.isEmpty()) {
        QMessageBox::warning(this,"Fonte indisponível","GRADE/MAPA/acervo não estão acessíveis.");return;
    }
    const QSettings settings;
    catarina::direct::Request request;
    request.ttsAudioFolder=toStd(ttsAudioDir());
    request.gradeFolder=catarinaPathFromQt(settings.value("txt/gradeFolder").toString());
    request.mapaFolder=catarinaPathFromQt(settings.value("txt/mapaFolder").toString());
    request.catalogFile=catalogDataFile();
    request.foldersFile=registeredFoldersFile();
    request.selectionsFile=fixedSelectionsFile();
    request.fromDate=choice.toStdString();request.days=1;
    const auto first=prepareWithSmartMusic(request);
    if(!first.ready()) {
        QMessageBox::warning(this,"Regeneração bloqueada",
            "GRADE/MAPA incompletos ou códigos inválidos. Confira os TXT antes de tentar novamente.");
        return;
    }
    const std::string date=toStd(choice);
    std::size_t oldBlocks=0;
    bool manual=false;
    for(const auto& block:timeline_.blocks())if(block.date==date) {
        ++oldBlocks;
        if(manualBlockIds_.contains(toQt(block.id)))manual=true;
    }
    const QString description=QString(
        "REGENERAR %1 — %2 bloco(s) atuais, %3 bloco(s) propostos, %4 áudio(s) ausentes.\n\n"
        "Somente esta data FUTURA será substituída. Hoje, o áudio no ar e outros dias permanecerão intactos.\n"
        "%5\nDeseja confirmar?")
        .arg(choice).arg(static_cast<qulonglong>(oldBlocks))
        .arg(static_cast<qulonglong>(first.prepared.blockCount))
        .arg(static_cast<qulonglong>(first.prepared.missingCount))
        .arg(manual?"ATENÇÃO: esta data tem alterações manuais, que serão desfeitas somente nela.":
                    "Os sorteios fixos existentes serão preservados quando os comandos não mudarem.");
    if(QMessageBox::question(this,"Confirmar dia futuro",description,
        QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
    // Protecao para conversa aberta na passagem da meia-noite.
    if(QDate::currentDate()>=QDate::fromString(choice,"yyyy-MM-dd") ||
       sourceFingerprint()!=initialFingerprint) {
        QMessageBox::warning(this,"Programação alterada","A data ou os TXT mudaram; regeneração cancelada.");return;
    }
    auto second=prepareWithSmartMusic(request);
    if(!second.ready() || !samePlanContent(first.prepared.timeline,second.prepared.timeline) ||
       sourceFingerprint()!=initialFingerprint) {
        QMessageBox::warning(this,"Fontes alteradas","Nova leitura não corresponde à anterior; nenhuma alteração aplicada.");return;
    }
    auto candidate=timeline_;
    std::string error;
    if(!candidate.replaceFutureDay(date,QDate::currentDate().toString("yyyy-MM-dd").toStdString(),
                                   second.prepared.timeline.blocks(),{},true,error)) {
        QMessageBox::warning(this,"Proteção da playlist",catarinaText(error));return;
    }
    // Antes de qualquer publicacao, preservar a playlist antiga no disco.
    if(!flushLegacyMirror())return;
    const QString operational=storagePath();
    const QString backup=operational+".antes-regeneracao-"+
        choice+"-"+QDateTime::currentDateTime().toString("yyyyMMdd-hhmmsszzz")+".json";
    if(QFileInfo::exists(operational) && !QFile::copy(operational,backup)) {
        QMessageBox::critical(this,"Backup falhou","Nenhum bloco foi alterado.");return;
    }
    if(second.selections.changed() && !second.selections.save(request.selectionsFile,error)) {
        QMessageBox::critical(this,"Sorteios não persistidos",catarinaText(error));return;
    }
    auto old=timeline_;
    auto oldManual=manualBlockIds_, oldSealed=sealedBlockIds_;
    timeline_=std::move(candidate);
    // Regeracao EXPLICITA pode desconsiderar edicoes antigas SOMENTE na data escolhida.
    for(const auto& block:old.blocks())if(block.date==date) {
        manualBlockIds_.remove(toQt(block.id)); sealedBlockIds_.remove(toQt(block.id));
    }
    if(!savePlan()) {
        timeline_=std::move(old);manualBlockIds_=oldManual;sealedBlockIds_=oldSealed;
        QMessageBox::critical(this,"Falha de escrita","A operação não foi aplicada na memória. Consulte o backup.");return;
    }
    refreshPlaylist();refreshNowPlaying();
    statusLabel_->setText("DIA FUTURO REGERADO: "+choice+" (sem alterar o dia atual).");
}

void MainWindow::tryPrepareInitialDay(const QByteArray& stableFingerprint) {
    // Primeira abertura: usar modelos TXT somente quando NAO existe nenhuma
    // programacao operacional no disco; erro antigo nunca sera sobrescrito.
    if(!timeline_.blocks().empty() || QFileInfo::exists(storagePath()) ||
       timeline_.hasStarted() || unsavedChanges_ || stableFingerprint.isEmpty())return;
    QSettings settings;
    catarina::direct::Request request;
    request.ttsAudioFolder=toStd(ttsAudioDir());
    request.gradeFolder=catarinaPathFromQt(settings.value("txt/gradeFolder").toString().trimmed());
    request.mapaFolder=catarinaPathFromQt(settings.value("txt/mapaFolder").toString().trimmed());
    request.catalogFile=catalogDataFile();request.foldersFile=registeredFoldersFile();
    request.selectionsFile=fixedSelectionsFile();
    request.fromDate=QDate::currentDate().toString("yyyy-MM-dd").toStdString();
    request.days=3;
    auto prepared=prepareWithSmartMusic(request);
    if(!prepared.ready() || sourceFingerprint()!=stableFingerprint)return;
    std::string error;
    if(prepared.selections.changed() &&
       !prepared.selections.save(request.selectionsFile,error))return;
    // Salva a primeira fotografia diaria antes de permitir PLAY.
    auto old=timeline_;
    const auto oldBaselines=sourceBaselines_;
    timeline_=std::move(prepared.prepared.timeline);
    sourceBaselines_.clear();
    for(const auto& block:timeline_.blocks()) {
        auto& dst=sourceBaselines_[block.id];
        for(const auto& item:block.items)
            dst.push_back(catarina::Timeline::sourceSignature(item));
    }
    syncManaged_=true;
    lastSourceFingerprint_=sourceFingerprint();
    if(!savePlan()) {
        timeline_=std::move(old);sourceBaselines_=oldBaselines;syncManaged_=false;
        return;
    }
    refreshPlaylist(); refreshNowPlaying();
    ensureEditableGradeDay(QDate::currentDate());
    statusLabel_->setText("PROGRAMAÇÃO DIÁRIA PREPARADA AUTOMATICAMENTE — 3 dias. AR parado.");
}

void MainWindow::importPlan() {
    if(!requireAdmin())return;
    if(airMix_->active()){
        QMessageBox::warning(this,"Programacao em execucao",
            "Nao e permitido substituir a grade inteira durante a reproducao. "
            "Use STOP AR antes de importar um novo plano.");return;
    }
    if(!timeline_.blocks().empty()) {
        QMessageBox::warning(this,"Importação bloqueada",
            "A programação já foi carregada. Importar outro JSON poderia apagar "
            "itens e alterações operacionais. A importação é permitida apenas "
            "em um laboratório vazio.");
        return;
    }
    if (timeline_.hasStarted()) {
        QMessageBox::warning(this,"Importar","Pare o AR antes de importar outra grade.");
        return;
    }
    const auto file=QFileDialog::getOpenFileName(this,"Importar grade JSON de laboratório",QDir::homePath(),
                                                  "Programação JSON (*.json)");
    if (file.isEmpty()) return;
    if (QMessageBox::question(this,"Substituir grade de laboratório",
        "Importar vai substituir somente a grade deste laboratório. Continuar?") != QMessageBox::Yes) return;
    // O JSON de laboratorio existente nunca e descartado sem uma copia
    // preservada. O horario no nome nao influencia o relogio de reproducao.
    if(!flushLegacyMirror())return;
    const QString original=storagePath();
    if(QFileInfo::exists(original)) {
        const QString backup=original+".backup-v07-"+
            QDateTime::currentDateTime().toString("yyyyMMdd-hhmmsszzz")+".json";
        if(!QFile::copy(original,backup)) {
            QMessageBox::critical(this,"Importação bloqueada",
                "Não foi possível criar o backup da programação anterior. Nenhuma alteração foi feita.");
            return;
        }
    }
    // readPlan valida todas as linhas e IDs antes de substituir a memoria.
    if (!readPlan(file)) return;
    savePlan();
    refreshPlaylist();
    statusLabel_->setText("Grade importada e validada: " + file);
}

// R19: sorteio PONTUAL da pasta arrastada. Nao reprograma GRADE nem
// altera o sorteio diario que pertence ao Catarina Maker.
QString MainWindow::chooseLibraryFolderAudio(const QString& folder) {
    const QDir dir(folder);
    if(!dir.exists()){
        statusLabel_->setText("PASTA INDISPONÍVEL: "+folder);return {};
    }
    const QFileInfoList candidates=catarina::libraryui::folderAudioFiles(folder);
    if(candidates.empty()){
        statusLabel_->setText("PASTA SEM ÁUDIOS/TXT: "+folder);return {};
    }
    const auto key=QString::fromLatin1(QCryptographicHash::hash(
        QFileInfo(folder).absoluteFilePath().toUtf8(),QCryptographicHash::Sha256).toHex());
    QSettings settings;
    QStringList recent=settings.value("biblioteca/sorteios/"+key).toStringList();
    std::vector<std::string> scheduled;
    scheduled.reserve(totalItems());
    for(const auto& block:timeline_.blocks())for(const auto& item:block.items){
        if(item.path.empty())continue;
        scheduled.push_back(QFileInfo(toQt(item.path)).absoluteFilePath().toLower().toStdString());
    }
    std::vector<std::string> names;
    names.reserve(static_cast<std::size_t>(candidates.size()));
    for(const auto& item:candidates)names.push_back(item.absoluteFilePath().toLower().toStdString());
    std::vector<std::string> history;
    history.reserve(static_cast<std::size_t>(recent.size()));
    for(const auto& path:recent)history.push_back(path.toLower().toStdString());
    const auto allowed=catarina::library::eligible(names,history,scheduled);
    if(allowed.empty()){
        // Não bloquear pastas com poucas músicas por causa do histórico de sorteios.
        // Primeiro relaxar histórico, preservando a restrição dos itens na GRADE.
        const auto fallback=catarina::library::eligible(names,{},scheduled);
        if(fallback.empty()){
            // Biblioteca operacional: quando toda a pasta já apareceu na GRADE,
            // permitir novo sorteio manual e fixá-lo como arquivo concreto.
            QVector<QString> every;
            for(const auto& f:candidates)every.append(f.absoluteFilePath());
            const QString result=every.at(QRandomGenerator::global()->bounded(every.size()));
            recent.removeAll(result);recent.prepend(result);
            while(recent.size()>15)recent.removeLast();
            settings.setValue("biblioteca/sorteios/"+key,recent);
            return result;
        }
        QVector<QString> fallbackPool;
        for(const auto index:fallback)fallbackPool.append(candidates.at(static_cast<int>(index)).absoluteFilePath());
        const QString result=fallbackPool.at(QRandomGenerator::global()->bounded(fallbackPool.size()));
        recent.removeAll(result);recent.prepend(result);
        while(recent.size()>15)recent.removeLast();
        settings.setValue("biblioteca/sorteios/"+key,recent);
        return result;
    }
    QVector<QString> pool;
    for(const auto index:allowed)pool.append(candidates.at(static_cast<int>(index)).absoluteFilePath());
    const QString choice=pool.at(QRandomGenerator::global()->bounded(pool.size()));
    recent.removeAll(choice);
    recent.prepend(choice);
    while(recent.size()>15)recent.removeLast();
    settings.setValue("biblioteca/sorteios/"+key,recent);
    return choice;
}

bool MainWindow::previewOutputReady(bool alert) {
    if(!CatarinaUsers::mayPreview()){
        if(alert)QMessageBox::information(this,"PRÉ-ESCUTA BLOQUEADA",
            "Este perfil de operador não possui permissão para pré-escutar. Confira Usuários e Permissões.");
        return false;
    }
    const auto pre=preOutput_->device();
    const auto ar=arOutput_->device();
    if(pre.isNull() || (!ar.isNull() && pre.id()==ar.id())){
        if(alert)QMessageBox::warning(this,"PRÉ-ESCUTA PROTEGIDA",
            "Selecione uma placa de PRÉ-ESCUTA diferente da saída AR.\n"
            "O Catarina nunca envia prévias ao transmissor.");
        return false;
    }
    if(preOutput_->isMuted()||preVolume_->value()<=0){
        if(alert)QMessageBox::information(this,"PRÉ-ESCUTA SEM VOLUME",
            "Desative MUTE e aumente o volume do canal PRÉ-ESCUTA no mixer.");
        return false;
    }
    return true;
}

bool MainWindow::isLibraryPreviewActive(const QString& file) const {
    if(!prePlayer_||file.isEmpty()||previewOriginalFile()!=file)return false;
    const auto status=prePlayer_->mediaStatus();
    if(status==QMediaPlayer::EndOfMedia||status==QMediaPlayer::InvalidMedia||status==QMediaPlayer::NoMedia)return false;
    return prePlayer_->playbackState()!=QMediaPlayer::StoppedState ||
        status==QMediaPlayer::LoadingMedia || pendingRefrainMs_>=0 || !previewVoiceId_.isEmpty();
}

void MainWindow::toggleLibraryPreview(const QString& file){
    if(isLibraryPreviewActive(file)){stopLibraryPreview();statusLabel_->setText("PRÉ-ESCUTA PARADA");}
    else previewLibraryAudio(file);
}

QString MainWindow::refrainKey(const QString& file){
    if(file.isEmpty()||!QFileInfo(file).isFile())return {};
    // Manter a chave antiga, sem perder os pontos já gravados.
    return "biblioteca/refrains/"+QString::fromLatin1(
        QCryptographicHash::hash(QUrl::fromLocalFile(file).toLocalFile().toUtf8(),QCryptographicHash::Sha1).toHex());
}

bool MainWindow::isRefrainMusic(const QString& file){
    QString error;return !file.isEmpty()&&QFileInfo(file).isFile()&&refreshOperationalCatalog(error)&&operationalAudio(file).category=="MUSICA";
}
void MainWindow::rememberRefrainAnalysis(const QString& file,const catarina::refrain::Result& r){
    if(r.signature.isEmpty()||catarina::refrain::stamp(file)!=r.signature)return;
    if(!r.complete){if(r.error!="Cancelado.")refrainFailed_.insert(r.signature);return;}
    const auto k=refrainKey(file);if(k.isEmpty())return;QSettings s;
    // Automatic results are separate from the operator's manual markers.
    s.setValue(k+"_auto_in",qint64(r.range?r.range->startMs:-1));s.setValue(k+"_auto_out",qint64(r.range?r.range->endMs:-1));
    s.setValue(k+"_auto_stamp",r.signature);
}
void MainWindow::startRefrainJob(const QString& file,std::optional<catarina::RefrainRange> range,std::function<void(catarina::refrain::Result)> done){
    if(!refrainPool_||refrainBusy_)return;
    refrainBusy_=true;refrainCancel_=std::make_shared<std::atomic_bool>(false);
    const auto cancel=refrainCancel_;const int seconds=QSettings().value("biblioteca/refrainDurationSeconds",15).toInt();
    const auto folder=QDir(QFileInfo(storagePath()).absolutePath()).filePath("Refroes");
    const auto requestedSignature=catarina::refrain::stamp(file);
    auto* watcher=new QFutureWatcher<catarina::refrain::Result>(this);
    connect(watcher,&QFutureWatcherBase::finished,this,[this,watcher,done=std::move(done)]{
        refrainBusy_=false;refrainAutomatic_=false;refrainCancel_.reset();catarina::refrain::Result result;
        try{result=watcher->result();}catch(...){result.error="Falha inesperada na análise.";}
        watcher->deleteLater();if(done)done(std::move(result));
        if(!refrainBusy_&&pendingRefrainJob_){auto next=std::move(pendingRefrainJob_);pendingRefrainJob_={};next();}
    });
    watcher->setFuture(QtConcurrent::run(refrainPool_,[file,seconds,range,folder,cancel,requestedSignature]{return catarina::refrain::decode(file,seconds,range,folder,cancel,requestedSignature);}));
}
void MainWindow::scanRefrains(){
    if(refrainBusy_||refrainInsertInProgress_||pendingRefrainJob_||QDateTime::currentDateTime()<refrainQuietUntil_||QApplication::activeModalWidget()||QApplication::activePopupWidget()||transitioning_||playlistEditingHold_)return;
    QSettings s;if(!s.value("biblioteca/refrainAuto",true).toBool())return;
    QString error;if(!refreshOperationalCatalog(error)||operationalCatalogEntries_.isEmpty())return;
    // New entries appended by the catalog scanner get priority over the older backlog.
    if(refrainCatalogSize_>=0&&operationalCatalogEntries_.size()>refrainCatalogSize_)refrainScanIndex_=refrainCatalogSize_;
    refrainCatalogSize_=int(operationalCatalogEntries_.size());
    // Round-robin in small batches, one low-priority job at a time.
    for(int i=0;i<32&&i<operationalCatalogEntries_.size();++i){
        if(refrainScanIndex_>=operationalCatalogEntries_.size())refrainScanIndex_=0;
        const auto& record=operationalCatalogEntries_.at(refrainScanIndex_++);if(record.category!="MUSICA")continue;
        const auto file=record.path;const auto sig=catarina::refrain::stamp(file);if(sig.isEmpty()||refrainFailed_.contains(sig))continue;
        const auto k=refrainKey(file);if(k.isEmpty()||s.value(k+"_disabled",false).toBool()||s.value(k+"_auto_stamp").toString()==sig)continue;
        startRefrainJob(file,std::nullopt,[this,file](auto r){rememberRefrainAnalysis(file,r);});refrainAutomatic_=refrainBusy_;break;
    }
}
void MainWindow::requestRefrainInsert(const QString& file){
    if(!requireAdmin())return;
    if(refrainInsertInProgress_){statusLabel_->setText("REFRÃO+: já existe uma inserção em processamento.");return;}
    if(!isRefrainMusic(file)){statusLabel_->setText("REFRÃO+: selecione uma música cadastrada no Acervo.");return;}
    std::string dest,anchor;InsertSide side=InsertSide::Before;
    if(!resolveDrop(playlist_->currentRow(),false,dest,anchor,side)){statusLabel_->setText("REFRÃO+: selecione o ponto de inserção da GRADE.");return;}
    const auto block=std::find_if(timeline_.blocks().begin(),timeline_.blocks().end(),[&](const Block& b){return b.id==dest;});
    if(block==timeline_.blocks().end()||block->type!=BlockType::Musical){statusLabel_->setText("REFRÃO+: selecione um bloco musical da GRADE, não o MAPA.");return;}
    refrainInsertInProgress_=true;
    notePlaylistActivity();
    insertRefrainAt(file,dest,anchor,side);
}
void MainWindow::insertRefrainAt(const QString& file,const std::string& block,const std::string& anchor,InsertSide side){
    if(!CatarinaUsers::isAdmin()||!isRefrainMusic(file)){refrainInsertInProgress_=false;return;}
    const auto range=catarina::refrain::saved(file);
    const auto folder=QDir(QFileInfo(storagePath()).absolutePath()).filePath("Refroes");
    const auto cached=range?catarina::refrain::cachedResult(file,*range,folder):std::optional<catarina::refrain::Result>{};
    if(refrainBusy_&&!cached){
        if(refrainAutomatic_&&refrainCancel_)refrainCancel_->store(true);
        pendingRefrainJob_=[this,file,block,anchor,side]{insertRefrainAt(file,block,anchor,side);};
        statusLabel_->setText("REFRÃO+: prioridade à solicitação; destino preservado.");return;
    }
    if(!range){
        if(QSettings().value(refrainKey(file)+"_disabled",false).toBool()){refrainInsertInProgress_=false;statusLabel_->setText("REFRÃO+: marcação desativada. Defina o trecho no editor.");return;}
        statusLabel_->setText("REFRÃO+: preparando sugestão e áudio...");
        startRefrainJob(file,std::nullopt,[this,file,block,anchor,side](auto r){rememberRefrainAnalysis(file,r);if(catarina::refrain::saved(file))insertRefrainAt(file,block,anchor,side);else {refrainInsertInProgress_=false;statusLabel_->setText("REFRÃO+: não foi possível detectar o trecho. Marque manualmente.");}});return;
    }
    statusLabel_->setText("REFRÃO+: preparando arquivo de áudio...");
    auto finish=[this,file,block,anchor,side](catarina::refrain::Result r){
        refrainInsertInProgress_=false;
        if(!r.complete||r.clip.isEmpty()){statusLabel_->setText("REFRÃO+: "+r.error);return;}
        if(!CatarinaUsers::isAdmin()||!isRefrainMusic(file)||catarina::refrain::stamp(file)!=r.signature){statusLabel_->setText("REFRÃO+: arquivo ou permissão alterados; inserção cancelada.");return;}
        const auto dest=std::find_if(timeline_.blocks().begin(),timeline_.blocks().end(),[&](const Block& b){return b.id==block;});
        if(dest==timeline_.blocks().end()||dest->type!=BlockType::Musical||dest->date<toStd(QDate::currentDate().toString("yyyy-MM-dd"))||(anchor.empty()&&!dest->items.empty())){statusLabel_->setText("REFRÃO+: destino mudou; selecione novamente.");return;}
        auto staged=timeline_;const auto id=toStd(uniqueId());
        Item item{id,"REFRAO",toStd(QString("REFRÃO - ")+QFileInfo(file).completeBaseName()),toStd(r.clip),ItemType::Other,int((r.clipMs+999)/1000)};
        if(!staged.insertItem(block,std::move(item),anchor,side)){statusLabel_->setText("REFRÃO+: destino no AR, protegido ou alterado. Nada inserido.");return;}
        const auto manualBefore=manualBlockIds_;auto before=std::move(timeline_);timeline_=std::move(staged);markManualBlock(block);
        if(!savePlan(true)){timeline_=std::move(before);manualBlockIds_=manualBefore;refreshPlaylist();statusLabel_->setText("REFRÃO+: falha ao salvar. GRADE anterior preservada.");return;}
        notePlaylistActivity();appendOccurrence("REFRAO",QString("Inserido %1 ms: ").arg(r.clipMs)+QFileInfo(file).fileName());refreshPlaylist(true);statusLabel_->setText("REFRÃO INSERIDO NA GRADE: "+QFileInfo(file).completeBaseName());
    };
    if(cached){finish(*cached);return;}
    startRefrainJob(file,range,std::move(finish));
}

void MainWindow::previewRefrain(const QString& selected){
    const QString file=selected.isEmpty()&&prePlayer_->source().isLocalFile()?previewOriginalFile():selected;
    if(!previewOutputReady())return;
    const auto key=refrainKey(file);
    if(key.isEmpty()||QFileInfo(file).suffix().compare("txt",Qt::CaseInsensitive)==0){
        statusLabel_->setText("REFRÃO: selecione um áudio local.");return;
    }
    if(!isRefrainMusic(file)){statusLabel_->setText("REFRÃO: recurso reservado a músicas cadastradas.");return;}
    if(isLibraryPreviewActive(file)&&(activeRefrainEndMs_>=0||pendingRefrainMs_>=0)){stopLibraryPreview();return;}
    const auto range=catarina::refrain::saved(file);
    if(!range){
        if(QSettings().value(key+"_disabled",false).toBool()){statusLabel_->setText("REFRÃO desativado neste áudio. Marque manualmente no editor.");return;}
        if(refrainBusy_){statusLabel_->setText("REFRÃO em análise. Tente novamente quando finalizar.");return;}
        statusLabel_->setText("REFRÃO: analisando música; clique novamente para ouvir a sugestão.");
        startRefrainJob(file,std::nullopt,[this,file](auto r){rememberRefrainAnalysis(file,r);statusLabel_->setText(r.range?"REFRÃO sugerido. Clique para ouvir.":"REFRÃO: sem sugestão válida. Marque manualmente.");});return;
    }
    stopLibraryPreview();
    previewVolumePercent_=catarina::processing::profile(file,QSettings()).bypass?100:catarina::fileprefs::volumePercent(file);preOutput_->setVolume(catarina::filevolume::output(preVolume_->value()/100.0,previewVolumePercent_));
    pendingRefrainMs_=range->startMs;
    pendingRefrainEndMs_=range->endMs;
    const auto token=previewVoiceToken_;
    prePlayer_->setSource(QUrl::fromLocalFile(file));
    startPendingRefrain();
    QTimer::singleShot(8000,this,[this,token]{
        if(token==previewVoiceToken_&&pendingRefrainMs_>=0){
            stopLibraryPreview();statusLabel_->setText("REFRÃO: não foi possível preparar o ponto salvo.");
        }
    });
}

void MainWindow::startPendingRefrain(){
    if(pendingRefrainMs_<0||!prePlayer_->isSeekable()||prePlayer_->duration()<=0)return;
    const auto status=prePlayer_->mediaStatus();
    if(status!=QMediaPlayer::LoadedMedia&&status!=QMediaPlayer::BufferedMedia)return;
    const auto range=catarina::resolveRefrainRange(pendingRefrainMs_,pendingRefrainEndMs_,prePlayer_->duration(),
        QSettings().value("biblioteca/refrainDurationSeconds",15).toInt());
    pendingRefrainMs_=-1;pendingRefrainEndMs_=-1;
    if(!range||!previewOutputReady(false)){
        stopLibraryPreview();statusLabel_->setText("REFRÃO: trecho inválido ou saída PRÉ indisponível.");return;
    }
    prePlayer_->setPosition(range->startMs);
    activeRefrainEndMs_=range->endMs;
    prePlayer_->play();
    statusLabel_->setText("PRÉ-ESCUTA — REFRÃO: "+QFileInfo(prePlayer_->source().toLocalFile()).fileName());
}

void MainWindow::previewLibraryAudio(const QString& file) {
    if(!previewOutputReady())return;
    if(file.isEmpty()||!QFileInfo(file).isFile()||!QFileInfo(file).isReadable()){
        QMessageBox::warning(this,"PRÉ-ESCUTA","Arquivo não encontrado ou sem permissão de leitura:\n"+file);
        return;
    }
    if(QFileInfo(file).suffix().compare("txt",Qt::CaseInsensitive)==0){
        if(!CatarinaUsers::mayRead())return;
        stopLibraryPreview();
        showLeituraMiniPlaylist(this,preOutput_->device(),preVolume_->value()/100.0,true,file);
        return;
    }
    stopLibraryPreview();
    previewOriginal_=file;
    const auto processed=catarina::processing::select(file,catarina::stampaudio::playbackFile(file));
    previewVolumePercent_=processed.volume;preOutput_->setVolume(catarina::filevolume::output(preVolume_->value()/100.0,previewVolumePercent_));
    prePlayer_->setSource(QUrl::fromLocalFile(processed.path));
    prePlayer_->play();
    statusLabel_->setText(QString(processed.processed?"PRÉ-ESCUTA (PROCESSADO): ":"PRÉ-ESCUTA (ORIGINAL): ")+QFileInfo(file).fileName());
}

// R21Z17: ouvimos a MESMA locução que está na GRADE, com BG do programa
// quando cadastrado. Este player usa exclusivamente a placa de PRÉ, jamais AR.
void MainWindow::previewVoiceWithProgramBg(const QString& file,const std::string& itemId,
                                          const catarina::radio::Program& program){
    if(!previewOutputReady())return;
    stopLibraryPreview();
    previewOriginal_=file;
    const auto processed=catarina::processing::select(file,file);
    previewVolumePercent_=processed.volume;preOutput_->setVolume(catarina::filevolume::output(preVolume_->value()/100.0,previewVolumePercent_));
    prePlayer_->setSource(QUrl::fromLocalFile(processed.path));
    const QString id="PRE_GRADE|"+toQt(itemId);
    if(!previewBackground_->startIntro(id,program,file,preOutput_->device())){
        prePlayer_->play(); // ausência ou falha do BG nunca impede a voz
        statusLabel_->setText("PRÉ-ESCUTA (VOZ SEM BG): "+QFileInfo(file).fileName());
        return;
    }
    previewVoiceId_=id;
    const auto token=previewVoiceToken_;
    previewBackground_->setMaster(preVolume_->value()/100.0,preOutput_->isMuted());
    statusLabel_->setText("PRÉ-ESCUTA (VOZ + BG): "+QFileInfo(file).fileName());
    QTimer::singleShot(std::max(0,program.introMs),this,[this,token,id,source=processed.path]{
        if(token!=previewVoiceToken_ || id!=previewVoiceId_ ||
           prePlayer_->source()!=QUrl::fromLocalFile(source))return;
        if(!previewOutputReady(false)){
            stopLibraryPreview();
            statusLabel_->setText("PRÉ-ESCUTA CANCELADA: confira a placa e o volume do canal PRÉ.");
            return;
        }
        previewBackground_->startVoice(id);
        prePlayer_->play();
    });
}

void MainWindow::dropLibraryCommand(const QString& requestedName,int row,bool after) {
    notePlaylistActivity();
    if(!requireAdmin())return;
    // Fixar destino antes do dialogo modal; a GRADE pode atualizar enquanto escolhe a voz.
    std::string blockId,anchor;
    InsertSide side=InsertSide::Before;
    if(!resolveDrop(row,after,blockId,anchor,side))return;
    QString name=requestedName.trimmed();
    if(name=="STREAMING"||name.startsWith("STREAMING:")){
        const QSettings settings;
        const auto url=name=="STREAMING"?settings.value("streaming/url").toString():name.mid(10);
        if(url.isEmpty()||!catarina::streamsources::urls(settings).contains(url)){
            statusLabel_->setText("STREAMING: configure uma fonte no Acervo antes de programar.");return;}
        Item command{toStd(uniqueId()),"@STREAMING",toStd(catarina::streamsources::name(settings,url)),toStd(url),ItemType::Other,catarina::streamsources::minutes(settings,url)*60};
        if(!catarina::streaming::valid(command)){statusLabel_->setText("STREAMING: fonte cadastrada inválida; revise no Acervo.");return;}
        const auto previous=timeline_;const auto oldManual=manualBlockIds_;
        if(!timeline_.insertItem(blockId,command,anchor,side)){
            statusLabel_->setText("STREAMING: destino protegido ou alterado.");return;}
        markManualBlock(blockId);
        if(!savePlan()){timeline_=previous;manualBlockIds_=oldManual;refreshPlaylist();
            statusLabel_->setText("STREAMING: falha ao salvar; alteração desfeita.");return;}
        refreshPlaylist();statusLabel_->setText("STREAMING salvo: "+toQt(command.title));return;
    }
    name=name.toUpper();
    bool clock=name=="HORA_CERTA";
    if(!clock && name!="PAUSA"){
        catarina::catalog::FolderRegistry registry;
        std::string error;
        if(!registry.load(registeredFoldersFile(),error) ||
           !catarina::hora_certa::isCommand(toStd(name),registry)){statusLabel_->setText("HORA CERTA ERRO: comando nao cadastrado: "+name);return;}
        clock=true;
    }
    // R21D: a PAUSA e um item da timeline, nao da categoria MUSICAL.
    // Ela pode ser colocada ANTES/DEPOIS de qualquer item ou no cabecalho
    // de qualquer bloco, incluindo os COMERCIAIS do MAPA.
    // A Timeline ja protege o NO AR/historico, e operationalWindow
    // impede pre-carregar audios alem da PAUSA.
    const auto block=std::find_if(timeline_.blocks().begin(),timeline_.blocks().end(),
        [&](const Block& b){return b.id==blockId;});
    if(block==timeline_.blocks().end() ||
       (block->type!=BlockType::Musical && block->type!=BlockType::Commercial)){
        statusLabel_->setText("COMANDO: bloco de destino nao encontrado.");return;
    }
    // O insertItem publica nova fotografia da timeline: nunca usar iterator antigo.
    const bool commercialBlock=block->type==BlockType::Commercial;
    const auto previous=timeline_;
    const auto previousManual=manualBlockIds_;
    const QString caption=name=="HORA_CERTA"?"HORA CERTA (VOZ AUTOMATICA)":("HORA CERTA - "+name);
    Item command{toStd(uniqueId()),clock?toStd(name):std::string{},
                 clock?toStd(caption):"PAUSA PROGRAMADA",{},
                 clock?ItemType::Other:ItemType::Pause,0};
    if(!timeline_.insertItem(blockId,std::move(command),anchor,side)){
        statusLabel_->setText("COMANDO: item NO AR/histórico protegido.");return;
    }
    markManualBlock(blockId);
    if(!savePlan()){
        timeline_=previous;manualBlockIds_=previousManual;
        statusLabel_->setText("COMANDO CANCELADO: nao foi possivel salvar a GRADE/MAPA.");
        refreshPlaylist();
        return;
    }
    appendOccurrence(clock?"HORA_CERTA_INSERIDA":"PAUSA_INSERIDA",
        (clock?name:"PAUSA")+" no bloco "+toQt(blockId)+
        (commercialBlock?" (MAPA)":" (GRADE)"));
    refreshPlaylist();
    statusLabel_->setText(QString(clock ? "HORA CERTA SALVA: " : "PAUSA SALVA: ")+
        QStringLiteral("posicao mantida no bloco ")+toQt(blockId)+
        (commercialBlock ? QStringLiteral(" (MAPA).") : QStringLiteral(" (GRADE).")));
}

bool MainWindow::configureStreaming(catarina::Item* item,const QString& initialUrl){
    if(!requireAdmin())return false;
    QSettings settings;
    QDialog dlg(this);dlg.setWindowTitle("Streaming — retransmissão externa | FX AO VIVO");dlg.resize(660,550);
    auto* layout=new QVBoxLayout(&dlg);auto* form=new QFormLayout;
    auto* sources=new QComboBox(&dlg);sources->addItem("Nova fonte / editar URL",QString());
    auto savedUrls=catarina::streamsources::urls(settings);
    for(const auto& u:savedUrls)sources->addItem(catarina::streamsources::name(settings,u),u);
    auto* name=new QLineEdit(settings.value("streaming/nome","A Voz do Brasil").toString(),&dlg);
    auto* url=new QLineEdit(settings.value("streaming/url").toString(),&dlg);url->setPlaceholderText("https://... (URL direta de áudio)");
    auto* minutes=new QSpinBox(&dlg);minutes->setRange(1,1440);minutes->setSuffix(" min");minutes->setValue(settings.value("streaming/minutos",60).toInt());
    if(!initialUrl.isEmpty()&&savedUrls.contains(initialUrl)){url->setText(initialUrl);name->setText(catarina::streamsources::name(settings,initialUrl));minutes->setValue(catarina::streamsources::minutes(settings,initialUrl));}
    if(item&&catarina::streaming::valid(*item)){name->setText(toQt(item->title));url->setText(toQt(item->path));minutes->setValue(std::max(1,item->durationSeconds/60));}
    auto* enabled=new QCheckBox("Ativar processamento digital em tempo real",&dlg);
    auto* automatic=new QCheckBox("Controle automático de intensidade (AGC)",&dlg);
    auto* compress=new QCheckBox("Compressor de voz",&dlg);
    auto* style=new QComboBox(&dlg);style->addItems({"Natural","Jornalismo","Rádio Comercial","TTS Potente"});
    auto* target=new QSpinBox(&dlg);target->setRange(-23,-8);target->setSuffix(" LUFS aprox.");
    auto* gain=new QDoubleSpinBox(&dlg);gain->setRange(-20,20);gain->setDecimals(1);gain->setSingleStep(1);gain->setSuffix(" dB");
    auto* retries=new QSpinBox(&dlg);retries->setRange(0,5);
    auto* silence=new QSpinBox(&dlg);silence->setRange(0,120);silence->setSuffix(" s");silence->setSpecialValueText("Desativado");
    form->addRow("Fontes cadastradas",sources);form->addRow("Nome",name);form->addRow("URL",url);form->addRow("Duração",minutes);form->addRow(enabled);form->addRow(automatic);form->addRow(compress);form->addRow("Perfil",style);form->addRow("Referência sonora",target);form->addRow("Ganho adicional / manual",gain);form->addRow("Reconexões",retries);form->addRow("Silêncio máximo (FX)",silence);layout->addLayout(form);
    auto readProfile=[&]{catarina::livefx::Profile p;p.enabled=enabled->isChecked();p.automatic=automatic->isChecked();p.compress=compress->isChecked();p.style=style->currentIndex();p.target=target->value();p.gain=gain->value();p.retries=retries->value();p.silenceSeconds=silence->value();return p;};
    auto setProfile=[&](const QString& u){const auto p=catarina::livestream::load(u,settings);enabled->setChecked(p.enabled);automatic->setChecked(p.automatic);compress->setChecked(p.compress);style->setCurrentIndex(p.style);target->setValue(p.target);gain->setValue(p.gain);retries->setValue(p.retries);silence->setValue(p.silenceSeconds);};
    QString loadedUrl=url->text().trimmed();sources->setCurrentIndex(qMax(0,sources->findData(loadedUrl)));setProfile(loadedUrl);
    auto* savedNote=new QLabel("Salve uma vez e arraste a fonte pelo nome no Acervo. Para repetir nos dias desejados, programe no modelo semanal. Alterar a URL cria outra fonte; as ocorrências antigas conservam URL e duração.",&dlg);savedNote->setWordWrap(true);layout->addWidget(savedNote);
    auto* status=new QLabel("FX usa FFmpeg e a placa selecionada. Limitador de picos -1,5 dBFS. AGC: referência + ganho, limitado a -8 LUFS. Sem AGC: ganho manual. Medições aproximadas, antes do volume da placa.",&dlg);
    status->setWordWrap(true);layout->addWidget(status);
    auto* test=new QPushButton("TESTAR CONEXÃO (SEM ÁUDIO)",&dlg);auto* previewButton=new QPushButton("OUVIR PROCESSADO (PRÉ-ESCUTA)",&dlg);auto* stopButton=new QPushButton("PARAR TESTE",&dlg);
    auto* actions=new QHBoxLayout;actions->addWidget(test);actions->addWidget(previewButton);actions->addWidget(stopButton);layout->addLayout(actions);
    auto* player=new QMediaPlayer(&dlg);auto* output=new QAudioOutput(&dlg);output->setMuted(true);player->setAudioOutput(output);
    auto* timeout=new QTimer(&dlg);timeout->setSingleShot(true);
    auto* meter=new QTimer(&dlg);meter->setInterval(250);
    catarina::livestream::Session* audition=nullptr;QByteArray auditionDevice;
    auto stopTest=[&]{meter->stop();timeout->stop();player->stop();player->setSource(QUrl());if(audition){audition->retire();audition=nullptr;}};
    auto loadChangedUrl=[&]{const auto current=url->text().trimmed();if(current!=loadedUrl){stopTest();loadedUrl=current;setProfile(current);}};
    connect(url,&QLineEdit::editingFinished,&dlg,loadChangedUrl);
    connect(sources,qOverload<int>(&QComboBox::activated),&dlg,[&](int index){stopTest();const auto u=sources->itemData(index).toString();url->setText(u);name->setText(u.isEmpty()?QString():catarina::streamsources::name(settings,u));minutes->setValue(u.isEmpty()?60:catarina::streamsources::minutes(settings,u));loadedUrl=u;setProfile(u);});
    auto validated=[&]()->std::optional<Item>{
        const QUrl address(url->text().trimmed(),QUrl::StrictMode);
        if(!address.isValid()||address.host().isEmpty()||!address.userInfo().isEmpty()||(address.scheme()!="https"&&address.scheme()!="http"))return {};
        Item candidate{"","@STREAMING",toStd(name->text().trimmed()),toStd(address.toString(QUrl::FullyEncoded)),ItemType::Other,minutes->value()*60};
        if(!catarina::streaming::valid(candidate))return {};return candidate;
    };
    connect(test,&QPushButton::clicked,&dlg,[&]{stopTest();auto candidate=validated();if(!candidate){status->setText("Informe nome e URL HTTP/HTTPS válidos, sem credenciais.");return;}status->setText("Conectando... (teste Qt sem áudio)");timeout->start(15000);player->setSource(QUrl(toQt(candidate->path)));player->play();});
    auto checkNativeTest=[&]{const auto state=player->mediaStatus();if(timeout->isActive()&&player->hasAudio()&&player->playbackState()==QMediaPlayer::PlayingState&&(state==QMediaPlayer::BufferedMedia||state==QMediaPlayer::BufferingMedia||state==QMediaPlayer::LoadedMedia)){timeout->stop();status->setText("Fluxo reconhecido pelo Qt (teste sem áudio). Para testar o FFmpeg, use OUVIR PROCESSADO.");player->stop();}};
    connect(player,&QMediaPlayer::mediaStatusChanged,&dlg,[&](QMediaPlayer::MediaStatus){checkNativeTest();});
    connect(player,&QMediaPlayer::hasAudioChanged,&dlg,[&](bool){checkNativeTest();});
    connect(player,&QMediaPlayer::playbackStateChanged,&dlg,[&](QMediaPlayer::PlaybackState){checkNativeTest();});
    connect(player,&QMediaPlayer::errorOccurred,&dlg,[&](QMediaPlayer::Error error,const QString& why){if(error!=QMediaPlayer::NoError&&timeout->isActive()){timeout->stop();status->setText("Falha no teste: "+why);}});
    connect(timeout,&QTimer::timeout,&dlg,[&]{player->stop();status->setText("Tempo limite de conexão atingido.");});
    connect(previewButton,&QPushButton::clicked,&dlg,[&]{stopTest();auto candidate=validated();if(!candidate){status->setText("Informe nome e URL válidos.");return;}if(!enabled->isChecked()){status->setText("Ative o processamento para testar o FX.");return;}
        const auto device=preOutput_->device();if(arDeviceNeedsConfirmation_||device.isNull()||device.id()==arSelectedDeviceId_||device.id()==arOutput_->device().id()){status->setText("Pré-escuta bloqueada: selecione uma placa PRE diferente da saída AR.");return;}
        const auto available=QMediaDevices::audioOutputs();if(std::none_of(available.begin(),available.end(),[&](const QAudioDevice& d){return d.id()==device.id();})){status->setText("Placa PRE indisponível.");return;}
        auditionDevice=device.id();audition=new catarina::livestream::Session(readProfile(),this);audition->start(QUrl(toQt(candidate->path)),device,preOutput_->isMuted()?0.:preVolume_->value()/100.);meter->start();status->setText("FX conectando na saída PRE...");});
    connect(meter,&QTimer::timeout,&dlg,[&]{if(!audition)return;const auto available=QMediaDevices::audioOutputs();if(arDeviceNeedsConfirmation_||auditionDevice==arSelectedDeviceId_||auditionDevice==arOutput_->device().id()||auditionDevice!=preOutput_->device().id()||std::none_of(available.begin(),available.end(),[&](const QAudioDevice& d){return d.id()==auditionDevice;})){stopTest();status->setText("Pré-escuta interrompida: rota alterada.");return;}if(!audition->error().isEmpty()){const auto why=audition->error();stopTest();status->setText("Falha no FX: "+why);return;}audition->setMaster(preOutput_->isMuted()?0.:preVolume_->value()/100.);if(audition->playing())status->setText(audition->meters());});
    connect(stopButton,&QPushButton::clicked,&dlg,[&]{stopTest();status->setText("Teste encerrado.");});
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel,&dlg);layout->addWidget(buttons);
    connect(buttons,&QDialogButtonBox::rejected,&dlg,&QDialog::reject);
    connect(buttons,&QDialogButtonBox::accepted,&dlg,[&]{if(validated())dlg.accept();else status->setText("Nome e URL direta válidos são obrigatórios.");});
    const auto accepted=dlg.exec()==QDialog::Accepted;stopTest();
    if(!accepted)return false;auto candidate=validated();if(!candidate)return false;
    const auto u=toQt(candidate->path);settings.setValue("streaming/nome",toQt(candidate->title));settings.setValue("streaming/url",u);settings.setValue("streaming/minutos",minutes->value());
    catarina::livestream::save(u,settings,readProfile());settings.setValue(catarina::livestream::key(u)+"name",toQt(candidate->title));settings.setValue(catarina::livestream::key(u)+"minutes",minutes->value());if(!savedUrls.contains(u))savedUrls.append(u);settings.setValue("streaming/fontes",savedUrls);settings.sync();
    if(settings.status()!=QSettings::NoError){statusLabel_->setText("STREAMING: não foi possível confirmar a gravação das configurações.");return false;}
    if(libraryPanel_)QTimer::singleShot(0,this,[this]{if(libraryPanel_)libraryPanel_->refreshRegistrations(true);});
    statusLabel_->setText("Fonte de streaming salva: "+toQt(candidate->title));
    if(item){candidate->id=item->id;*item=*candidate;}return true;
}
void MainWindow::resetStreaming(){
    if(auto* remote=dynamic_cast<RemoteAirMixSession*>(airMix_);remote&&remote->streamMode()&&remote->active())remote->stop();
    if(streamFx_){streamFx_->retire();streamFx_=nullptr;}
    streamFxEnabled_=false;streamNativeFallback_=false;streamFailureReason_.clear();streamRetryLimit_=1;
    streamId_.clear();streamStart_={};streamEnd_={};streamAttemptDeadline_={};
    streamConnected_=false;streamFault_=false;streamRetries_=0;
}
void MainWindow::startStreamingAttempt(const QUrl& url){
    if(streamFx_){streamFx_->retire();streamFx_=nullptr;}
    arPlayer_->stop();arPlayer_->setSource(QUrl());
    streamFault_=false;streamFailureReason_.clear();
    if(!arRouteReady()){streamFault_=true;streamFailureReason_=QStringLiteral("Saída AR indisponível ou não confirmada");return;}
    if(streamFxEnabled_){
        const auto p=catarina::livestream::load(url.toString(QUrl::FullyEncoded),QSettings());
        streamFx_=new catarina::livestream::Session(p,this);
        streamFx_->start(url,arOutput_->device(),arOutput_->isMuted()?0.:arVolume_->value()/100.*fixedFadeGain_);
    }else{arPlayer_->setSource(url);arPlayer_->play();}
}
static QJsonObject preparedMotorBatch(const std::vector<catarina::Item>& items,
    const std::vector<catarina::mix::Profile>& rules,const std::vector<std::optional<catarina::AudioMarkers>>& markers,
    const std::vector<std::string>& blocks,const QHash<QString,QJsonObject>& proofs){
    auto result=motorMixBatch("mix_start",items,rules,markers,blocks);
    if(result.isEmpty())return {};
    auto array=result.value("items").toArray();
    for(qsizetype i=0;i<array.size();++i){
        auto item=array[i].toObject();
        const auto id=item.value("id").toString();
        if(proofs.contains(id)){item.insert("ttsProof",proofs.value(id));array[i]=item;}
    }
    result.insert("items",array);return result;
}
QJsonObject MainWindow::streamContinuation(const catarina::Timeline& source,const QDateTime& end){
    const auto stream=source.current();
    const auto now=QDateTime::currentDateTime();
    if(!stream||!catarina::streaming::isItem(*stream)||!end.isValid()||end.date()!=now.date()||
       unsavedChanges_||!fixedJournalUsable_||!mixOnPlay_||!mixOnPlay_->isChecked())return {};
    // A timed block due by the stream end must be handled as FIXO, not as
    // ordinary audio. Never preload through it.
    const auto nextFixed=catarina::nextFixedTarget(source,toStd(now.date().toString(Qt::ISODate)),
        now.time().msecsSinceStartOfDay(),toStd(lastTriggeredFixedSlot_),recordedFixedSlots_);
    if(nextFixed&&nextFixed->millisecondsUntil<=now.msecsTo(end))return {};
    const auto epoch=now.toMSecsSinceEpoch();
    if(streamContinuationContent_!=source.contentToken()||epoch<streamContinuationAt_||epoch-streamContinuationAt_>=30000){
        streamContinuationCache_.clear();streamContinuationContent_=source.contentToken();streamContinuationAt_=epoch;
    }
    const QString key=toQt(stream->id);
    if(streamContinuationCache_.contains(key))return streamContinuationCache_.value(key);
    auto future=catarina::mix::afterStreamWindow(source);
    QHash<QString,QJsonObject> proofs;
    std::size_t count=0;
    for(const auto& item:future.items){
        const QFileInfo f(toQt(item.path));
        if(!f.isFile()||!f.isReadable()||backgroundIntroForItem(item.id)>=0||isRefrainTts(item))break;
        if(item.type==ItemType::Tts){
            if(!ttsItemReady(item))break;
            const auto p=catarina::motor_tts::proof(toQt(item.path),toQt(item.id),toQt(item.code),
                QDate::currentDate().toString(Qt::ISODate),false);
            if(p.isEmpty())break;
            proofs.insert(toQt(item.id),p);
        }
        ++count;
    }
    future.items.resize(count);future.blockIds.resize(count);
    QJsonObject result;
    if(count){
        std::vector<catarina::mix::Profile> rules;
        std::vector<std::optional<catarina::AudioMarkers>> markers;QString why;
        const auto original=future.items;
        if(loadMixData(future.items,rules,markers,why)){
            std::size_t valid=0;
            while(valid<count&&future.items[valid].type==original[valid].type)++valid;
            future.items.resize(valid);future.blockIds.resize(valid);rules.resize(valid);markers.resize(valid);
            result=preparedMotorBatch(future.items,rules,markers,future.blockIds,proofs);
        }
    }
    streamContinuationCache_.insert(key,result);return result;
}
QJsonObject MainWindow::clockContinuation(const catarina::Timeline& source){
    const auto clock=source.current();
    if(!clock||(!isHoraCertaItem(*clock)&&clock->type!=ItemType::Tts)||unsavedChanges_||!fixedJournalUsable_||!mixOnPlay_||!mixOnPlay_->isChecked())return {};
    const auto epoch=QDateTime::currentMSecsSinceEpoch();
    if(streamContinuationContent_!=source.contentToken()||epoch<streamContinuationAt_||epoch-streamContinuationAt_>=30000){
        streamContinuationCache_.clear();streamContinuationContent_=source.contentToken();streamContinuationAt_=epoch;
    }
    const QString key=QString("CLOCK_NEXT|")+toQt(clock->id);
    if(streamContinuationCache_.contains(key))return streamContinuationCache_.value(key);
    auto future=catarina::mix::afterClockWindow(source);
    QHash<QString,QJsonObject> proofs;
    std::size_t count=0;
    for(const auto& item:future.items){
        const QFileInfo f(toQt(item.path));
        if(!f.isFile()||!f.isReadable()||backgroundIntroForItem(item.id)>=0||isRefrainTts(item))break;
        if(item.type==ItemType::Tts){
            if(!ttsItemReady(item))break;
            const auto p=catarina::motor_tts::proof(toQt(item.path),toQt(item.id),toQt(item.code),QDate::currentDate().toString(Qt::ISODate),false);
            if(p.isEmpty())break;
            proofs.insert(toQt(item.id),p);
        }
        ++count;
    }
    future.items.resize(count);future.blockIds.resize(count);
    QJsonObject result;
    if(count){
        std::vector<catarina::mix::Profile> rules;
        std::vector<std::optional<catarina::AudioMarkers>> markers;QString why;
        const auto original=future.items;
        if(loadMixData(future.items,rules,markers,why)){
            std::size_t valid=0;
            while(valid<count&&future.items[valid].type==original[valid].type)++valid;
            future.items.resize(valid);future.blockIds.resize(valid);rules.resize(valid);markers.resize(valid);
            result=preparedMotorBatch(future.items,rules,markers,future.blockIds,proofs);
        }
    }
    streamContinuationCache_.insert(key,result);return result;
}
QJsonObject MainWindow::cachedClockPreparation(const std::string& tailId){
    const auto now=QDateTime::currentMSecsSinceEpoch();
    const auto current=timeline_.current();
    const auto cursor=current?current->id:std::string{};
    if(clockPlanContent_!=timeline_.contentToken()||clockPlanCursor_!=cursor||clockPlanTail_!=tailId||
       now<clockPlanAt_||now-clockPlanAt_>=1000){
        clockPlanContent_=timeline_.contentToken();clockPlanCursor_=cursor;clockPlanTail_=tailId;
        clockPlanAt_=now;clockPlanCache_=clockPreparation(tailId);
    }
    return clockPlanCache_;
}
QJsonObject MainWindow::clockPreparation(const std::string& tailId){
    const auto probe=catarina::mix::clockBoundaryAfter(timeline_,tailId);
    if(!probe||!probe->current()||!probe->currentBlockId())return {};
    const auto item=*probe->current();
    const auto block=std::find_if(timeline_.blocks().begin(),timeline_.blocks().end(),[&](const auto& b){return b.id==*probe->currentBlockId();});
    if(block==timeline_.blocks().end()||block->date!=toStd(QDate::currentDate().toString(Qt::ISODate)))return {};
    const auto next=clockContinuation(*probe);
    if(item.type==ItemType::Tts&&!isHoraCertaItem(item)){
        if(isRefrainTts(item)||backgroundIntroForItem(item.id)>=0)return {};
        const auto path=toQt(item.path),id=toQt(item.id),code=toQt(item.code);
        const auto job=catarina::motor_tts::readObject(path+".job.json");
        const auto sig=job.value("signature").toString();
        const auto day=QDate::currentDate().toString(Qt::ISODate);
        if(!catarina::motor_tts::jobMatches(path,id,code,day,sig))return {};
        std::vector<Item> audio{item};
        std::vector<catarina::mix::Profile> rules;
        std::vector<std::optional<catarina::AudioMarkers>> markers;QString why;
        if(!loadMixData(audio,rules,markers,why)||audio.front().type!=ItemType::Tts)return {};
        return QJsonObject{{"id",id},{"after",toQt(tailId)},{"command",code},{"block",toQt(block->id)},
            {"date",day},{"ttsPath",path},{"ttsSignature",sig},
            {"ttsAudio",motorMixBatch("mix_start",audio,rules,markers,{block->id})},{"next",next}};
    }
    const QString key=QString("CLOCK_PLAN|")+toQt(tailId)+"|"+toQt(item.id);
    if(streamContinuationCache_.contains(key)){
        auto result=streamContinuationCache_.value(key);result.insert("next",next);return result;
    }
    auto voice=item.code;
    if(voice=="HORA_CERTA"){
        const auto programs=readRadioPrograms();
        if(const auto* program=catarina::radio::findProgram(programs,block->date,block->minuteOfDay))
            if(!program->horaVoiceCode.empty())voice=program->horaVoiceCode;
    }
    QJsonObject result{{"id",toQt(item.id)},{"after",toQt(tailId)},{"command",toQt(voice)},
        {"block",toQt(block->id)},{"date",toQt(block->date)},{"registry",qtFileName(registeredFoldersFile())},
        {"catalog",qtFileName(catalogDataFile())},{"markers",MarkerStore::path()},{"next",next}};
    streamContinuationCache_.insert(key,result);return result;
}
QJsonObject MainWindow::fixedAudioPreparation(const std::string& blockId){
    if(unsavedChanges_||!fixedJournalUsable_||!mixOnPlay_||!mixOnPlay_->isChecked())return {};
    const auto epoch=QDateTime::currentMSecsSinceEpoch();
    if(streamContinuationContent_!=timeline_.contentToken()||epoch<streamContinuationAt_||epoch-streamContinuationAt_>=30000){
        streamContinuationCache_.clear();streamContinuationContent_=timeline_.contentToken();streamContinuationAt_=epoch;
    }
    const QString key=QString("FIXO|")+toQt(blockId);
    if(streamContinuationCache_.contains(key))return streamContinuationCache_.value(key);
    auto future=catarina::mix::fixedAudioWindow(timeline_,blockId);
    QHash<QString,QJsonObject> proofs;
    std::size_t count=0;
    for(const auto& item:future.items){
        const QFileInfo f(toQt(item.path));
        if(!f.isFile()||!f.isReadable()||backgroundIntroForItem(item.id)>=0||isHoraCertaItem(item)||isRefrainTts(item))break;
        if(item.type==ItemType::Tts){
            if(!ttsItemReady(item))break;
            const auto p=catarina::motor_tts::proof(toQt(item.path),toQt(item.id),toQt(item.code),
                QDate::currentDate().toString(Qt::ISODate),false);
            if(p.isEmpty())break;
            proofs.insert(toQt(item.id),p);
        }
        ++count;
    }
    future.items.resize(count);future.blockIds.resize(count);
    QJsonObject result;
    if(count){
        std::vector<catarina::mix::Profile> rules;
        std::vector<std::optional<catarina::AudioMarkers>> markers;QString why;
        const auto original=future.items;
        if(loadMixData(future.items,rules,markers,why)){
            std::size_t valid=0;
            while(valid<count&&future.items[valid].type==original[valid].type)++valid;
            future.items.resize(valid);future.blockIds.resize(valid);rules.resize(valid);markers.resize(valid);
            result=preparedMotorBatch(future.items,rules,markers,future.blockIds,proofs);
        }
    }
    streamContinuationCache_.insert(key,result);return result;
}
void MainWindow::beginStreaming(const catarina::Item& item){
    directVolumePercent_=100;arOutput_->setVolume(arVolume_->value()/100.0);
    if(airMix_->active())airMix_->stop();timeline_.clearQueuedIds();
    if(voiceBackground_)voiceBackground_->stopAll();
    arPlayer_->stop();arPlayer_->setSource(QUrl());arPlayer_->setLoops(QMediaPlayer::Once);
    const QUrl url(toQt(item.path),QUrl::StrictMode);
    if(!url.isValid()||url.host().isEmpty()||!url.userInfo().isEmpty()){
        appendOccurrence("STREAMING_INVALIDO",toQt(item.title));
        QTimer::singleShot(0,this,[this,id=item.id]{if(timeline_.current()&&timeline_.current()->id==id)advanceNow();});return;
    }
    streamId_=toQt(item.id);streamStart_=QDateTime::currentDateTime();streamEnd_=streamStart_.addSecs(item.durationSeconds);
    const auto blockId=timeline_.currentBlockId();
    if(blockId)for(const auto& block:timeline_.blocks())if(block.id==*blockId&&block.hardStart&&!block.flexibleStart&&!block.items.empty()&&block.items.front().id==item.id){
        const QDateTime nominal(QDate::fromString(toQt(block.date),Qt::ISODate),QTime(block.minuteOfDay/60,block.minuteOfDay%60));
        if(nominal.isValid()){streamStart_=nominal;streamEnd_=nominal.addSecs(item.durationSeconds);}break;
    }
    if(streamEnd_<=QDateTime::currentDateTime()){
        QTimer::singleShot(0,this,[this,id=item.id]{if(timeline_.current()&&timeline_.current()->id==id)advanceNow();});return;
    }
    streamAttemptDeadline_=QDateTime::currentDateTime().addSecs(15);streamConnected_=false;streamFault_=false;streamRetries_=0;
    const auto fx=catarina::livestream::load(url.toString(QUrl::FullyEncoded),QSettings());
    streamFxEnabled_=fx.enabled;streamNativeFallback_=false;streamRetryLimit_=fx.retries;
    if(auto* remote=dynamic_cast<RemoteAirMixSession*>(airMix_)){
        QString why;
        if(!remote->startStream(item.id,url,arOutput_->device(),streamStart_.toMSecsSinceEpoch(),
            streamEnd_.toMSecsSinceEpoch(),arOutput_->isMuted()?0.:arVolume_->value()/100.*fixedFadeGain_,why,
            streamContinuation(timeline_,streamEnd_))){
            mixSessionFailed("STREAMING: motor independente não confirmou início: "+why);resetStreaming();return;
        }
    }else startStreamingAttempt(url);
    statusLabel_->setText("STREAMING conectando: "+toQt(item.title));refreshPlaylist();refreshNowPlaying();
}
void MainWindow::tickStreaming(){
    if(streamId_.isEmpty())return;
    const auto item=timeline_.current();
    if(!timeline_.hasStarted()||!item||toQt(item->id)!=streamId_){resetStreaming();arPlayer_->stop();return;}
    if(auto* remote=dynamic_cast<RemoteAirMixSession*>(airMix_);remote&&remote->streamMode()){
        // Update only the confirmed successor, never the active stream.
        QString why;remote->syncStreamNext(streamId_,streamContinuation(timeline_,streamEnd_),why);
        return;
    }
    const auto now=QDateTime::currentDateTime();
    if(now>=streamEnd_){appendOccurrence("STREAMING_CONCLUIDO",toQt(item->title));advanceNow();return;}
    const auto state=arPlayer_->mediaStatus();
    if(streamFxEnabled_&&streamFx_&&!streamFx_->error().isEmpty())streamFault_=true;
    const bool nativePlaying=!streamFxEnabled_&&arPlayer_->hasAudio()&&arPlayer_->playbackState()==QMediaPlayer::PlayingState&&
       (state==QMediaPlayer::BufferedMedia||(state==QMediaPlayer::BufferingMedia&&(arPlayer_->position()>0||arPlayer_->bufferProgress()>0.0f)));
    if(!streamFault_&&(nativePlaying||(streamFxEnabled_&&streamFx_&&streamFx_->playing()))){
        if(!streamConnected_){streamConnected_=true;appendOccurrence("STREAMING_CONECTADO",toQt(item->title));statusLabel_->setText((streamNativeFallback_?QStringLiteral("FALHA FX — STREAMING NO AR SEM TRATAMENTO: "):QStringLiteral("STREAMING NO AR: "))+toQt(item->title));}
        streamAttemptDeadline_=now.addSecs(15);return;
    }
    if(!streamFault_&&now<streamAttemptDeadline_)return;
    const QString reason=streamFx_&&!streamFx_->error().isEmpty()?streamFx_->error():!streamFailureReason_.isEmpty()?streamFailureReason_:QStringLiteral("conexão sem áudio ou tempo limite");
    // If the new DSP path fails, recover the previously supported native Qt path.
    // Do not bypass a missing/disconnected AR device or overlap the previous sink.
    if(streamFxEnabled_&&arRouteReady()&&streamRetries_>=streamRetryLimit_){
        appendOccurrence("STREAMING_FX_FALHA",toQt(item->title)+" | "+reason);
        streamFxEnabled_=false;streamNativeFallback_=true;streamRetries_=0;
        streamRetryLimit_=1;streamConnected_=false;streamAttemptDeadline_=now.addSecs(15);
        startStreamingAttempt(QUrl(toQt(item->path)));
        statusLabel_->setText("FALHA FX: "+reason+" — tentando streaming original sem tratamento");return;
    }
    if(!arRouteReady()||streamRetries_>=streamRetryLimit_){appendOccurrence("STREAMING_FALHA",toQt(item->title)+" | "+reason);advanceNow();statusLabel_->setText("FALHA STREAMING: "+reason+" — programação retomada");return;}
    ++streamRetries_;streamConnected_=false;streamFault_=false;streamAttemptDeadline_=now.addSecs(15);
    startStreamingAttempt(QUrl(toQt(item->path)));
    statusLabel_->setText("STREAMING: tentando reconectar... "+reason);
}

QString MainWindow::ttsAudioDir()const{
    // Gerados SAO AUDIOS e nao entram no backup de dados do aplicativo.
    const QString def=QDir(QStandardPaths::writableLocation(QStandardPaths::MusicLocation))
        .filePath("CATARINA_FM/TTS_GERADOS");
    return QSettings().value("tts_bridge/pasta_audios",def).toString();
}

QString MainWindow::ttsValidationIssue(const catarina::Item& item,bool requireCurrentMinute,bool visualOnly)const{
    if(item.type!=ItemType::Tts || !toQt(item.code).startsWith("TTS_",Qt::CaseInsensitive))return {};
    const QString path=toQt(item.path);
    if(path.trimmed().isEmpty())return "Item sem caminho de saida WAV vinculado.";
    const QFileInfo wav(path);
    if(!wav.isFile())return "WAV ainda nao existe no destino desta ocorrencia.";
    if(wav.isSymLink())return "WAV e um link simbolico: arquivo recusado por seguranca.";
    if(wav.size()<128)return "WAV incompleto: arquivo menor que 128 bytes.";
    QFile audio(path);
    if(!audio.open(QIODevice::ReadOnly))return "WAV nao pode ser aberto: "+audio.errorString();
    const QByteArray header=audio.read(12);
    if(header.size()!=12 || header.left(4)!="RIFF" || header.mid(8,4)!="WAVE")
        return "Arquivo gerado nao tem cabecalho RIFF/WAVE valido.";
    QFile job(path+".job.json"),meta(path+".json");
    if(!job.open(QIODevice::ReadOnly))return "Pedido TTS (.job.json) ausente ou ilegivel: "+job.errorString();
    if(!meta.open(QIODevice::ReadOnly))return "Manifesto do WAV (.json) ausente ou ilegivel: "+meta.errorString();
    QJsonParseError parseJob,parseMeta;
    const QJsonDocument jobDoc=QJsonDocument::fromJson(job.readAll(),&parseJob);
    const QJsonDocument metaDoc=QJsonDocument::fromJson(meta.readAll(),&parseMeta);
    if(parseJob.error!=QJsonParseError::NoError || !jobDoc.isObject())return "Pedido TTS em JSON invalido.";
    if(parseMeta.error!=QJsonParseError::NoError || !metaDoc.isObject())return "Manifesto do WAV em JSON invalido.";
    const QJsonObject jobObject=jobDoc.object();
    const QJsonObject metaObject=metaDoc.object();
    const bool permanent=jobObject.value("validadeAudio").toString("diario")=="permanente";
    const bool dynamicHour=jobObject.value("isHour").toBool();
    if(jobObject.value("occurrenceId").toString()!=toQt(item.id) ||
       QDir::cleanPath(jobObject.value("outputPath").toString())!=QDir::cleanPath(path))
        return "Pedido TTS pertence a outra ocorrencia ou destino.";
    if(metaObject.value("commandId").toString()!=jobObject.value("commandId").toString())
        return "Manifesto pertence a outro comando.";
    if(metaObject.contains("occurrenceId") && metaObject.value("occurrenceId").toString()!=toQt(item.id))
        return "Manifesto pertence a outra ocorrencia.";
    if(jobObject.contains("code") && jobObject.value("code").toString()!=toQt(item.code))
        return "Pedido pertence a outro codigo TTS.";
    if(!permanent&&!dynamicHour){
        QString scheduledDay;
        for(const auto& block:timeline_.blocks()){
            for(const auto& candidate:block.items)if(candidate.id==item.id){scheduledDay=toQt(block.date);break;}
            if(!scheduledDay.isEmpty())break;
        }
        if(scheduledDay.isEmpty()||jobObject.value("dataReferencia").toString()!=scheduledDay)
            return "Locucao pertence a outra data da GRADE.";
        const auto target=QDate::fromString(scheduledDay,"yyyy-MM-dd");
        const auto correct=QLocale(QLocale::Portuguese,QLocale::Brazil)
            .toString(target,"dddd, d 'de' MMMM 'de' yyyy");
        if(!target.isValid()||jobObject.value("context").toObject().value("DATA_ATUAL").toString()!=correct)
            return "Data usada na geracao anterior incorreta. Atualize ou substitua manualmente.";
    }
    if(metaObject.contains("dataReferencia")&&
       metaObject.value("dataReferencia")!=jobObject.value("dataReferencia"))
        return "Manifesto pertence a outra data.";
    // A locucao comum publicada e imutavel. O cadastro atual so interessa
    // para uma nova geracao. Hora Certa continua sendo dinamica.
    // REV6.8: tolerancia operacional de 3 minutos para nao descartar
    // uma hora gravada corretamente que entrou alguns instantes depois.
    if(requireCurrentMinute && jobObject.value("isHour").toBool()){
        const QDateTime spoken=QDateTime::fromString(
            jobObject.value("clockMinute").toString(),"yyyy-MM-dd HH:mm");
        if(!spoken.isValid() || qAbs(spoken.secsTo(QDateTime::currentDateTime()))>180)
            return "Hora Certa de outro momento: "+jobObject.value("clockMinute").toString();
    }
    if(!catarina::ttspolicy::canPlay(
        jobObject.value("validadeAudio").toString("diario").toStdString(),
        jobObject.value("dataReferencia").toString().toStdString(),
        QDate::currentDate().toString("yyyy-MM-dd").toStdString()))
        return "Locucao diaria pertence a outra data. Renove o conteudo antes da execucao.";
    const QString expected=jobObject.value("signature").toString();
    if(expected.size()!=64)return "Pedido TTS sem assinatura de 64 caracteres.";
    if(dynamicHour){
    if(!ttsShortcuts_)return "Botoneira TTS ainda nao carregada.";
    ttsShortcuts_->reloadIfChanged();
    TtsShortcuts::Entry registered;
    if(!ttsShortcuts_->byCode(toQt(item.code),registered))
        return "Atalho TTS nao encontrado no cadastro atual; verifique se foi excluido ou alterado.";
    if((registered.command.value("validadeAudio").toString("diario")=="permanente")!=permanent &&
       !registered.isHour)return "A validade do atalho mudou; gere novamente.";
    const bool registeredManual=!registered.command.value("textoManual").toString().trimmed().isEmpty();
    const bool registeredPrompt=!registered.command.value("prompt").toString().trimmed().isEmpty() ||
        !registered.program.value("prompt").toString().trimmed().isEmpty();
    if(!catarina::ttspolicy::registeredContentCurrent(
        jobObject.value("validadeAudio").toString("diario").toStdString(),
        registered.command.value("dataTexto").toString().toStdString(),
        QDate::currentDate().toString("yyyy-MM-dd").toStdString(),
        registered.isHour,registeredManual,registeredPrompt))
        return registeredManual?
            "Texto manual diario do atalho nao foi confirmado para hoje.":
            "Comando sem texto final e sem prompt para gerar locucao.";
    const auto refrainCommand=catarina::ttsrefrain::registeredCommand(registered.command,registered.program);
    if(refrainCommand.present){
        if(!refrainCommand.valid||registered.isHour)return "Comando @REFRAO invalido para esta locucao.";
        const auto song=catarina::ttsrefrain::musicNear(timeline_.blocks(),item.id,refrainCommand.previous);
        const auto folder=QDir(QFileInfo(storagePath()).absolutePath()).filePath("Refroes");
        if(!song)return "@REFRAO: musica de referencia indisponivel.";
        const auto expectedBinding=catarina::ttsrefrain::binding(*song,refrainCommand,folder);
        if(expectedBinding.isEmpty()||expectedBinding!=jobObject.value("context").toObject().value("REFRAO_BINDING").toObject())
            return "@REFRAO: musica ou marcacao mudou; aguarde nova geracao.";
    }
    QFile actualCatalog(ttsShortcuts_->catalogFile());
    if(!actualCatalog.open(QIODevice::ReadOnly))return "Cadastro TTS nao pode ser lido: "+actualCatalog.errorString();
    QJsonParseError p;
    const auto catalogDoc=QJsonDocument::fromJson(actualCatalog.readAll(),&p);
    if(p.error!=QJsonParseError::NoError || !catalogDoc.isObject())return "Cadastro TTS atual esta com JSON invalido.";
    const auto config=catalogDoc.object().value("config").toObject();
    const QJsonObject models{{"modeloGemini",config.value("modeloGemini").toString("gemini-3.8-flash")},
        {"modeloGeminiTTS",config.value("modeloGeminiTTS").toString("gemini-3.8-flash-tts")}};
    const QJsonObject signatureSource{{"command",registered.command},{"program",registered.program},
        {"voice",registered.voice},{"context",jobObject.value("context").toObject()},
        {"models",models}};
    const QString currentSignature=QString::fromLatin1(QCryptographicHash::hash(
        QJsonDocument(signatureSource).toJson(QJsonDocument::Compact),QCryptographicHash::Sha256).toHex());
    if(expected!=currentSignature)return "Atalho, locutor, programa ou modelo mudou desde o ultimo pedido. Gere novamente.";
    }
    const QString actual=metaObject.value("signature").toString();
    if(expected!=actual)return "WAV existe, mas o manifesto corresponde a outra geracao. Atualize a voz.";
    const QString wantedAudioSha=metaObject.value("audioSha256").toString();
    if(wantedAudioSha.size()!=64)return "Manifesto do WAV sem identificador de integridade.";
    QString actualAudioSha;
    const auto nowMs=QDateTime::currentMSecsSinceEpoch();
    const auto modified=wav.lastModified().toMSecsSinceEpoch();
    auto cached=visualTtsHashes_.constFind(path);
    if(visualOnly&&cached!=visualTtsHashes_.cend()&&cached->size==wav.size()&&cached->modified==modified&&
       nowMs>=cached->checked&&nowMs-cached->checked<3000){
        actualAudioSha=cached->sha;
    }else{
        audio.seek(0);
        QCryptographicHash hash(QCryptographicHash::Sha256);
        if(!hash.addData(&audio))return "WAV nao pode ser lido integralmente.";
        actualAudioSha=QString::fromLatin1(hash.result().toHex());
        if(visualOnly){
            if(visualTtsHashes_.size()>=256)visualTtsHashes_.clear();
            visualTtsHashes_.insert(path,{wav.size(),modified,nowMs,actualAudioSha});
        }
    }
    if(actualAudioSha!=wantedAudioSha)return "WAV nao corresponde ao manifesto: arquivo alterado ou incompleto.";
    return {}; // Apenas este estado vazio libera o AR.
}

bool MainWindow::ttsItemReady(const catarina::Item& item,bool requireCurrentMinute)const{
    return ttsValidationIssue(item,requireCurrentMinute).isEmpty();
}

// Identidade do arquivo (nao o UID da ocorrencia nem o titulo exibido).
// A mesma faixa pode aparecer varias vezes em GRADE e MAPA.
static QString lastPlayedSettingsKey(const catarina::Item& item){
    if(item.path.empty() || item.type==ItemType::Pause || item.type==ItemType::Txt ||
       item.id.rfind("HCSEG|",0)==0)return {};
    const auto path=QDir::cleanPath(QDir::fromNativeSeparators(toQt(item.path))).toCaseFolded();
    return QStringLiteral("playlist/ultima_execucao_v1/")+
        QString::fromLatin1(QCryptographicHash::hash(path.toUtf8(),QCryptographicHash::Sha256).toHex());
}

void MainWindow::recordPlaylistAudioStart(const catarina::Item& item){
    const auto key=lastPlayedSettingsKey(item);
    if(key.isEmpty())return;
    const auto stamp=QDateTime::currentDateTimeUtc();
    // Nenhuma gravacao em disco/registro ou redesenho no callback do player.
    QTimer::singleShot(0,this,[this,key,stamp,item]{
        QSettings settings;
        if(item.type==ItemType::Music||item.type==ItemType::Vinheta){
            if(musicRuleActualStarts_.size()>20000)musicRuleActualStarts_.clear();
            musicRuleActualStarts_.insert(toQt(item.id),stamp);
        }
        for(const auto& identity:catarina::rules::qt::keys(item)){
            const auto history=catarina::rules::qt::historyKey(identity);
            const auto old=settings.value(history).toStringList();
            if(old.size()==3&&QDateTime::fromString(old[0],Qt::ISODateWithMs)>stamp)continue;
            settings.setValue(history,QStringList{stamp.toString(Qt::ISODateWithMs),toQt(item.title),toQt(item.id)});
        }
        const auto previous=QDateTime::fromString(settings.value(key).toString(),Qt::ISODateWithMs);
        if(previous.isValid() && previous>stamp)return;
        settings.setValue(key,stamp.toString(Qt::ISODateWithMs));
        lastPlayedCache_.insert(key,new QDateTime(stamp));
        updateLastPlayedFooter();
    });
}

void MainWindow::updateLastPlayedFooter(){
    if(!lastPlayedFooter_ || !playlist_)return;
    const auto id=selectedItemId();
    if(id.empty() || playlist_->selectedItems().isEmpty()){
        lastPlayedFooter_->clear();lastPlayedFooter_->setToolTip(QString());return;
    }
    for(const auto& block:timeline_.blocks())for(const auto& item:block.items){
        if(item.id!=id)continue;
        const auto key=lastPlayedSettingsKey(item);
        if(key.isEmpty()){lastPlayedFooter_->clear();lastPlayedFooter_->setToolTip(QString());return;}
        if(!lastPlayedCache_.contains(key)){
            const auto saved=QDateTime::fromString(QSettings().value(key).toString(),Qt::ISODateWithMs);
            lastPlayedCache_.insert(key,new QDateTime(saved));
        }
        const auto* cached=lastPlayedCache_.object(key);
        const auto stamp=cached?*cached:QDateTime();
        QString footer=stamp.isValid()?QStringLiteral("Última execução: ")+stamp.toLocalTime().toString("dd/MM/yyyy 'às' HH:mm"):QStringLiteral("Última execução: sem registro");
        const auto path=toQt(item.path);const QSettings fxSettings;
        if(!path.isEmpty()&&QFileInfo(path).isFile()&&catarina::processing::profile(path,fxSettings).active()){
            const auto job=catarina::processing::job(path,catarina::stampaudio::playbackFile(path),fxSettings);
            const auto message=catarina::processing::diagnostic(job);
            if(catarina::processing::ready(job))footer+="  |  FX PRONTO";
            else if(message.startsWith("ERRO"))footer+="  |  FX ERRO / ORIGINAL";
            else footer+="  |  FX PENDENTE / ORIGINAL";
            lastPlayedFooter_->setToolTip(message+" | "+catarina::processing::describe(job.fx));
        }else if(!path.isEmpty()&&QFileInfo(path).isFile()&&catarina::processing::profile(path,fxSettings).bypass){footer+="  |  FX DESLIGADO / ORIGINAL";lastPlayedFooter_->setToolTip(catarina::processing::status(path));}
        else lastPlayedFooter_->setToolTip(QString());
        lastPlayedFooter_->setText(footer);
        return;
    }
    lastPlayedFooter_->clear();lastPlayedFooter_->setToolTip(QString());
}

void MainWindow::updateSelectedTtsPanel(){
    if(!ttsInfoPanel_||!ttsInfoLine_)return;
    if(!CatarinaUsers::mayTts()||!CatarinaUsers::moduleVisible("ttsInfo")||!CatarinaUsers::moduleVisible("tts")){ttsInfoPanel_->hide();return;}
    const auto id=selectedItemId();
    if(id.empty()){ttsInfoPanel_->hide();return;}
    for(const auto& b:timeline_.blocks())for(const auto& item:b.items){
        if(item.id!=id)continue;
        if(item.type!=ItemType::Tts){ttsInfoPanel_->hide();return;}
        TtsShortcuts::Entry entry;
        const bool known=ttsShortcuts_&&ttsShortcuts_->byCode(toQt(item.code),entry);
        const QString issue=ttsValidationIssue(item,true,true);
        const bool running=ttsWorker_&&ttsWorker_->running(toQt(item.id));
        const bool manual=toQt(item.path).endsWith(".manual.wav",Qt::CaseInsensitive);
        const QString state=issue.isEmpty()?"PRONTO PARA TOCAR":
            running?"GERANDO VOZ":ttsRetryAfter_.value(toQt(item.id))>QDateTime::currentDateTime()?"ERRO":
            known&&entry.isHour?"AGUARDANDO HORA":manual?"MANUAL / PENDENTE":"AGUARDANDO WAV";
        const QString name=known?(entry.programName.isEmpty()?entry.title:
            entry.programName+" — "+entry.title):toQt(item.title);
        const QString voice=known?entry.voice.value("nome").toString("Nao definido"):"Nao cadastrado";
        const QString audio=QFileInfo(toQt(item.path)).isFile()?"WAV NO DISCO":"SEM WAV NO DISCO";
        ttsInfoLine_->setText(QString("TTS • %1  |  %2  |  %3  |  Voz: %4  |  %5")
            .arg(name,state,audio,voice,manual?"MANUAL":"AUTOMATICO"));
        const QString workerError=ttsLastError_.value(toQt(item.id));
        ttsInfoLine_->setToolTip(issue.isEmpty()?"Arquivo validado para a saida AR.":
            "Motivo de ainda nao estar pronto: "+issue+
            (workerError.isEmpty()?QString():"\nUltima resposta do gerador: "+workerError));
        ttsInfoPanel_->show();
        return;
    }
    ttsInfoPanel_->hide();
}

// Every operator replacement is a new immutable WAV/job/manifest trio.
static QString newTtsRevisionPath(const catarina::Item& item){
    const auto old=toQt(item.path);
    const auto base=QString::fromStdString(catarina::ttsbridge::hashUid(item.id));
    return QDir(QFileInfo(old).absolutePath()).filePath(
        "TTS_"+base+"_"+QUuid::createUuid().toString(QUuid::WithoutBraces)+
        (old.endsWith(".manual.wav",Qt::CaseInsensitive)?".manual.wav":".wav"));
}

// WAV PCM import: verify actual RIFF chunks, format and length, not just the suffix.
static int ttsPcmSeconds(const QByteArray& bytes){
    if(bytes.size()<44||bytes.left(4)!="RIFF"||bytes.mid(8,4)!="WAVE")return 0;
    auto u=[&](qsizetype p,int n)->quint32{
        quint32 v=0;for(int i=0;i<n;++i)v|=quint32(static_cast<unsigned char>(bytes.at(p+i)))<<(8*i);
        return v;
    };
    if(quint64(u(4,4))+8!=quint64(bytes.size()))return 0;
    quint32 rate=0,frame=0,data=0;bool fmt=false,foundData=false;
    for(qsizetype p=12;p+8<=bytes.size();){
        const auto tag=bytes.mid(p,4);
        const quint32 len=u(p+4,4);
        const quint64 next=quint64(p)+8+len+(len&1);
        if(next>quint64(bytes.size()))return 0;
        if(tag=="fmt "){
            if(fmt||len<16||u(p+8,2)!=1)return 0;
            const auto channels=u(p+10,2),hz=u(p+12,4),bits=u(p+22,2);
            rate=u(p+16,4);frame=u(p+20,2);
            if(channels<1||channels>2||hz<8000||hz>192000||
               (bits!=8&&bits!=16&&bits!=24&&bits!=32)||
               frame!=channels*bits/8||rate!=hz*frame)return 0;
            fmt=true;
        }else if(tag=="data"){
            if(foundData)return 0;data=len;foundData=true;
        }
        p=qsizetype(next);
    }
    if(!fmt||!foundData||!data||!frame||data%frame||!rate)return 0;
    return int((quint64(data)+rate-1)/rate);
}
static bool saveTtsRevisionFile(const QString& path,const QByteArray& bytes){
    QSaveFile f(path);
    if(!f.open(QIODevice::WriteOnly))return false;
    if(f.write(bytes)!=bytes.size()){f.cancelWriting();return false;}
    return f.commit();
}

bool MainWindow::publishTtsRevision(const catarina::Item& staged,const QString& originalPath){
    if(loading_||unsavedChanges_||!ttsItemReady(staged,false))return false;
    const auto previous=timeline_;
    if(!timeline_.publishFutureTtsPath(staged.id,toStd(originalPath),staged.path,staged.durationSeconds))return false;
    if(!savePlan(true)){timeline_=previous;return false;}
    if(airMix_&&airMix_->active()){
        QString issue;if(!airMix_->refreshFuture(issue))appendOccurrence("TTS_PRE_CARGA",issue);
    }
    refreshPlaylist();
    return true;
}

void MainWindow::importTtsAudio(const std::string& occurrenceId){
    if(!CatarinaUsers::mayTts()||!requireAdmin()||!ttsShortcuts_||!ttsWorker_||
       ttsWorker_->running(toQt(occurrenceId)))return;
    const QString source=QFileDialog::getOpenFileName(this,"Substituir locucao por WAV PCM",QDir::homePath(),"WAV PCM (*.wav)");
    if(source.isEmpty())return;
    QFile f(source);
    if(!f.open(QIODevice::ReadOnly)||f.size()>100*1024*1024){
        QMessageBox::warning(this,"TTS","WAV inacessivel ou maior que 100 MB.");return;
    }
    const auto bytes=f.readAll();f.close();
    const int seconds=ttsPcmSeconds(bytes);
    if(seconds<=0){
        QMessageBox::warning(this,"TTS","WAV PCM invalido ou incompleto. Exporte em WAV PCM mono ou estereo.");return;
    }
    for(const auto& block:timeline_.blocks())for(const auto& item:block.items){
        if(item.id!=occurrenceId||item.type!=ItemType::Tts)continue;
        const auto date=QDate::fromString(toQt(block.date),"yyyy-MM-dd");
        TtsShortcuts::Entry entry;
        if(!date.isValid()||date<QDate::currentDate()||
           !ttsShortcuts_->byCode(toQt(item.code),entry)||entry.isHour||
           ttsWorker_->running(toQt(occurrenceId))){
            QMessageBox::warning(this,"TTS","Somente locucao comum futura, sem geracao ativa.");return;
        }
        const QString original=toQt(item.path),out=newTtsRevisionPath(item);
        const auto day=date.toString("yyyy-MM-dd");
        const QString signature=QString::fromLatin1(QCryptographicHash::hash(
            out.toUtf8(),QCryptographicHash::Sha256).toHex());
        const auto spokenDay=QLocale(QLocale::Portuguese,QLocale::Brazil).toString(date,"dddd, d 'de' MMMM 'de' yyyy");
        const QJsonObject context{{"DATA_ISO",day},{"DATA_ATUAL",spokenDay}};
        const QJsonObject job{{"commandId",entry.id},{"occurrenceId",toQt(item.id)},{"code",toQt(item.code)},
            {"outputPath",out},{"signature",signature},{"context",context},{"validadeAudio","diario"},
            {"dataReferencia",day},{"isHour",false},{"manualImport",true}};
        const QJsonObject manifest{{"commandId",entry.id},{"occurrenceId",toQt(item.id)},{"dataReferencia",day},
            {"signature",signature},{"generatedAt",QDateTime::currentDateTimeUtc().toString(Qt::ISODate)},
            {"text",""},{"manualImport",true},{"sourceFile",QFileInfo(source).fileName()},
            {"audioSha256",QString::fromLatin1(QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex())}};
        catarina::Item staged=item;staged.path=toStd(out);staged.durationSeconds=seconds;
        if(!QDir().mkpath(QFileInfo(out).absolutePath())||
           !saveTtsRevisionFile(out,bytes)||
           !saveTtsRevisionFile(out+".job.json",QJsonDocument(job).toJson(QJsonDocument::Compact))||
           !saveTtsRevisionFile(out+".json",QJsonDocument(manifest).toJson(QJsonDocument::Compact))||
           !publishTtsRevision(staged,original)){
            QMessageBox::warning(this,"TTS","Substituicao nao publicada. A ocorrencia anterior foi preservada.");return;
        }
        ttsRetryAfter_.remove(toQt(occurrenceId));ttsLastError_.remove(toQt(occurrenceId));
        appendOccurrence("TTS_SUBSTITUIDO",toQt(occurrenceId)+" | "+day+" | "+QFileInfo(source).fileName());
        return;
    }
}

void MainWindow::showTtsDetails(const std::string& occurrenceId){
    if(!CatarinaUsers::mayTts())return;
    for(const auto& block:timeline_.blocks())for(const auto& item:block.items){
        if(item.id!=occurrenceId || item.type!=ItemType::Tts)continue;
        TtsShortcuts::Entry entry;
        const bool known=ttsShortcuts_&&ttsShortcuts_->byCode(toQt(item.code),entry);
        const QString path=toQt(item.path);
        const QString error=ttsValidationIssue(item);
        const bool manual=path.endsWith(".manual.wav",Qt::CaseInsensitive);
        const bool active=ttsWorker_&&ttsWorker_->running(toQt(item.id));
        QFile metadata(path+".json");QJsonObject manifest;
        if(metadata.open(QIODevice::ReadOnly))manifest=QJsonDocument::fromJson(metadata.readAll()).object();
        QFile request(path+".job.json");QJsonObject job;
        if(request.open(QIODevice::ReadOnly))job=QJsonDocument::fromJson(request.readAll()).object();
        QDialog dialog(this);dialog.setWindowTitle("Locucao TTS • Detalhes da GRADE");
        dialog.resize(620,490);
        auto* layout=new QVBoxLayout(&dialog);
        auto* header=new QLabel(known?(entry.programName.isEmpty()?entry.title:
            entry.programName+" — "+entry.title):toQt(item.title),&dialog);
        header->setStyleSheet("font-size:16px;font-weight:800;color:#a8e2ff;");
        header->setWordWrap(true);layout->addWidget(header);
        auto* summary=new QLabel(&dialog);summary->setWordWrap(true);
        const QString status=error.isEmpty()?(job.value("isHour").toBool()?"PRONTO PARA TOCAR":"PRONTO / PROTEGIDO"):active?"GERANDO":"NAO LIBERADO";
        summary->setText(QString("Estado: %1\nComando: %2 | Modo: %3\nPrograma: %4 | Locutor: %5\nArquivo: %6\nGerado em: %7 | Hora anunciada: %8")
            .arg(status,toQt(item.code),manual?"MANUAL":"AUTOMATICO",
                known?entry.programName:"Cadastro indisponivel",
                known?entry.voice.value("nome").toString("Nao definido"):"Cadastro indisponivel",
                QFileInfo(path).isFile()?"EXISTE NO DISCO":"NAO EXISTE",
                manifest.value("generatedAt").toString("Nao gerado"),
                job.value("clockMinute").toString("Nao se aplica")));
        // Exibir processamento publicado no manifesto, nao somente um numero
        // estimado de duracao. Ganho so vale para novas geracoes.
        if(manifest.contains("processamentoVoz")){
            summary->setText(summary->text()+QString("\nVoz processada: %1 | Ganho: +%2 dB | Perfil locutor: %3%")
                .arg(manifest.value("processamentoVoz").toString())
                .arg(manifest.value("ganhoDb").toDouble(),0,'f',1)
                .arg(int(manifest.value("nivelLocutor").toDouble(1.0)*100)));
            if(manifest.value("amostrasTotal").toDouble()>0){
                const double pct=100.0*manifest.value("amostrasSaturadas").toDouble()/manifest.value("amostrasTotal").toDouble();
                summary->setText(summary->text()+QString("\nRMS antes: %1 dBFS | depois: %2 dBFS | saturacao: %3%")
                    .arg(manifest.value("rmsAntesDb").toDouble(),0,'f',1)
                    .arg(manifest.value("rmsDepoisDb").toDouble(),0,'f',1).arg(pct,0,'f',3));
                if(pct>0.0)summary->setText(summary->text()+" — reduza o ganho se ouvir distorcao.");
            }
        }
        const auto bed=radioProgramForItem(item.id);
        summary->setText(summary->text()+QString("\nTrilha TTS: %1")
            .arg(bed?QFileInfo(toQt(bed->bgFolder)).fileName()+QString(" | %1 dB | ducking %2 dB").arg(bed->bgDb).arg(bed->duckDb):QStringLiteral("DESLIGADA")));
        summary->setTextInteractionFlags(Qt::TextSelectableByMouse);
        layout->addWidget(summary);
        const QString workerError=ttsLastError_.value(toQt(item.id));
        auto* reason=new QLabel(error.isEmpty()?"Validacao: audio e manifesto conferidos; AR autorizado.":
            "Por que nao toca: "+error+
            (workerError.isEmpty()?QString():"\nUltimo erro do gerador: "+workerError),&dialog);
        reason->setWordWrap(true);reason->setStyleSheet(error.isEmpty()?"color:#80e5b3;":"color:#ffd18a;");
        layout->addWidget(reason);
        layout->addWidget(new QLabel("Texto da locucao:",&dialog));
        auto* text=new QPlainTextEdit(&dialog);text->setReadOnly(true);
        const QString recorded=manifest.value("text").toString().trimmed();
        const QString configured=known?entry.command.value("textoManual").toString().trimmed():QString();
        const QString commandPrompt=known?entry.command.value("prompt").toString().trimmed():QString();
        const QString programPrompt=known?entry.program.value("prompt").toString().trimmed():QString();
        const QString scheduledPrompt=!commandPrompt.isEmpty()?commandPrompt:programPrompt;
        text->setPlainText(!recorded.isEmpty()?recorded:
            !configured.isEmpty()?configured:
            !scheduledPrompt.isEmpty()?"TEXTO A GERAR PELO PROMPT (nenhum WAV pronto):\n\n"+scheduledPrompt:
            "SEM TEXTO E SEM PROMPT. Cadastre uma fala ou instrucoes no Estudio TTS.");
        layout->addWidget(text,1);
        auto* filePath=new QLabel("WAV: "+path,&dialog);filePath->setWordWrap(true);
        filePath->setTextInteractionFlags(Qt::TextSelectableByMouse);layout->addWidget(filePath);
        auto* actions=new QHBoxLayout;
        auto* listen=new QPushButton("OUVIR (PRE)",&dialog);
        auto* generate=new QPushButton("GERAR / ATUALIZAR",&dialog);
        auto* replace=new QPushButton("SUBSTITUIR WAV",&dialog);
        replace->setEnabled(known&&!entry.isHour&&!active);
        auto* directory=new QPushButton("ABRIR PASTA",&dialog);
        auto* close=new QPushButton("FECHAR",&dialog);
        actions->addWidget(listen);actions->addWidget(generate);actions->addWidget(replace);actions->addWidget(directory);actions->addWidget(close);
        connect(replace,&QPushButton::clicked,&dialog,[this,occurrenceId,&dialog]{
            importTtsAudio(occurrenceId);dialog.accept();
        });
        layout->addLayout(actions);
        connect(listen,&QPushButton::clicked,&dialog,[this,occurrenceId]{previewTimelineItem(occurrenceId);});
        connect(generate,&QPushButton::clicked,&dialog,[this,occurrenceId]{
            scanTtsJobs(true,toQt(occurrenceId));refreshPlaylist();
        });
        connect(directory,&QPushButton::clicked,&dialog,[path]{
            QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
        });
        connect(close,&QPushButton::clicked,&dialog,&QDialog::accept);
        dialog.exec();
        return;
    }
}

void MainWindow::insertTtsCommand(const QString& commandId,int row,bool after){
    notePlaylistActivity();
    if(!requireAdmin()||!ttsShortcuts_)return;
    TtsShortcuts::Entry entry;
    if(!ttsShortcuts_->byId(commandId,entry)){
        QMessageBox::warning(this,"Comando TTS","Comando nao encontrado no cadastro do Catarina TTS.");return;
    }
    std::string blockId,anchor;
    InsertSide side=InsertSide::Before;
    if(!resolveDrop(row,after,blockId,anchor,side))return;
    const auto block=std::find_if(timeline_.blocks().begin(),timeline_.blocks().end(),
        [&](const auto& b){return b.id==blockId;});
    if(block==timeline_.blocks().end() ||
       (block->type!=BlockType::Musical && block->type!=BlockType::Commercial)){
        QMessageBox::warning(this,"TTS","Selecione um bloco da GRADE ou do MAPA.");return;
    }
    const QString destination=block->type==BlockType::Commercial?"MAPA":"GRADE";
    // Uma escolha simples ao soltar o atalho: nao exige editar programa/prompt.
    QMessageBox choice(this);
    choice.setWindowTitle("Comando TTS no bloco "+destination);
    choice.setText("Como deseja preparar: "+entry.title+"?");
    choice.setInformativeText(entry.isHour
        ?"Hora Certa Google: geracao automatica perto da execucao, conforme o minuto real."
        :"Automatico gera a voz assim que o atalho entrar na programacao. Manual espera seu comando.");
    auto* automatic=choice.addButton("GERAR AUTOMATICO",QMessageBox::AcceptRole);
    auto* manualButton=choice.addButton("GERAR MANUALMENTE",QMessageBox::ActionRole);
    choice.addButton(QMessageBox::Cancel);
    choice.setDefaultButton(automatic);
    choice.exec();
    if(choice.clickedButton()!=automatic && choice.clickedButton()!=manualButton)return;
    const bool manualMode=choice.clickedButton()==manualButton;
    const auto previous=timeline_;const auto previousManual=manualBlockIds_;
    const QString uid=uniqueId();
    const QString normalOutput=toQt(catarina::ttsbridge::outputFile(toStd(ttsAudioDir()),toStd(uid)));
    // O modo faz parte do caminho salvo na GRADE: sobrevive a reinicializacoes,
    // copias da playlist e backups, sem mexer no motor nativo de Hora Certa.
    QString output=normalOutput;
    if(manualMode && output.endsWith(".wav",Qt::CaseInsensitive)){
        output.chop(4);
        output+=".manual.wav";
    }
    Item item{toStd(uid),toStd(entry.code),
        toStd("TTS • "+entry.title),toStd(output),ItemType::Tts,0};
    if(!timeline_.insertItem(blockId,std::move(item),anchor,side)){
        statusLabel_->setText("TTS: item NO AR ou historico protegido. Nenhuma insercao realizada.");return;
    }
    markManualBlock(blockId);
    if(!savePlan()){
        timeline_=previous;manualBlockIds_=previousManual;
        refreshPlaylist();
        QMessageBox::warning(this,"TTS nao salvo","Falha ao salvar a programacao. Insercao revertida.");return;
    }
    appendOccurrence("TTS_INSERIDO",entry.code+" | "+uid+
        (manualMode?" | MANUAL":" | AUTOMATICO"));
    refreshPlaylist();
    statusLabel_->setText("TTS "+entry.code+(manualMode
        ?" inserido em modo MANUAL. Clique direito no item e escolha Gerar voz TTS."
        :entry.isHour?" inserido. Hora Certa Google sera preparada proximo da execucao."
        :" inserido. Preparando voz automaticamente."));
    if(!manualMode)scanTtsJobs(true);
}

void MainWindow::scanTtsJobs(bool manual,const QString& onlyOccurrenceId){
    catarina::performance::Scope monitorScope(performanceMonitor_,catarina::performance::Operation::Tts,!manual);
    if(!ttsShortcuts_||!ttsWorker_||loading_||unsavedChanges_)return;
    if(!manual&&manualForecastTimer_&&manualForecastTimer_->isActive())return;
    ttsShortcuts_->reloadIfChanged();
    const QString exe=ttsShortcuts_->ttsExe();
    const QString catalog=ttsShortcuts_->catalogFile();
    const bool ready=QFileInfo(exe).isFile() && QFileInfo(catalog).isFile();
    if(!ready){
        if(manual)ttsShortcuts_->note("Abra ESTUDIO TTS, selecione um locutor e salve. Depois gere na GRADE.");
        return;
    }
    QFile catalogReader(catalog);
    if(!catalogReader.open(QIODevice::ReadOnly))return;
    const QByteArray catalogBytes=catalogReader.readAll();
    const QJsonObject catalogRoot=QJsonDocument::fromJson(catalogBytes).object();
    const QString catalogSha=QString::fromLatin1(QCryptographicHash::hash(
        catalogBytes,QCryptographicHash::Sha256).toHex());
    const auto config=catalogRoot.value("config").toObject();
    const QJsonObject modelSignature{{"modeloGemini",config.value("modeloGemini").toString("gemini-3.8-flash")},
        {"modeloGeminiTTS",config.value("modeloGeminiTTS").toString("gemini-3.8-flash-tts")}};
    // Limite real de processos; timer nao pode disparar dezenas de geracoes.
    if(ttsWorker_->runningCount()>=2)return;
    const QDateTime now=QDateTime::currentDateTime();
    const QDate lastDay=now.date().addDays(6);
    const auto current=timeline_.current();
    // Compute the exact near-term Hora Certa window once per scan, rather
    // than walking the entire schedule separately for every distant command.
    QHash<QString,qint64> hourEta;
    if(timeline_.hasStarted()&&current&&!programmedPause_&&!manuallyPaused_&&!fixedWaiting_){
        const qint64 remaining=airMix_&&airMix_->active()?airMix_->currentRemaining():
            (arPlayer_&&arPlayer_->duration()>0?arPlayer_->duration()-arPlayer_->position():-1);
        if(remaining>=0&&remaining<=300000){
            qint64 eta=remaining;
            int preceding=0;
            bool sawCurrent=false,blocked=false;
            const auto currentBlockId=timeline_.currentBlockId();
            const int maxAhead=std::clamp(QSettings().value("tts_fx/hour_lead_items",2).toInt(),1,3);
            for(const auto& candidateBlock:timeline_.blocks()){
                if(blocked)break;
                for(const auto& prev:candidateBlock.items){
                    if(!sawCurrent){if(prev.id==current->id)sawCurrent=true;continue;}
                    if(eta>300000){blocked=true;break;}
                    if(prev.type==ItemType::Tts)hourEta.insert(toQt(prev.id),eta);
                    if(candidateBlock.hardStart&&(!currentBlockId||candidateBlock.id!=*currentBlockId)){blocked=true;break;}
                    if(catarina::forecast::isPendingItem(prev))continue;
                    if(prev.type==ItemType::Pause||prev.type==ItemType::Track||prev.type==ItemType::Txt||
                       ++preceding>maxAhead){blocked=true;break;}
                    int duration=prev.durationSeconds;
                    if(duration<=0)duration=probedDurationSeconds_.value(QDir::cleanPath(toQt(prev.path)).toCaseFolded(),0);
                    if(duration<=0){blocked=true;break;}
                    eta+=qint64(duration)*1000;
                }
            }
        }
    }
    bool afterCurrent=!timeline_.hasStarted();
    int queued=0;
    for(const auto& block:timeline_.blocks()){
        const QDate date=QDate::fromString(toQt(block.date),"yyyy-MM-dd");
        for(std::size_t index=0;index<block.items.size();++index){
            const auto& item=block.items[index];
            if(current&&item.id==current->id){afterCurrent=true;continue;}
            if(!date.isValid()||date<now.date()||(date>lastDay&&onlyOccurrenceId.isEmpty()))continue;
            if(!afterCurrent||item.type!=ItemType::Tts||!toQt(item.code).startsWith("TTS_"))continue;
            const QString id=toQt(item.id),originalOut=toQt(item.path);
            QString out=originalOut;
            const bool manualMode=out.endsWith(".manual.wav",Qt::CaseInsensitive);
            if(!onlyOccurrenceId.isEmpty() && id!=onlyOccurrenceId)continue;
            if(manualMode && onlyOccurrenceId!=id && !ttsHourManualArmed_.contains(id)&&!ttsRefrainManualArmed_.contains(id))continue;
            TtsShortcuts::Entry e;
            if(!ttsShortcuts_->byCode(toQt(item.code),e)){
                if(manual)ttsShortcuts_->note("TTS "+toQt(item.code)+" nao encontrado. Atualize os atalhos TTS.");
                continue;
            }
            if(out.isEmpty()||QFileInfo(out).suffix().compare("wav",Qt::CaseInsensitive)!=0)continue;
            // REV6.5: o QProcess le o .job.json uma unica vez, mas a varredura
            // ocorre a cada 8s. Nunca sobrescrever o pedido de um gerador
            // ativo: senao o WAV/manifesto sao produzidos com a assinatura
            // anterior, enquanto a GRADE ja espera outra assinatura.
            if(ttsWorker_->running(id))continue;
            const bool explicitRefresh=manual && onlyOccurrenceId==id;
            if(!e.isHour&&!explicitRefresh){
                if(ttsItemReady(item,false)){
                    ttsRefrainManualArmed_.remove(id);ttsRetryAfter_.remove(id);ttsLastError_.remove(id);
                    continue;
                }
                // Preserve the old trio, but never freeze an invalid occurrence.
                // A new immutable revision is staged and published only after validation.
                if(ttsRetryAfter_.value(id)>now)continue;
                if(QFileInfo(originalOut+".json").exists()||QFileInfo(originalOut).exists()){
                    ttsLastError_.insert(id,ttsValidationIssue(item,false));
                    out=newTtsRevisionPath(item);
                    // Bound automatic recovery attempts, even if publication fails.
                    ttsRetryAfter_.insert(id,now.addSecs(900));
                }
            }
            if(explicitRefresh&&!e.isHour)out=newTtsRevisionPath(item);
            if(!explicitRefresh&&!e.isHour&&out==originalOut&&ttsRetryAfter_.value(id)>now)continue;
            const auto refrainCommand=catarina::ttsrefrain::registeredCommand(e.command,e.program);
            QJsonObject refrainBinding;
            if(refrainCommand.present){
                if(manualMode&&explicitRefresh){if(ttsRefrainManualArmed_.size()>=256)ttsRefrainManualArmed_.clear();ttsRefrainManualArmed_.insert(id);}
                if(!refrainCommand.valid||e.isHour){ttsRefrainManualArmed_.remove(id);ttsLastError_.insert(id,"@REFRAO: use um comando valido, fora da Hora Certa.");continue;}
                const auto song=catarina::ttsrefrain::musicNear(timeline_.blocks(),item.id,refrainCommand.previous);
                if(!song||song->path.empty()){ttsRefrainManualArmed_.remove(id);ttsLastError_.insert(id,"@REFRAO: musica de referencia nao encontrada.");continue;}
                const auto file=toQt(song->path);
                const auto folder=QDir(QFileInfo(storagePath()).absolutePath()).filePath("Refroes");
                refrainBinding=catarina::ttsrefrain::binding(*song,refrainCommand,folder);
                if(refrainBinding.isEmpty()){
                    const auto sig=catarina::refrain::stamp(file);
                    const auto range=catarina::ttsrefrain::selectedRange(file,refrainCommand);
                    const auto key=refrainKey(file);
                    QSettings prefs;
                    if(sig.isEmpty()||key.isEmpty()||(!range&&(prefs.value(key+"_disabled",false).toBool()||
                        prefs.value(key+"_auto_stamp").toString()==sig||refrainFailed_.contains(sig)))){
                        ttsRefrainManualArmed_.remove(id);ttsLastError_.insert(id,"@REFRAO: trecho indisponivel; revise marcadores.");continue;
                    }
                    if(ttsRetryAfter_.value(id)>now&&!explicitRefresh)continue;
                    if(!refrainBusy_&&!refrainInsertInProgress_&&!pendingRefrainJob_&&
                        (explicitRefresh||ttsRefrainManualArmed_.contains(id)||(!playlistEditingHold_&&now>=refrainQuietUntil_))){
                        startRefrainJob(file,range,[this,file,range,id](auto result){
                            if(!range)rememberRefrainAnalysis(file,result);
                            if(!result.complete&&result.error!="Cancelado."){
                                ttsRefrainManualArmed_.remove(id);ttsLastError_.insert(id,"@REFRAO: "+result.error);
                                ttsRetryAfter_.insert(id,QDateTime::currentDateTime().addSecs(60));
                            }
                        });
                        // Like background scans, an operator REFRÃO+ can preempt this job.
                        refrainAutomatic_=refrainBusy_;
                    }
                    if(manual)ttsShortcuts_->note("@REFRAO: preparando trecho; a locucao aguarda o audio.");
                    continue;
                }
            }
            // Uma locucao COMUM validada esta pronta. Nao reescrever o job
            // e nao pedir uma segunda sintese apenas por nova varredura,
            // estimativa de grade ou mudanca de relogio. Em Windows, substituir
            // um WAV pre-carregado por QMediaPlayer/Media Foundation tambem
            // pode falhar com arquivo em uso. Regerar somente se o cadastro
            // realmente invalidar a assinatura ou o operador pedir atualizar.
            if(!e.isHour && !explicitRefresh && ttsItemReady(item)){
                ttsRefrainManualArmed_.remove(id);ttsRetryAfter_.remove(id);
                ttsLastError_.remove(id);
                continue;
            }
            const bool permanent=!e.isHour &&
                e.command.value("validadeAudio").toString("diario")=="permanente";
            qint64 clockRemainingMs=0;
            if(e.isHour){
                // REV6.8: preparar 1 a 3 audios ANTES, a partir da ordem REAL
                // da Timeline e das duracoes restantes. Nao usar horario
                // programado, que pode estar atrasado. PAUSA e TRILHA em loop
                // tornam a previsao incerta e impedem preparacao prematura.
                if(manualMode && onlyOccurrenceId==id){
                    ttsHourManualArmed_.insert(id);
                    ttsRetryAfter_.remove(id);
                    if(manual)statusLabel_->setText(
                        "HORA CERTA: geracao manual solicitada; preparando pela sequencia da GRADE.");
                }
                const auto estimate=hourEta.constFind(id);
                if(estimate==hourEta.cend())continue;
                const qint64 eta=estimate.value();
                clockRemainingMs=eta;
                // REV6.5: se ja existe WAV + manifesto validos para o horario
                // previsto (tolerancia 2min), NUNCA reescrever .job.json.
                // Isso preserva o arquivo que o player pode ja ter precargado.
                if(!explicitRefresh && ttsItemReady(item,false)){
                    QFile saved(toQt(item.path)+".job.json");
                    if(saved.open(QIODevice::ReadOnly)){
                        const auto old=QJsonDocument::fromJson(saved.readAll()).object();
                        saved.close();
                        const auto spoken=QDateTime::fromString(
                            old.value("clockMinute").toString(),"yyyy-MM-dd HH:mm");
                        if(spoken.isValid() &&
                           qAbs(spoken.secsTo(now.addMSecs(eta)))<=120){
                            ttsRetryAfter_.remove(id);
                            ttsLastError_.remove(id);
                            continue;
                        }
                    }
                }
            }
            // Conteudo diario somente e gerado quando o operador renovou o
            // texto confirmado na data correspondente. Nao inventar noticias.
            const bool hasManualText=!e.command.value("textoManual").toString().trimmed().isEmpty();
            const bool hasPrompt=!e.command.value("prompt").toString().trimmed().isEmpty() ||
                !e.program.value("prompt").toString().trimmed().isEmpty();
            if(!catarina::ttspolicy::canGenerateContent(
                   e.command.value("validadeAudio").toString("diario").toStdString(),
                   e.command.value("dataTexto").toString().toStdString(),
                   date.toString("yyyy-MM-dd").toStdString(),
                   now.date().toString("yyyy-MM-dd").toStdString(),
                   hasManualText,hasPrompt,e.isHour)){
                if(manual && (onlyOccurrenceId.isEmpty() || onlyOccurrenceId==id)){
                    const QString reason=hasManualText?
                        "Texto manual antigo: atualize a fala de hoje no Estudio TTS.":
                        "Nao existe texto salvo nem prompt para gerar a fala deste bloco.";
                    ttsLastError_.insert(id,reason);
                    if(ttsShortcuts_)ttsShortcuts_->note("TTS "+e.title+": "+reason);
                }
                continue;
            }
            // Hora Certa estima o minuto de ENTRADA do proximo item. A GRADE
            // so autoriza ouvir se esse minuto ainda corresponder ao relogio
            // real quando a execucao efetivamente comecar.
            const QDateTime spokenAt=e.isHour
                ?QDateTime::currentDateTime().addMSecs(clockRemainingMs)
                :QDateTime::currentDateTime();
            QJsonObject context;
            context["PROGRAMA"]=e.programName;
            context["DATA_ISO"]=date.toString("yyyy-MM-dd");
            // Toda locucao (nao apenas a Hora Certa) pode falar a data atual.
            context["DATA_ATUAL"]=QLocale(QLocale::Portuguese,QLocale::Brazil)
                .toString(date,"dddd, d 'de' MMMM 'de' yyyy");
            // Hora Certa Google: minuto estimado de entrada na GRADE, nunca o
            // horario teorico do bloco. Audio valido somente no minuto real.
            // Hora atual disponivel em QUALQUER prompt: RECADOS, noticias,
            // abertura, previsao etc. A hora se fixa no primeiro job da
            // ocorrencia para nao invalidar o WAV a cada virada de minuto.
            const QString jobFile=out+".job.json";
            // A detached generator may already own this immutable request.
            QLockFile generationLock(QDir::cleanPath(QFileInfo(out).absoluteFilePath())+".generate.lock");
            generationLock.setStaleLockTime(0);
            if(!QDir().mkpath(QFileInfo(out).absolutePath())||!generationLock.tryLock(0))continue;
            QJsonObject previousJob;
            QFile earlierJob(jobFile);
            if(earlierJob.open(QIODevice::ReadOnly)){
                previousJob=QJsonDocument::fromJson(earlierJob.readAll()).object();
                earlierJob.close();
            }
            if(refrainCommand.present&&previousJob.value("context").toObject().value("REFRAO_BINDING").toObject()!=refrainBinding)
                ttsRetryAfter_.remove(id);
            // Ordinary pre-produced speech uses its scheduled block plus the
            // preceding nominal durations, never the wall clock at generation.
            qint64 plannedSeconds=qint64(block.minuteOfDay)*60;
            for(std::size_t k=0;k<index;++k)
                plannedSeconds+=qMax(0,block.items[k].durationSeconds);
            const QString currentTimeForSpeech=QTime(0,0).addSecs(int(plannedSeconds%86400)).toString("HH:mm");
            context["HORA_CERTA"]=e.isHour?spokenAt.time().toString("HH:mm"):currentTimeForSpeech;
            if(!e.isHour){
                if(explicitRefresh)
                    context["REGERACAO_MANUAL"]=QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
                else if(previousJob.value("dataReferencia").toString()==date.toString("yyyy-MM-dd") &&
                        previousJob.value("commandId").toString()==e.id){
                    const QString nonce=previousJob.value("context").toObject()
                        .value("REGERACAO_MANUAL").toString();
                    if(!nonce.isEmpty())context["REGERACAO_MANUAL"]=nonce;
                }
            }
            context["HORA_PROGRAMADA"]=currentTimeForSpeech;
            QString previousMusic,nextMusic;
            for(std::size_t k=0;k<block.items.size();++k){
                const auto& b=block.items[k];if(b.type!=ItemType::Music)continue;
                if(k<index)previousMusic=toQt(b.title);
                if(k>index&&nextMusic.isEmpty())nextMusic=toQt(b.title);
            }
            // Se a locucao estiver na fronteira de um bloco, buscar a musica
            // vizinha na ordem REAL da Timeline, sem inferir outro horario.
            if(previousMusic.isEmpty() || nextMusic.isEmpty()){
                bool sawTts=false;
                QString lastMusic;
                for(const auto& timelineBlock:timeline_.blocks()){
                    for(const auto& timelineItem:timelineBlock.items){
                        if(timelineItem.id==item.id){
                            sawTts=true;
                            if(previousMusic.isEmpty())previousMusic=lastMusic;
                            continue;
                        }
                        if(timelineItem.type!=ItemType::Music)continue;
                        if(!sawTts)lastMusic=toQt(timelineItem.title);
                        if(sawTts && nextMusic.isEmpty()){
                            nextMusic=toQt(timelineItem.title);
                            break;
                        }
                    }
                    if(sawTts && !nextMusic.isEmpty())break;
                }
            }
            // Music-only context relative to this occurrence and its civil day.
            // Before/after are scheduled order, NOT a claim of actual playback.
            QStringList beforeMusic,afterMusic,blockBefore,blockAfter;
            QStringList rankMusic;
            bool reached=false,insideRank=false;
            int rankAnchors=0,firstHalf=0;
            QString normalizedProgram=e.programName;
            normalizedProgram.remove(' ');
            const bool top10=normalizedProgram.compare("TOP10",Qt::CaseInsensitive)==0;
            for(const auto& dayBlock:timeline_.blocks()){
                if(dayBlock.date!=block.date)continue;
                for(const auto& candidate:dayBlock.items){
                    if(candidate.id==item.id)reached=true;
                    if(top10 && candidate.type==ItemType::Tts){
                        TtsShortcuts::Entry other;
                        if(ttsShortcuts_->byCode(toQt(candidate.code),other)&&
                           other.programName.compare(e.programName,Qt::CaseInsensitive)==0){
                            ++rankAnchors;
                            if(rankAnchors==2)firstHalf=int(rankMusic.size());
                            insideRank=rankAnchors<4;
                        }
                    }
                    if(candidate.type!=ItemType::Music||candidate.title.empty()||
                       candidate.path.empty()||!QFileInfo(toQt(candidate.path)).isFile())continue;
                    const QString name=toQt(candidate.title);
                    if(reached){
                        if(afterMusic.size()<25)afterMusic<<name;
                        if(dayBlock.id==block.id)blockAfter<<name;
                    }else{
                        beforeMusic<<name;
                        if(beforeMusic.size()>25)beforeMusic.removeFirst();
                        if(dayBlock.id==block.id)blockBefore<<name;
                    }
                    if(insideRank && rankMusic.size()<11)rankMusic<<name;
                }
            }
            previousMusic=beforeMusic.isEmpty()?QString{}:beforeMusic.last();
            nextMusic=afterMusic.isEmpty()?QString{}:afterMusic.first();
            context["MUSICA_ANTERIOR"]=previousMusic;
            context["PROXIMA_MUSICA"]=nextMusic;
            context["ULTIMAS_MUSICAS_LISTA"]=QJsonArray::fromStringList(beforeMusic);
            context["PROXIMAS_MUSICAS_LISTA"]=QJsonArray::fromStringList(afterMusic);
            context["MUSICAS_ANTERIORES_BLOCO"]=blockBefore.join(" | ");
            context["MUSICAS_PROXIMO_BLOCO"]=blockAfter.join(" | ");
            if(top10 && rankAnchors==4 && firstHalf==5 && rankMusic.size()==10){
                QStringList positions;
                for(int k=0;k<10;++k)positions<<QString::number(10-k)+" - "+rankMusic.at(k);
                context["TOP10_RANKING"]=positions.join(" | ");
                context["TOP10_10_A_6"]=positions.mid(0,5).join(" | ");
                context["TOP10_5_A_1"]=positions.mid(5,5).join(" | ");
                context["TOP10_CAMPEA"]=rankMusic.last();
            }
            // Toda variacao relevante altera a assinatura: o TTS nunca usa
            // WAV antigo quando o texto, voz ou musica anunciada mudarem.
            // Conteudo permanente nao muda so porque a data do relogio mudou.
            if(permanent){
                context["DATA_ISO"]="";
                context["HORA_PROGRAMADA"]="";
                if(!refrainCommand.present){context["MUSICA_ANTERIOR"]="";context["PROXIMA_MUSICA"]="";}
                for(const auto& key:{"ULTIMAS_MUSICAS_LISTA","PROXIMAS_MUSICAS_LISTA",
                    "MUSICAS_ANTERIORES_BLOCO","MUSICAS_PROXIMO_BLOCO","TOP10_RANKING",
                    "TOP10_10_A_6","TOP10_5_A_1","TOP10_CAMPEA"})context.remove(key);
            }
            if(refrainCommand.present)context["REFRAO_BINDING"]=refrainBinding;
            if(!e.isHour){
                const QString weatherPrompt=e.program.value("prompt").toString()+" "+e.command.value("prompt").toString()+" "+e.command.value("exemplo").toString();
                const auto currentWeather=CatarinaWeatherPrompt::snapshot();
                const auto oldWeather=previousJob.value("context").toObject();
                for(const auto& key:CatarinaWeatherPrompt::keys()){
                    if(!weatherPrompt.contains("{"+key+"}",Qt::CaseInsensitive))continue;
                    const bool reuse=!explicitRefresh && previousJob.value("dataReferencia").toString()==date.toString("yyyy-MM-dd") && previousJob.value("commandId").toString()==e.id && oldWeather.contains(key);
                    const QString oldValue=oldWeather.value(key).toString();
                    // Keep generated/in-flight occurrences stable; unavailable data can be filled on a later attempt.
                    // Today's observation is not tomorrow's forecast. Omit
                    // rather than announce stale temperature on a future day.
                    context[key]=date==now.date()?
                        ((reuse&&!oldValue.isEmpty() && (ttsWorker_->running(id)||ttsItemReady(item)))?oldValue:currentWeather.value(key).toString()):
                        QString{};
                }
            }
            const QJsonObject signatureSource{{"command",e.command},{"program",e.program},
                {"voice",e.voice},{"context",context},{"models",modelSignature}};
            const QString signature=QString::fromLatin1(QCryptographicHash::hash(
                QJsonDocument(signatureSource).toJson(QJsonDocument::Compact),QCryptographicHash::Sha256).toHex());
            QJsonObject job{{"commandId",e.id},{"occurrenceId",id},{"code",toQt(item.code)},{"outputPath",out},
                {"signature",signature},{"context",context},
                {"validadeAudio",permanent?"permanente":"diario"},
                {"dataReferencia",date.toString("yyyy-MM-dd")},
                {"isHour",e.isHour},
                {"clockMinute",e.isHour?spokenAt.toString("yyyy-MM-dd HH:mm"):QString{}},
                {"catalogPath",catalog},{"catalogSha256",catalogSha}};
            QDir().mkpath(QFileInfo(out).absolutePath());
            // Assinatura atual registrada antes de checar PRONTO.
            const QByteArray jobBytes=QJsonDocument(job).toJson(QJsonDocument::Compact);
            bool writeJob=true;
            QFile already(jobFile);
            if(already.open(QIODevice::ReadOnly)){
                writeJob=already.readAll()!=jobBytes;
                already.close(); // evitar bloqueio ao substituir no Windows
            }
            if(writeJob){
                QSaveFile jobOutput(jobFile);
                if(!jobOutput.open(QIODevice::WriteOnly)){
                    ttsLastError_.insert(id,"Nao foi possivel abrir pedido TTS: "+jobOutput.errorString());
                    continue;
                }
                if(jobOutput.write(jobBytes)!=jobBytes.size()){
                    const QString issue=jobOutput.errorString();
                    jobOutput.cancelWriting();
                    ttsLastError_.insert(id,"Nao foi possivel escrever pedido TTS: "+issue);
                    continue;
                }
                if(!jobOutput.commit()){
                    ttsLastError_.insert(id,"Nao foi possivel salvar pedido TTS: "+jobOutput.errorString());
                    continue;
                }
            }
            // Pre-escuta e cache podem aceitar uma voz do minuto PREVISTO,
            // mas o AR exige que o minuto coincida com o relogio de parede.
            if((!explicitRefresh && (ttsItemReady(item) ||
                (e.isHour && ttsItemReady(item,false)))) ||
               ttsWorker_->running(id))continue;
            if(out==originalOut && ttsRetryAfter_.value(id)>now && !manual)continue;
            if(queued>=std::max(0,2-ttsWorker_->runningCount()))break;
            ++queued;
            ttsShortcuts_->note("Gerando "+e.code+" — "+e.title+" (em segundo plano)");
            Item insertedItem=item;
            insertedItem.path=toStd(out);
            const bool revision=out!=originalOut;
            generationLock.unlock();
            ttsWorker_->start(exe,jobFile,id,[this,id,code=e.code,hour=e.isHour,insertedItem,originalOut,revision](bool processOk,const QString& detail){
                // Hora Certa pode estar pronta para o minuto FUTURO previsto.
                // Nao classificar como falha so porque o relogio ainda nao chegou.
                bool ok=processOk && (hour || ttsItemReady(insertedItem,false));
                if(ok&&revision){
                    auto staged=insertedItem;
                    QFile audio(toQt(staged.path));
                    if(audio.open(QIODevice::ReadOnly)&&audio.size()<=100*1024*1024){
                        staged.durationSeconds=ttsPcmSeconds(audio.readAll());
                        audio.close();
                    }else staged.durationSeconds=0;
                    ok=staged.durationSeconds>0&&publishTtsRevision(staged,originalOut);
                }
                ttsRefrainManualArmed_.remove(id);
                if(ok){
                    ttsLastError_.remove(id);
                    ttsHourManualArmed_.remove(id);
                    ttsRetryAfter_.remove(id);appendOccurrence("TTS_PRONTO",code+" | "+id);
                    if(airMix_ && airMix_->active()){
                        QString issue;if(!airMix_->refreshFuture(issue))appendOccurrence("TTS_PRÉ_CARGA",issue);
                    }
                }
                else {ttsHourManualArmed_.remove(id);
                      ttsRetryAfter_.insert(id,QDateTime::currentDateTime().addSecs(15*60));
                      const QString validation=processOk?ttsValidationIssue(insertedItem,false):QString();
                      ttsLastError_.insert(id,detail+(validation.isEmpty()?QString():" | "+validation));
                      appendOccurrence("TTS_ERRO",code+" | "+ttsLastError_.value(id));}
                if(ttsShortcuts_)ttsShortcuts_->note(detail);
                refreshPlaylist();
            });
        }
        if(queued>=std::max(0,2-ttsWorker_->runningCount()))break;
    }
}

void MainWindow::beginUpcomingDurationScan(){
    // Probe de metadados independente do AR; pausas nao bloqueiam leitura.
    if(scanningDurations_||durationProbe_||!durationProbeTimeout_)return;
    const auto current=timeline_.current();
    pendingDurations_.clear();durationIndex_=0;durationsFound_=0;
    bool afterCurrent=!timeline_.hasStarted()||!current;
    const qint64 now=QDateTime::currentMSecsSinceEpoch();
    QSet<QString> queued;
    for(const auto& block:timeline_.blocks()){
        for(const auto& item:block.items){
            if(!afterCurrent){if(item.id==current->id)afterCurrent=true;continue;}
            if(catarina::forecast::isPendingItem(item)||item.type==ItemType::Pause||item.type==ItemType::Txt||
               catarina::streaming::isItem(item)||item.durationSeconds>0||item.path.empty())continue;
            const QString path=QDir::cleanPath(toQt(item.path));
            const QString key=path.toCaseFolded();
            if(probedDurationSeconds_.value(key,0)>0||queued.contains(key)||
               now-autoDurationRetryAt_.value(key,0)<120000)continue;
            autoDurationRetryAt_.insert(key,now);queued.insert(key);
            pendingDurations_.emplace_back(item.id,path);
            if(pendingDurations_.size()>=8)break;
        }
        if(pendingDurations_.size()>=8)break;
    }
    if(pendingDurations_.empty())return;
    autoDurationScan_=true;scanningDurations_=true;
    advanceDurationScan();
}

void MainWindow::beginDurationScan(){
    if(scanningDurations_){statusLabel_->setText("Leitura de tempos em andamento.");return;}
    if(timeline_.hasStarted()||airMix_->active()||
       arPlayer_->playbackState()!=QMediaPlayer::StoppedState){
        QMessageBox::information(this,"Analisar tempos","Coloque o AR em STOP para analisar a duração dos arquivos.");return;
    }
    pendingDurations_.clear();durationIndex_=0;durationsFound_=0;
    for(const auto& b:timeline_.blocks())for(const auto& item:b.items){
        if(item.durationSeconds>0||item.type==ItemType::Pause||item.type==ItemType::Txt||item.path.empty())continue;
        const QFileInfo file(toQt(item.path));
        if(file.isFile()&&file.isReadable())pendingDurations_.emplace_back(item.id,file.absoluteFilePath());
    }
    if(pendingDurations_.empty()){
        statusLabel_->setText("Todos os arquivos disponiveis ja tem tempo, ou nao possuem metadados acessiveis.");return;
    }
    scanningDurations_=true;advanceDurationScan();
}
void MainWindow::advanceDurationScan(){
    if(!scanningDurations_)return;
    durationProbeTimeout_->stop();
    if(durationIndex_>=pendingDurations_.size()){
        finishDurationScan();return;
    }
    const auto& entry=pendingDurations_[durationIndex_];
    if(!autoDurationScan_)statusLabel_->setText(QString("ANALISANDO TEMPOS SEM AUDIO: %1/%2 — %3")
        .arg(durationIndex_+1).arg(static_cast<qulonglong>(pendingDurations_.size()))
        .arg(QFileInfo(entry.second).fileName()));
    if(durationProbe_)return;
    const QString bundled=QDir(QCoreApplication::applicationDirPath()).filePath("ffmpeg.exe");
    const QString exe=QFileInfo(bundled).isFile()?bundled:QStandardPaths::findExecutable("ffmpeg");
    if(exe.isEmpty()){
        appendOccurrence("DURACAO_PROBE","FFmpeg indisponivel; cache preservado.");
        finishDurationScan("FFmpeg indisponivel.");return;
    }
    auto* probe=new QProcess(this);
    durationProbe_=probe;durationProbeWaiting_=true;
    probe->setProcessChannelMode(QProcess::MergedChannels);
    // Each input gets its own process and completion identity. No decoder or
    // resampler is loaded into this interface for metadata extraction.
    connect(probe,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),this,
        [this,probe](int,QProcess::ExitStatus status){
            if(durationProbe_!=probe)return;
            const auto bytes=probe->readAll();
            const auto ms=status==QProcess::NormalExit?
                catarina::probe::durationMs(std::string_view(bytes.constData(),std::size_t(bytes.size()))):0;
            completeDurationProbe(probe,ms);
        });
    connect(probe,&QProcess::errorOccurred,this,[this,probe](QProcess::ProcessError error){
        if(durationProbe_==probe&&error==QProcess::FailedToStart)completeDurationProbe(probe,0);
    });
    durationProbeTimeout_->start(6000);
    // Intentionally no output: FFmpeg prints input metadata and exits.
    // Exit code 1 is expected for this metadata-only invocation.
    probe->start(exe,{"-hide_banner","-nostdin","-i",QFileInfo(entry.second).absoluteFilePath()});
}
void MainWindow::cancelDurationProbe(){
    if(durationProbeTimeout_)durationProbeTimeout_->stop();
    durationProbeWaiting_=false;
    auto* probe=durationProbe_;durationProbe_=nullptr;
    if(!probe)return;
    QObject::disconnect(probe,nullptr,this,nullptr);
    if(probe->state()!=QProcess::NotRunning)probe->kill();
    probe->deleteLater();
}
void MainWindow::completeDurationProbe(QProcess* probe,qint64 ms,bool terminate){
    if(probe!=durationProbe_||!scanningDurations_||!durationProbeWaiting_)return;
    durationProbeTimeout_->stop();
    durationProbe_=nullptr;durationProbeWaiting_=false;
    QObject::disconnect(probe,nullptr,this,nullptr);
    if(terminate&&probe->state()!=QProcess::NotRunning)probe->kill();
    if(probe->state()==QProcess::NotRunning)probe->deleteLater();
    else connect(probe,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),probe,&QObject::deleteLater);
    if(durationIndex_<pendingDurations_.size()&&ms>0&&ms<=86400000){
        const auto entry=pendingDurations_[durationIndex_];
        const int sec=int((ms+999)/1000);
        if(autoDurationScan_){
            const QString key=QDir::cleanPath(entry.second).toCaseFolded();
            if(!probedDurationSeconds_.contains(key))++durationsFound_;
            if(probedDurationSeconds_.value(key,0)!=sec)++probeDurationRevision_;
            probedDurationSeconds_.insert(key,sec);
            if(entry.first=="HORA_CERTA_PREVISAO")horaCertaClipDurationMs_.insert(key,ms);
        }else if(timeline_.updateItemDuration(entry.first,sec))++durationsFound_;
    }
    ++durationIndex_;
    QTimer::singleShot(0,this,[this]{if(scanningDurations_&&!durationProbe_)advanceDurationScan();});
}
void MainWindow::finishDurationScan(const QString& reason){
    if(!scanningDurations_)return;
    scanningDurations_=false;cancelDurationProbe();
    const int found=durationsFound_;
    const auto total=pendingDurations_.size();
    pendingDurations_.clear();durationIndex_=0;durationsFound_=0;
    const bool automatic=autoDurationScan_;
    autoDurationScan_=false;
    if(automatic){
        if(found>0){
            // Nunca escrever a grade no disco no instante de uma passagem de áudio.
            deferredAutoDurationSave_=true;
            refreshPlaylist();
            QTimer::singleShot(0,this,[this]{refreshEstimates();});
        }
        return;
    }
    const bool saved=found==0||savePlan();
    refreshPlaylist();
    statusLabel_->setText(saved
        ? QString("TEMPOS: %1 de %2 duracoes encontradas. %3").arg(found)
            .arg(static_cast<qulonglong>(total)).arg(reason)
        : QString("TEMPOS: falha ao salvar duracoes; confira o disco."));
}

QJsonObject MainWindow::recoveryCheckpoint() const {
    const auto current=timeline_.current();
    const auto upcoming=timeline_.upcoming();
    const bool playing=timeline_.hasStarted() &&
        ((arPlayer_ && arPlayer_->playbackState()==QMediaPlayer::PlayingState) || (streamFx_&&streamFx_->playing()) ||
          (airMix_ && airMix_->active()) || (horaMix_ && horaMix_->active()));
    const auto* remote=dynamic_cast<const RemoteAirMixSession*>(airMix_);
    return QJsonObject{{"em_ar",playing},
        {"motor_session",remote?remote->recoverySession():QString()},
        {"continuar",timeline_.hasStarted() && !recoveryHold_ &&
                     !manuallyPaused_ && !programmedPause_},
        {"item_atual",current?toQt(current->id):QString()},
        {"titulo_atual",current?toQt(current->title):QString()},
        {"proximo_item",upcoming?toQt(upcoming->id):QString()},
        {"bloco_atual",timeline_.currentBlockId()?toQt(*timeline_.currentBlockId()):QString()},
        {"posicao_ms",airMix_&&airMix_->active()?static_cast<double>(airMix_->currentPosition()):
            (arPlayer_?static_cast<double>(arPlayer_->position()):0.0)},
        {"arquivo_atual",current?toQt(current->path):QString()},
        {"placa_ar_id",QString::fromLatin1(arSelectedDeviceId_.toBase64())},
        {"geracao",dailyGeneration_},
        {"arquivo_operacional",storagePath()}};
}

bool MainWindow::restartFileQueueMatches(const QJsonArray& live,const std::vector<catarina::Item>& items,
        const std::vector<std::string>& blocks,QString& why) const{
    if(live.isEmpty()||std::size_t(live.size())!=items.size()||items.size()!=blocks.size()){
        why="Quantidade de ocorrências preparadas diverge da GRADE/MAPA.";return false;
    }
    for(qsizetype k=0;k<live.size();++k){
        const auto entry=live[k].toObject();const auto& item=items[std::size_t(k)];
        const int intro=backgroundIntroForItem(item.id);
        if(entry.value("id").toString()!=toQt(item.id)||entry.value("path").toString()!=toQt(item.path)||
           entry.value("code").toString()!=toQt(item.code)||
           entry.value("block").toString()!=toQt(blocks[std::size_t(k)])||
           entry.value("type").toInt(-1)!=int(item.type)||entry.value("introMs").toInt(-2)!=intro||
           !catarina::mix::recoverablePreparedFile(item.type,k==0,intro)){
            why="Ocorrência preparada diverge: "+toQt(item.title);return false;
        }
        if(item.type==ItemType::Tts&&!ttsItemReady(item,false)){
            why="TTS preparado inválido: "+toQt(item.title);return false;
        }
    }
    return true;
}

void MainWindow::offerRecoveryCheckpoint(const QJsonObject& checkpoint,const QString& reason,int attempt){
    const bool intentional=QCoreApplication::arguments().contains("--reiniciar-interface");
    if((!intentional&&!QCoreApplication::arguments().contains("--apos-falha-supervisionada")) ||
       checkpoint.value("fase").toString()!="ativo" ||
       !checkpoint.value("continuar").toBool(false) || timeline_.hasStarted())return;

    const QString previous=checkpoint.value("item_atual").toString();
    const QString next=checkpoint.value("proximo_item").toString();
    const QString generation=checkpoint.value("geracao").toString();
    const auto today=toStd(QDate::currentDate().toString("yyyy-MM-dd"));
    const auto nextId=toStd(next);
    const auto rejected=[&](const QString& why){
        appendOccurrence("RECUPERACAO_BLOQUEADA",reason+" | "+why);
        statusLabel_->setText("RECUPERACAO: "+why);
    };
    if(!arRouteReady()){
        rejected("saida AR indisponivel ou nao confirmada");return;
    }
    QString motorWhy,attachIssue;
    // Reconnect only to the exact session recorded by the crashed GUI,
    // matching date, output and all prepared occurrence descriptors.
    if(auto* remote=dynamic_cast<RemoteAirMixSession*>(airMix_)){
        const auto token=checkpoint.value("motor_session").toString();
        const bool routeMatches=checkpoint.value("placa_ar_id").toString()==QString::fromLatin1(arSelectedDeviceId_.toBase64());
        if(token.isEmpty())attachIssue="checkpoint sem sessao do motor";
        else if(generation!=dailyGeneration_)attachIssue="geracao da GRADE diverge do checkpoint";
        else if(!routeMatches)attachIssue="saida AR diverge do checkpoint";
        else {
            const auto snapshot=remote->inspectSurvivingSession(token,previous,arSelectedDeviceId_,motorWhy);
            if(!snapshot.value("ok").toBool()){
                attachIssue=motorWhy.isEmpty()?QString("motor nao confirmou a sessao"):motorWhy;
                appendOccurrence("RECUPERACAO_IPC",QString("tentativa %1 | %2").arg(attempt+1).arg(attachIssue));
                // The probe is read-only. A transition or transient IPC timeout
                // must not cause a second decoder to start.
                if(catarina::recovery::mayRetryAttach(attempt)){
                    statusLabel_->setText("MOTOR AR: reconexao em verificacao; AR protegido.");
                    QTimer::singleShot(1500,this,[this,checkpoint,reason,attempt]{
                        offerRecoveryCheckpoint(checkpoint,reason,attempt+1);
                    });
                    return;
                }
            }
            if(snapshot.value("ok").toBool()){
                const auto live=snapshot.value("live").toArray();
                const auto checkpointId=toStd(previous);
                const auto currentId=toStd(snapshot.value("current").toString());
                const bool sameDay=std::any_of(timeline_.blocks().begin(),timeline_.blocks().end(),
                    [&](const auto& b){return b.date==today&&std::any_of(b.items.begin(),b.items.end(),
                        [&](const auto& item){return item.id==checkpointId;});});
                if(!sameDay||live.isEmpty()||live.size()>qsizetype(catarina::mix::operationalReserveLimit)||!timeline_.startFromBeginning()){
                    rejected("sessão remota ativa, mas a ocorrência local não corresponde");return;
                }
                int count=0;
                while(timeline_.current()&&timeline_.current()->id!=checkpointId&&count++<100000)
                    if(!timeline_.next())break;
                const bool inStream=snapshot.value("stream").toBool();
                const bool inWait=snapshot.value("waitingFixed").toBool();
                const bool inClock=snapshot.value("clock").toBool();
                if(inStream||inWait||inClock){
                    if(inClock&&checkpointId!=currentId){
                        const auto probe=catarina::mix::clockBoundaryAfter(timeline_,checkpointId);
                        if(!probe||!probe->current()||probe->current()->id!=currentId||
                           snapshot.value("clockAfter").toString()!=previous){
                            timeline_.stop();rejected("entrada de comando remoto nao comprovada");return;
                        }
                        timeline_=*probe;
                    }
                    const auto current=timeline_.current();
                    const auto blockId=timeline_.currentBlockId();
                    bool valid=current&&blockId&&current->id==currentId&&(inClock||checkpointId==currentId);
                    QDateTime begin,end;
                    if(valid&&inClock){
                        valid=snapshot.value("clockBlock").toString()==toQt(*blockId);
                        if(valid&&snapshot.value("clockTts").toBool()){
                            valid=current->type==ItemType::Tts&&
                                snapshot.value("clockPath").toString()==toQt(current->path)&&
                                snapshot.value("clockCode").toString()==toQt(current->code)&&
                                catarina::motor_tts::jobMatches(toQt(current->path),toQt(current->id),toQt(current->code),
                                    toQt(today),snapshot.value("clockSignature").toString());
                        }else if(valid)valid=isHoraCertaItem(*current);
                    }else if(valid&&inStream){
                        const auto startMs=snapshot.value("streamStart").toInteger();
                        const auto endMs=snapshot.value("streamEnd").toInteger();
                        begin=QDateTime::fromMSecsSinceEpoch(startMs);
                        end=QDateTime::fromMSecsSinceEpoch(endMs);
                        valid=catarina::streaming::isItem(*current)&&
                            QUrl(toQt(current->path),QUrl::StrictMode).toString(QUrl::FullyEncoded)==snapshot.value("streamUrl").toString()&&
                            startMs>0&&endMs>QDateTime::currentMSecsSinceEpoch()&&endMs-startMs==qint64(current->durationSeconds)*1000;
                    }else if(valid){
                        const auto target=toStd(snapshot.value("waitingBlock").toString());
                        valid=!target.empty()&&snapshot.value("waitingAfter").toString()==previous&&
                            catarina::mix::rigidWaitPredecessor(timeline_,target)==checkpointId&&
                            snapshot.value("rigidDeadline").toInteger()>=QDateTime::currentMSecsSinceEpoch();
                    }
                    if(!valid||!remote->attachSurvivingSession(snapshot,arOutput_->device(),{*current},{*blockId},motorWhy)){
                        timeline_.stop();rejected("reconexao de streaming/FIXO nao comprovada: "+motorWhy);
                        refreshPlaylist();refreshNowPlaying();return;
                    }
                    if(inStream){
                        streamId_=previous;streamStart_=begin;streamEnd_=end;
                        streamConnected_=remote->streamConnected();streamFault_=false;
                    }
                    recoveryReady_=false;recoveryHold_=false;mixRevision_=timeline_.revision();
                    if(scanningDurations_)finishDurationScan("reconexao ao motor AR");
                    appendOccurrence("MOTOR_AR_RECONECTADO",previous+" | streaming/FIXO/comando preservado");
                    if(recoveryCheckpointWriter_)recoveryCheckpointWriter_();
                    refreshPlaylist();refreshNowPlaying();updateRds();tickFixedSchedule();
                    return;
                }
                std::vector<std::string> observed;
                const auto advanced=snapshot.value("advance").toArray();
                if(advanced.size()<=qsizetype(catarina::mix::operationalReserveLimit))for(const auto& cue:advanced)observed.push_back(toStd(cue.toString()));
                bool proven=false;
                if(snapshot.value("streamOrigin").toString()==previous&&!observed.empty()){
                    proven=observed.back()==currentId&&catarina::mix::verifiedStreamRecoveryAdvance(timeline_,observed);
                    if(proven)proven=timeline_.next();
                }else if(snapshot.value("clockOrigin").toString()==previous&&!observed.empty()){
                    proven=observed.back()==currentId&&catarina::mix::verifiedClockRecoveryAdvance(timeline_,observed);
                    if(proven)proven=timeline_.next();
                }else{
                    proven=!observed.empty()&&observed.back()==currentId&&
                        catarina::mix::verifiedRecoveryAdvance(timeline_,observed);
                }
                for(const auto& id:observed)if(backgroundIntroForItem(id)>=0)proven=false;
                if(!proven){
                    timeline_.stop();timeline_.clearQueuedIds();
                    rejected("avanço da sessão remota não comprovado");
                    refreshPlaylist();refreshNowPlaying();return;
                }
                for(std::size_t n=1;n<observed.size();++n)
                    if(!timeline_.next()){proven=false;break;}
                const auto window=catarina::mix::operationalWindow(timeline_,currentId,std::size_t(live.size()),true);
                bool valid=proven&&timeline_.current()&&timeline_.current()->id==currentId&&
                    window.items.size()==std::size_t(live.size());
                valid=valid&&restartFileQueueMatches(live,window.items,window.blockIds,motorWhy);
                std::vector<std::string> ids;
                if(valid)for(const auto& item:window.items)ids.push_back(item.id);
                if(!valid||!timeline_.protectQueuedIds(ids)||
                   !remote->attachSurvivingSession(snapshot,arOutput_->device(),window.items,window.blockIds,motorWhy)){
                    timeline_.stop();timeline_.clearQueuedIds();
                    rejected("sessão remota ativa, mas fila não reconciliada: "+motorWhy);
                    refreshPlaylist();refreshNowPlaying();return;
                }
                recoveryReady_=false;recoveryHold_=false;mixRevision_=timeline_.revision();
                if(scanningDurations_)finishDurationScan("reconexao ao motor AR");
                appendOccurrence("MOTOR_AR_RECONECTADO",previous+" -> "+toQt(currentId)+" | sessão preservada");
                if(recoveryCheckpointWriter_)recoveryCheckpointWriter_();
                refreshPlaylist();refreshNowPlaying();updateRds();
                tickFixedSchedule();
                if(remote->active()&&snapshot.value("reserveTail").toString().isEmpty()&&
                   remote->lastQueuedId()==snapshot.value("tail").toString().toStdString())
                    refillMixOnPlay(remote->lastQueuedId());
                statusLabel_->setText("MOTOR AR: interface reconectada à sessão existente.");
                return;
            }
        }
    }
    if(intentional){
        rejected("Reinicio da interface sem reconexao confirmada; nenhum segundo PLAY autorizado. "+attachIssue);
        return;
    }
    if(!attachIssue.isEmpty())appendOccurrence("RECUPERACAO_DIAGNOSTICO",attachIssue);
    if(!readyOperationalMotor(motorWhy)){rejected(motorWhy+" | reconexao: "+attachIssue);return;}
    const bool nextToday=!next.isEmpty() && std::any_of(timeline_.blocks().begin(),
        timeline_.blocks().end(),[&](const auto& b){
            return b.date==today && std::any_of(b.items.begin(),b.items.end(),
                [&](const auto& i){return i.id==nextId;});
        });
    const bool valid=nextToday && generation==dailyGeneration_ &&
        catarina::recovery::verifiedFollowingItem(timeline_,toStd(previous),nextId);
    if(!valid||!timeline_.startFromBeginning()){
        rejected("checkpoint nao corresponde a programacao de hoje");return;
    }
    int count=0;
    while(timeline_.current() && toQt(timeline_.current()->id)!=next && count++<100000){
        if(!timeline_.next())break;
    }
    if(!timeline_.current()||toQt(timeline_.current()->id)!=next){
        timeline_.stop();refreshPlaylist();refreshNowPlaying();
        rejected("nao foi possivel posicionar o proximo item");return;
    }
    recoveryReady_=false;
    recoveryHold_=false;
    if(scanningDurations_)finishDurationScan("recuperacao supervisionada do AR");
    appendOccurrence("RECUPERACAO_AUTOMATICA",reason+" | "+previous+" -> "+next);
    refreshPlaylist();refreshNowPlaying();
    // Uses the existing playback path, including date and hard-start checks.
    playCurrentOrSkip(QDate::currentDate().toString("yyyy-MM-dd"));
}

bool MainWindow::readyOperationalMotor(QString& why){
    if(auto* remote=dynamic_cast<RemoteAirMixSession*>(airMix_))return remote->readyForPlayback(why);
    // If a previous independent process survived the GUI, do not start
    // another local AR decoder on top of it.
    const auto folder=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)+"/MotorAR";
    if(!QFileInfo::exists(folder+"/motor.lock"))return true;
    QLockFile check(folder+"/motor.lock");check.setStaleLockTime(0);
    if(check.tryLock(0))return true;
    why="Motor AR independente ainda detém a saída. PLAY local bloqueado para evitar áudio duplo.";
    return false;
}

void MainWindow::positionAndPlay(const QString& requestedDate,int requestedMinute,
                                 const QString& expectedBlock,const QString& expectedItem) {
    const bool manualStart=requestedMinute>=0;
    if(manualStart && (!gradeIsStopped() || requestedDate!=QDate::currentDate().toString("yyyy-MM-dd"))){
        QMessageBox::warning(this,"Iniciar daqui","Use STOP e selecione um horário do dia atual.");return;
    }
    if(!CatarinaUsers::mayOperate()){
        QMessageBox::information(this,"Acesso restrito","Este operador não recebeu permissão para este comando.");return;
    }
    if(!arRouteReady()){
        statusLabel_->setText("PLAY BLOQUEADO: saída AR indisponível. Confirme o dispositivo em Áudio e saídas.");return;
    }
    QString motorWhy;
    if(!readyOperationalMotor(motorWhy)){statusLabel_->setText("PLAY BLOQUEADO: "+motorWhy);return;}
    recoveryHold_=false;
    if(scanningDurations_)finishDurationScan("varredura cancelada para iniciar o AR");
    if (recoveryReady_ && timeline_.hasStarted()) {
        if(QMessageBox::question(this,"Retomar transmissao apos falha",
           "Conferiu a saida AR, o transmissor e o proximo item?\n"
           "A proxima faixa sera iniciada AGORA, sem repetir a anterior.",
           QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
        recoveryReady_=false;
        const auto blockId=timeline_.currentBlockId();
        const auto today=toStd(QDate::currentDate().toString("yyyy-MM-dd"));
        if(!blockId || std::none_of(timeline_.blocks().begin(),timeline_.blocks().end(),
            [&](const auto& b){return b.id==*blockId && b.date==today;})){
            timeline_.stop();refreshPlaylist();refreshNowPlaying();
            statusLabel_->setText("RECUPERAÇÃO BLOQUEADA: data diferente de hoje. Pressione PLAY novamente.");
            return;
        }
        playCurrentOrSkip(QDate::currentDate().toString("yyyy-MM-dd"));
        return;
    }
    if (timeline_.hasStarted()) {
        if (programmedPause_ && timeline_.current() && timeline_.current()->type==ItemType::Txt){
            // TXT sem configuracao: tentar novamente apos o operador corrigir a mini playlist.
            programmedPause_=false;playCurrentOrSkip();
        }
        else if (programmedPause_) advanceNow();
        else if (airMix_->active() && airMix_->paused()) togglePause();
        else if (arPlayer_->playbackState() == QMediaPlayer::PausedState) togglePause();
        else statusLabel_->setText("Execução já posicionada. Use PRÓXIMO ou STOP antes de reposicionar.");
        return;
    }
    if(mixOnPlay_ && mixOnPlay_->isChecked()){
        QSettings settings;
        if(!settings.value("mixagem_r21c/primeiro_teste_confirmado",false).toBool()){
            const auto answer=QMessageBox::warning(this,"PRIMEIRO TESTE — MIXAGEM R21C",
                "A nova passagem com sobreposicao real sera executada no dispositivo de AR. "
                "Antes de colocar na transmissao, confira a placa de saida, o Mixer e "
                "o volume dos audios com o transmissor desconectado.\n\n"
                "Confirmar que voce vai realizar o primeiro teste com seguranca?",
                QMessageBox::Yes|QMessageBox::No,QMessageBox::No);
            if(answer!=QMessageBox::Yes)return;
            settings.setValue("mixagem_r21c/primeiro_teste_confirmado",true);
        }
    }
    if(unsavedChanges_){
        statusLabel_->setText("PLAY BLOQUEADO: programação não salva. Confira a GRADE/MAPA.");
        return;
    }
    auto now = QDateTime::currentDateTime();
    const auto date=toStd(now.date().toString("yyyy-MM-dd"));
    if(std::none_of(timeline_.blocks().begin(),timeline_.blocks().end(),
        [&](const auto& b){return b.date==date;}) && syncManaged_){
        checkExternalTxt(); // tenta reparar dia ausente; respeita conferencia de estabilidade
        now=QDateTime::currentDateTime();
    }
    const QString playDate=now.date().toString("yyyy-MM-dd");
    const int playMinute=manualStart?requestedMinute:now.time().hour()*60+now.time().minute();
    if(manualStart){
        const auto actual=timeline_.startBlockForTime(toStd(playDate),playMinute);
        const bool same=actual && toQt(*actual)==expectedBlock &&
            std::any_of(timeline_.blocks().begin(),timeline_.blocks().end(),[&](const auto& b){
                return b.id==*actual && !b.items.empty() && toQt(b.items.front().id)==expectedItem;
            });
        if(!gradeIsStopped() || requestedDate!=playDate || !same || unsavedChanges_){
            QMessageBox::warning(this,"Iniciar daqui","A programação mudou ou não está parada. Abra IR À HORA e confira o bloco novamente.");return;
        }
    }
    if (!timeline_.startAt(toStd(playDate),playMinute)) {
        statusLabel_->setText("PLAY BLOQUEADO: GRADE/MAPA de hoje ("+now.date().toString("dd/MM/yyyy")+
            ") sem itens. Confira os TXT; não será iniciado outro dia.");
        QMessageBox::warning(this,"Programação de hoje ausente",statusLabel_->text());
        return;
    }
    if(manualStart){
        clearPlaylistActivity();
        appendOccurrence("INICIAR_DAQUI",playDate+" "+QTime(playMinute/60,playMinute%60).toString("HH:mm")+" | "+expectedBlock);
        playlistFollowOnAir_=true;playlistManualDate_.clear();playlistManualMinute_=-1;
        playlistFocusBlockId_.clear();playlistHistoryItems_=catarina::kDefaultPlaylistHistoryItems;playlistAheadHours_=3;
    }
    missingItems_.clear();
    lastTriggeredFixedSlot_.clear();
    playCurrentOrSkip(playDate);
}

std::optional<std::int64_t> MainWindow::fixedMilliseconds(const catarina::Block& block) const {
    const auto now=QDateTime::currentDateTime();
    const auto ms=now.time().msecsSinceStartOfDay();
    return catarina::millisecondsUntilBlock(block,
        now.date().toString("yyyy-MM-dd").toStdString(),ms);
}

void MainWindow::editFixedRule(const std::string& id,int mode){
    if(!requireAdmin())return;
    int wait=-1;const bool localOverride=mode!=3;
    if(mode==2){bool ok=false;const QStringList choices={"Herdar padrão geral","15 segundos","30 segundos","1 minuto","2 minutos","3 minutos","5 minutos","Sempre aguardar o fim"};
        const auto selected=QInputDialog::getItem(this,"FIXO FLEXÍVEL","Tolerância do bloco",choices,0,false,&ok);if(!ok)return;
        const int values[]={-1,15,30,60,120,180,300,0};const auto idx=choices.indexOf(selected);if(idx<0)return;wait=values[idx];}
    if(!localOverride){for(const auto& b:timeline_.blocks())if(b.id==id){mode=b.hardStart?(b.flexibleStart?2:1):0;wait=-1;break;}}
    const auto now=QDateTime::currentDateTime();
    std::set<std::string> sealed;for(const auto& key:sealedBlockIds_)sealed.insert(toStd(key));
    auto before=timeline_;
    if(!timeline_.setFixedRule(id,mode!=0,mode==2,wait,toStd(now.date().toString("yyyy-MM-dd")),now.time().hour()*60+now.time().minute(),sealed,localOverride)){
        statusLabel_->setText("FIXO: somente blocos futuros não iniciados podem ser editados.");return;}
    if(!savePlan(true)){timeline_=std::move(before);statusLabel_->setText("FIXO: falha ao salvar. Regra anterior preservada.");return;}
    refreshPlaylist(true);refreshFixedIndicator();
    statusLabel_->setText("HORÁRIO ATUALIZADO — apenas no bloco selecionado. Para repetir, configure o TXT semanal.");
    if(!localOverride)checkExternalTxt(true);
}

bool MainWindow::finishPendingFixed(bool audioFinished){
    if(recoveryHold_)return false;
    if(audioFinished && !manuallyPaused_ && !loading_ && !unsavedChanges_ && fixedJournalUsable_ && !arDeviceNeedsConfirmation_ && !transitioning_){
        const auto now=QDateTime::currentDateTime();
        const auto due=catarina::nextFixedTarget(timeline_,toStd(now.date().toString("yyyy-MM-dd")),now.time().msecsSinceStartOfDay(),toStd(lastTriggeredFixedSlot_),recordedFixedSlots_,true);
        if(due && due->millisecondsUntil<=0){
            if(auto* remote=dynamic_cast<RemoteAirMixSession*>(airMix_);remote&&remote->ownsPreparedRigidStream(toQt(due->slotKey)))return true;
            fireFixedBlock(due->blockId,toQt(due->slotKey),true);return timeline_.currentBlockId() && *timeline_.currentBlockId()==due->blockId;}
        if(flexPendingBlock_.isEmpty()){
            const auto candidate=catarina::nextFixedTarget(timeline_,toStd(now.date().toString("yyyy-MM-dd")),now.time().msecsSinceStartOfDay(),toStd(lastTriggeredFixedSlot_),recordedFixedSlots_);
            if(candidate && candidate->flexible && candidate->millisecondsUntil<=0){flexPendingBlock_=toQt(candidate->blockId);flexPendingSlot_=toQt(candidate->slotKey);}
        }
    }
    if(flexPendingBlock_.isEmpty())return false;
    const auto active=timeline_.currentBlockId();
    const auto& blocks=timeline_.blocks();auto found=std::find_if(blocks.begin(),blocks.end(),[&](const auto& b){return toQt(b.id)==flexPendingBlock_;});
    if(!active || found==blocks.end() || found->id==*active || !found->hardStart || !found->flexibleStart || found->items.empty() || recordedFixedSlots_.contains(toStd(flexPendingSlot_)) || !timeline_.hasStarted()){
        flexPendingBlock_.clear();flexPendingSlot_.clear();return false;}
    const auto activePos=std::find_if(blocks.begin(),blocks.end(),[&](const auto& b){return b.id==*active;});
    if(activePos==blocks.end() || activePos>=found){flexPendingBlock_.clear();flexPendingSlot_.clear();return false;}
    const auto remaining=fixedMilliseconds(*found);if(!remaining || *remaining>0){flexPendingBlock_.clear();flexPendingSlot_.clear();return false;}
    const int wait=found->fixedWaitSeconds<0?std::clamp(QSettings().value("fixed/waitSeconds",120).toInt(),0,3600):found->fixedWaitSeconds;
    if(!catarina::flexibleMustFire(-*remaining,wait,audioFinished))return false;
    if(manuallyPaused_ || transitioning_ || unsavedChanges_ || arDeviceNeedsConfirmation_ || !fixedJournalUsable_)return false;
    const auto id=found->id;const auto slot=flexPendingSlot_;
    if(auto* remote=dynamic_cast<RemoteAirMixSession*>(airMix_);remote&&remote->ownsPreparedFlex(slot))return true;
    flexPendingBlock_.clear();flexPendingSlot_.clear();
    fireFixedBlock(id,slot,audioFinished);return timeline_.currentBlockId() && *timeline_.currentBlockId()==id;
}

// Envelope temporario do FIXO. Nao modifica nenhum ganho salvo, cache ou perfil FX.
void MainWindow::applyFixedFadeVolume(){
    const double master=arVolume_->value()/100.0;
    const double faded=master*fixedFadeGain_;
    const bool muted=arOutput_->isMuted();
    arOutput_->setVolume(catarina::filevolume::output(master,directVolumePercent_,fixedFadeGain_));
    auto* remote=dynamic_cast<RemoteAirMixSession*>(airMix_);
    const double mixVolume=remote&&remote->ownsFixedFade()?master:faded;
    airMix_->setMasterVolume(muted?0.:mixVolume);
    if(horaMix_)horaMix_->setMasterVolume(muted?0.0:mixVolume);
    if(streamFx_)streamFx_->setMaster(muted?0.0:faded);
    if(voiceBackground_)voiceBackground_->setMaster(faded,muted);
    updateProgrammedLeituraVolume(muted?0.0:faded);
}
void MainWindow::setFixedFadeGain(double gain){
    gain=std::clamp(gain,0.0,1.0);
    if(gain==fixedFadeGain_)return;
    fixedFadeGain_=gain;fixedFading_=gain<1.0;
    applyFixedFadeVolume();
    // Mais resolucao somente durante os 1,8 s da transicao.
    if(fixedTimer_)fixedTimer_->setInterval(fixedFading_?40:100);
}

void MainWindow::tickFixedSchedule() {
    catarina::performance::Scope monitorScope(performanceMonitor_,catarina::performance::Operation::Fixed);
    auto* remote=dynamic_cast<RemoteAirMixSession*>(airMix_);
    const auto clearRemoteGuard=[&]{
        if(remote&&remote->engineActive()){QString why;remote->syncRigidGuard({}, {},0,1.,why);
            remote->syncFlexGuard({}, {},0,0,1.,why);
            if(remote->clockMode()&&timeline_.current())remote->syncClockNext(toQt(timeline_.current()->id),{},why);
            else remote->syncClockPlan({},why);}
    };
    if(arDeviceNeedsConfirmation_ || !fixedJournalUsable_){clearRemoteGuard();setFixedFadeGain(1.0);return;}
    if(recoveryHold_ || !timeline_.hasStarted() || loading_ || unsavedChanges_ || manuallyPaused_ ||
       (programmedPause_ && !QSettings().value("fixed/programmedPause",true).toBool()) || transitioning_) {
        clearRemoteGuard();setFixedFadeGain(1.0);
        return;
    }
    const auto now=QDateTime::currentDateTime();
    // A prepared rigid target owns its boundary until the ordered event
    // arrives. Do not issue another guard/clock command while it is firing.
    if(remote&&remote->rigidHandoffDue(now.toMSecsSinceEpoch()))return;
    const auto rigid=catarina::nextFixedTarget(timeline_,toStd(now.date().toString("yyyy-MM-dd")),
        now.time().msecsSinceStartOfDay(),toStd(lastTriggeredFixedSlot_),recordedFixedSlots_,true);
    // RIGIDO: prepara a saida antes da hora; FLEXIVEL: somente antes do limite
    // de tolerancia, nunca antes da hora nominal. Nao altera o disparo.
    std::optional<std::int64_t> deadline;
    if(rigid)deadline=rigid->millisecondsUntil;
    if(remote&&remote->engineActive()){
        QString clockWhy;
        if(remote->clockMode()&&timeline_.current())remote->syncClockNext(toQt(timeline_.current()->id),clockContinuation(timeline_),clockWhy);
        else if(!remote->streamMode()&&!remote->waitingForFixed()&&!horaCertaActive_&&!programmedPause_)
            remote->syncClockPlan(cachedClockPreparation(remote->preparedLastId()),clockWhy);
        if(rigid&&rigid->millisecondsUntil>0){
            const auto found=std::find_if(timeline_.blocks().begin(),timeline_.blocks().end(),
                [&](const auto& b){return b.id==rigid->blockId;});
            if(found!=timeline_.blocks().end()&&found->date==toStd(now.date().toString(Qt::ISODate))){
                const QDateTime at(now.date(),QTime(found->minuteOfDay/60,found->minuteOfDay%60));
                QString why;QJsonObject prepared;
                // Arm either a validated time-bounded stream or ordinary audio.
                if(airMix_->active()&&!horaCertaActive_&&!programmedPause_&&
                   !found->items.empty()&&catarina::streaming::isItem(found->items.front())){
                    const auto& item=found->items.front();
                    const QUrl url(toQt(item.path),QUrl::StrictMode);
                    if(item.durationSeconds>0&&item.durationSeconds<=86400&&url.isValid()&&
                       !url.host().isEmpty()&&url.userInfo().isEmpty()&&(url.scheme()=="http"||url.scheme()=="https"))
                        prepared=QJsonObject{{"id",toQt(item.id)},{"after",toQt(catarina::mix::rigidWaitPredecessor(timeline_,found->id))},
                            {"url",url.toString(QUrl::FullyEncoded)},
                            {"end",at.addSecs(item.durationSeconds).toMSecsSinceEpoch()},
                            {"journal",QFileInfo(fixedJournalPath()).absoluteFilePath()}};
                    if(!prepared.isEmpty()){
                        auto probe=timeline_;
                        if(probe.jumpToFixedBlock(found->id))
                            prepared.insert("next",streamContinuation(probe,at.addSecs(item.durationSeconds)));
                    }
                }else if(airMix_->active()&&!horaCertaActive_&&!programmedPause_&&!found->items.empty()){
                    const auto audio=fixedAudioPreparation(found->id);
                    if(!audio.isEmpty())
                        prepared=QJsonObject{{"id",toQt(found->items.front().id)},
                            {"after",toQt(catarina::mix::rigidWaitPredecessor(timeline_,found->id))},
                            {"audio",audio},{"end",at.toMSecsSinceEpoch()+5000},
                            {"journal",QFileInfo(fixedJournalPath()).absoluteFilePath()}};
                }
                remote->syncRigidGuard(toQt(rigid->slotKey),toQt(rigid->blockId),at.toMSecsSinceEpoch(),
                    arOutput_->isMuted()?0.:arVolume_->value()/100.,why,prepared);
            }else clearRemoteGuard();
        }else if(!rigid){QString why;remote->syncRigidGuard({}, {},0,1.,why);}
        // Arm flexible audio before the nominal time, including unlimited wait.
        const auto candidate=catarina::nextFixedTarget(timeline_,toStd(now.date().toString(Qt::ISODate)),
            now.time().msecsSinceStartOfDay(),toStd(lastTriggeredFixedSlot_),recordedFixedSlots_);
        const auto flexId=!flexPendingBlock_.isEmpty()?flexPendingBlock_:
            (candidate&&candidate->flexible?toQt(candidate->blockId):QString());
        const auto flex=std::find_if(timeline_.blocks().begin(),timeline_.blocks().end(),
            [&](const auto& b){return !flexId.isEmpty()&&toQt(b.id)==flexId&&b.hardStart&&b.flexibleStart&&!b.items.empty();});
        QString why;
        if(flex!=timeline_.blocks().end()&&flex->date==toStd(now.date().toString(Qt::ISODate))){
            const int wait=flex->fixedWaitSeconds<0?std::clamp(QSettings().value("fixed/waitSeconds",120).toInt(),0,3600):flex->fixedWaitSeconds;
            const QDateTime at(now.date(),QTime(flex->minuteOfDay/60,flex->minuteOfDay%60));
            QJsonObject prepared;
            if(airMix_->active()&&!horaCertaActive_&&!programmedPause_){
                const auto audio=fixedAudioPreparation(flex->id);
                if(!audio.isEmpty())prepared=QJsonObject{{"audio",audio},{"journal",QFileInfo(fixedJournalPath()).absoluteFilePath()}};
            }
            remote->syncFlexGuard(toQt(flex->date+"|"+std::to_string(flex->minuteOfDay)),toQt(flex->id),
                at.toMSecsSinceEpoch(),wait,arOutput_->isMuted()?0.:arVolume_->value()/100.,why,prepared);
        }else remote->syncFlexGuard({}, {},0,0,1.,why);
    }
    if(!flexPendingBlock_.isEmpty()){
        for(const auto& block:timeline_.blocks())if(toQt(block.id)==flexPendingBlock_ && block.hardStart && block.flexibleStart && !block.items.empty()){
            const auto until=fixedMilliseconds(block);
            const int wait=block.fixedWaitSeconds<0?std::clamp(QSettings().value("fixed/waitSeconds",120).toInt(),0,3600):block.fixedWaitSeconds;
            if(until && *until<=0)deadline=catarina::fixedfade::earliest(deadline,catarina::fixedfade::flexibleDeadline(*until,wait));
            break;
        }
    }
    const bool audible=!fixedWaiting_ && (!programmedPause_ || programmedLeituraActive());
    setFixedFadeGain(catarina::fixedfade::gain(deadline,audible));
    if(rigid && rigid->millisecondsUntil<=0){flexPendingBlock_.clear();flexPendingSlot_.clear();fireFixedBlock(rigid->blockId,toQt(rigid->slotKey));return;}
    if(fixedWaiting_) {
        const auto active=timeline_.currentBlockId();
        if(!active)return;
        const auto& blocks=timeline_.blocks();
        const auto found=std::find_if(blocks.begin(),blocks.end(),[&](const auto& b){return b.id==*active;});
        if(found==blocks.end() || !found->hardStart){fixedWaiting_=false;playCurrentOrSkip();return;}
        const auto remaining=fixedMilliseconds(*found);
        if(remaining && *remaining<=0) {
            // Se dois FIXOS compartilham o minuto, somente o primeiro
            // dispara pelo relogio. O seguinte segue a ordem normal.
            const QString slot=toQt(found->date+"|"+
                std::to_string(found->minuteOfDay));
            if(!reserveFixedSlot(slot,toQt(found->id),"ESPERA_CONCLUIDA"))return;
            lastTriggeredFixedSlot_=slot;
            fixedWaiting_=false;
            playCurrentOrSkip();
            appendOccurrence("FIXO_LIBERADO",slot+" apos espera");
        }
        return;
    }
    if(!flexPendingBlock_.isEmpty()){
        if(finishPendingFixed(programmedPause_))return;
        if(!flexPendingBlock_.isEmpty())return;
    }
    const auto candidate=catarina::nextFixedTarget(timeline_,
        now.date().toString("yyyy-MM-dd").toStdString(),
        now.time().msecsSinceStartOfDay(),toStd(lastTriggeredFixedSlot_),recordedFixedSlots_);
    if(!candidate) return;
    if(candidate->millisecondsUntil<=0) {
        if(candidate->flexible && !programmedPause_){
            flexPendingBlock_=toQt(candidate->blockId);flexPendingSlot_=toQt(candidate->slotKey);
            // Remove apenas decks futuros; os que ja tocaram permanecem intactos.
            if(airMix_->active()&&!(remote&&remote->ownsPreparedFlex(flexPendingSlot_))){QString why;airMix_->refreshFuture(why);}
            statusLabel_->setText("FIXO FLEXÍVEL: aguardando término do áudio.");
            appendOccurrence("FIXO_FLEX_ESPERA",flexPendingSlot_);
        }else fireFixedBlock(candidate->blockId,toQt(candidate->slotKey),programmedPause_);
        return;
    }
    // Nenhuma alteracao da regra de disparo; o envelope acima termina no limite.

}

void MainWindow::fireFixedBlock(const std::string& id,const QString& slot,bool audioFinished,const QString& motorStreamId,
                                const std::vector<catarina::Item>& motorItems,const std::vector<std::string>& motorBlocks) {
    const bool adoptedStream=!motorStreamId.isEmpty();
    const bool adoptedAudio=!motorItems.empty();
    const bool adopted=adoptedStream||adoptedAudio;
    auto* remote=dynamic_cast<RemoteAirMixSession*>(airMix_);
    if(!adopted&&remote&&(remote->fixedStateUncertain()||
        remote->ownsPreparedRigidStream(slot)||remote->ownsPreparedFlex(slot)))return;
    if(recoveryHold_ || manuallyPaused_ || transitioning_ || !timeline_.hasStarted() || arDeviceNeedsConfirmation_ || unsavedChanges_ ||
       (programmedPause_&&!QSettings().value("fixed/programmedPause",true).toBool()))return;
    // Validar o salto ANTES do registro e ANTES de interromper o audio.
    // Registro duravel e gravado ANTES do corte: prioriza NAO repetir ao reiniciar.
    // Em queda exatamente neste instante, o operador encontra a reserva no historico.
    auto probe=timeline_;
    if(!probe.jumpToFixedBlock(id)){setFixedFadeGain(1.0);return;}
    if(adoptedStream){
        QString why;
        const auto item=probe.current();
        if(!remote||!remote->streamMode()||!item||toQt(item->id)!=motorStreamId||
           !catarina::streaming::isItem(*item)||
           !FixoJournal::matchesReservation(fixedJournalPath(),slot,toQt(id),"MOTOR_FIXO_STREAM",why)){
            appendOccurrence("FIXO_MOTOR_RECONCILIACAO",why);return;
        }
        recordedFixedSlots_.insert(toStd(slot));
    }else if(adoptedAudio){
        QString why;
        const auto first=probe.current();
        std::vector<std::string> ids;
        for(const auto& item:motorItems)ids.push_back(item.id);
        if(!remote||remote->streamMode()||!first||first->id!=ids.front()||
           motorBlocks.size()!=ids.size()||!probe.protectQueuedIds(ids)||
           !FixoJournal::matchesReservation(fixedJournalPath(),slot,toQt(id),"MOTOR_FIXO_AUDIO",why)){
            appendOccurrence("FIXO_MOTOR_RECONCILIACAO",why);return;
        }
        recordedFixedSlots_.insert(toStd(slot));
    }else if(!reserveFixedSlot(slot,toQt(id),"SALTO_FIXO")) {
        setFixedFadeGain(1.0);
        return;
    }
    // Registrar ocorrências que o salto realmente atravessa, sem excluí-las.
    const auto previous=timeline_.current();bool after=false;QStringList skipped;
    for(const auto& block:timeline_.blocks()){
        if(block.id==id)break;
        for(const auto& item:block.items){
            if(previous && item.id==previous->id){after=true;continue;}
            if(after)skipped.append(toQt(item.id));
        }
    }
    if(!timeline_.jumpToFixedBlock(id)) {
        appendOccurrence("FIXO_FALHA", "Salto falhou depois da reserva: "+slot);
        setFixedFadeGain(1.0);
        return;
    }
    if(previous && !audioFinished && !fixedWaiting_ && !programmedPause_){fixedInterrupted_.insert(toQt(previous->id));appendOccurrence("FIXO_INTERROMPIDO",toQt(previous->id));}
    for(const auto& skippedId:skipped)fixedSkipped_.insert(skippedId);
    if(!skipped.isEmpty())for(const auto& skippedId:skipped)appendOccurrence("FIXO_PULADO",skippedId);
    {QSettings settings;const auto key=QStringLiteral("fixed/history/")+QDate::currentDate().toString("yyyy-MM-dd");
        auto savedSkipped=settings.value(key+"/skipped").toStringList();savedSkipped.append(skipped);savedSkipped.removeDuplicates();settings.setValue(key+"/skipped",savedSkipped);
        if(previous&&!audioFinished&&!fixedWaiting_&&!programmedPause_){auto saved=settings.value(key+"/interrupted").toStringList();saved.append(toQt(previous->id));saved.removeDuplicates();settings.setValue(key+"/interrupted",saved);}
    }
    if(voiceBackground_)voiceBackground_->stopAll();
    pendingVoiceIntroId_.clear();pendingVoiceOutroId_.clear();pendingDirectAudioStart_.reset();
    flexPendingBlock_.clear();flexPendingSlot_.clear();programmedPause_=false;
    if(!adoptedStream)resetStreaming();
    else if(streamFx_){streamFx_->retire();streamFx_=nullptr;}
    // O FIXO tem precedencia: encerra a mini playlist imediatamente para
    // impedir que a trilha da LEITURA continue por cima do bloco seguinte.
    if(programmedLeituraActive()){
        appendOccurrence("LEITURA_INTERROMPIDA_FIXO",slot);
        cancelProgrammedLeitura();
    }
    if(!adopted&&airMix_->active())airMix_->stop();
    if(horaMix_ && horaMix_->active())horaMix_->stop();
    horaCertaActive_=false;horaCertaTrechos_.clear();horaCertaOcorrencia_.clear();
    horaCertaDeviceId_.clear();horaCertaNextItemId_.clear();horaCertaAdvancedToNext_=false;
    timeline_.clearQueuedIds();
    arPlayer_->stop();
    setFixedFadeGain(1.0);
    arOutput_->setVolume(catarina::filevolume::output(arVolume_->value()/100.0,directVolumePercent_));
    lastTriggeredFixedSlot_=slot;
    fixedWaiting_=false;
    if(adoptedAudio){
        std::vector<std::string> ids;
        for(const auto& item:motorItems)ids.push_back(item.id);
        if(!timeline_.protectQueuedIds(ids)){mixSessionFailed("FIXO motor: fila alterada");return;}
        mixRevision_=timeline_.revision();
    }
    sealThroughCurrentBlock();
    const bool saved=savePlan();
    if(adoptedStream){
        const auto block=std::find_if(timeline_.blocks().begin(),timeline_.blocks().end(),[&](const auto& b){return b.id==id;});
        const auto item=timeline_.current();
        if(block==timeline_.blocks().end()||!item)return;
        streamId_=motorStreamId;
        streamStart_=QDateTime(QDate::fromString(toQt(block->date),Qt::ISODate),QTime(block->minuteOfDay/60,block->minuteOfDay%60));
        streamEnd_=streamStart_.addSecs(item->durationSeconds);
        streamFault_=false;streamConnected_=remote->streamConnected();streamRetries_=0;
        streamFxEnabled_=false;streamNativeFallback_=false;streamFailureReason_.clear();
        appendOccurrence("FIXO_STREAM_MOTOR",slot+" | "+streamId_);
        if(recoveryCheckpointWriter_)recoveryCheckpointWriter_();
        refreshPlaylist();refreshNowPlaying();updateRds();
    }else if(adoptedAudio){
        appendOccurrence("FIXO_AUDIO_MOTOR",slot+" | "+toQt(motorItems.front().id));
        if(recoveryCheckpointWriter_)recoveryCheckpointWriter_();
        refreshPlaylist();refreshNowPlaying();updateRds();
    }else playCurrentOrSkip();
    appendOccurrence("FIXO_REPRODUCAO_SOLICITADA",slot+" — conferir arquivo e saida AR");
    if(saved) statusLabel_->setText("FIXO disparado: "+slot+" — sequência anterior encerrada");
    else statusLabel_->setText("FIXO DISPARADO, MAS SALVAMENTO FALHOU: verifique o disco! Sincronização suspensa.");
}

void MainWindow::recoverRemoteMixExit(const std::string& lastRemoteId){
    // No restart after STOP, intentional pause or invalid AR route.
    // Only a confirmed process exit reaches this handler.
    const auto current=timeline_.current();
    if(recoveryHold_||!timeline_.hasStarted())return;
    if(manuallyPaused_||programmedPause_||!current||current->id!=lastRemoteId||
       !arRouteReady()||unsavedChanges_||!fixedJournalUsable_){
        mixSessionFailed("Motor encerrado; cursor, pausa ou saída não permite recuperação automática.");return;
    }
    const auto now=QDateTime::currentMSecsSinceEpoch();
    while(!remoteFailureTimes_.isEmpty()&&
          (now-remoteFailureTimes_.front()>60000||now<remoteFailureTimes_.front()))
        remoteFailureTimes_.removeFirst();
    if(remoteFailureTimes_.size()>=3){
        recoveryHold_=true;
        mixSessionFailed("Limite de três recuperações em 60 segundos atingido. Verifique o motor.");
        return;
    }
    remoteFailureTimes_.append(now);
    const auto id=current->id;
    const auto* remote=dynamic_cast<RemoteAirMixSession*>(airMix_);
    const auto originalDuration=airMix_->currentDuration();
    const auto resumeOffset=remote&&remote->hasFreshAudiblePoint(id)&&
        backgroundIntroForItem(id)<0
        ?catarina::recovery::musicalResumeOffset(current->type,airMix_->currentPosition(),
            originalDuration,airMix_->millisecondsToNextCue(),remoteRetriedOccurrences_.contains(toQt(id)))
        :std::nullopt;
    const auto next=timeline_.upcoming();
    const auto nextId=next?next->id:std::string{};
    const auto day=toStd(QDate::currentDate().toString(Qt::ISODate));
    const auto generation=dailyGeneration_;
    const auto route=arSelectedDeviceId_;
    const auto serial=++remoteRecoverySerial_;
    timeline_.clearQueuedIds();
    if(voiceBackground_)voiceBackground_->stopAll();
    pendingVoiceIntroId_.clear();pendingVoiceOutroId_.clear();
    appendOccurrence("MOTOR_AR_QUEDA",toQt(id)+" | recuperação pelo sucessor verificado");
    statusLabel_->setText("MOTOR AR: falha detectada — recuperando sequência.");
    // Keep current cursor until FIXO and the verified successor are checked.
    // STOP, edits or another PLAY may invalidate this callback.
    QTimer::singleShot(250,this,[this,id,nextId,day,generation,route,serial,resumeOffset,originalDuration]{
        if(serial!=remoteRecoverySerial_||recoveryHold_||!timeline_.hasStarted())return;
        const auto cur=timeline_.current();
        if(!cur||cur->id!=id)return; // another operational command already moved the cursor
        if(airMix_->active())return;
        if(manuallyPaused_||programmedPause_||!arRouteReady()||arSelectedDeviceId_!=route||
           generation!=dailyGeneration_||day!=toStd(QDate::currentDate().toString(Qt::ISODate))||
           unsavedChanges_||!fixedJournalUsable_){
            mixSessionFailed("Recuperação cancelada: estado operacional mudou.");return;
        }
        // The live scheduler still owns FIXO; honor a due rigid/flexible
        // block before advancing through the normal sequence.
        if(finishPendingFixed(true))return;
        const auto block=timeline_.currentBlockId();
        const bool currentToday=block&&std::any_of(timeline_.blocks().begin(),timeline_.blocks().end(),
            [&](const auto& b){return b.id==*block&&b.date==day;});
        if(resumeOffset&&currentToday){
            remoteRetriedOccurrences_.insert(toQt(id));
            appendOccurrence("MOTOR_AR_RETOMADA_MUSICA",toQt(id)+" | posição útil "+QString::number(*resumeOffset)+" ms");
            if(startMixOnPlay(*resumeOffset,originalDuration)){
                if(recoveryCheckpointWriter_)recoveryCheckpointWriter_();
                refreshPlaylist();refreshNowPlaying();
                return;
            }
            if(!timeline_.hasStarted()||airMix_->active())return;
        }
        const auto upcoming=timeline_.upcoming();
        const bool sameDay=!nextId.empty()&&std::any_of(timeline_.blocks().begin(),timeline_.blocks().end(),
            [&](const auto& b){return b.date==day&&std::any_of(b.items.begin(),b.items.end(),
                [&](const auto& item){return item.id==nextId;});});
        if(!upcoming||upcoming->id!=nextId||!sameDay||
           !catarina::recovery::verifiedFollowingItem(timeline_,id,nextId)||!timeline_.next()){
            mixSessionFailed("Recuperação sem sucessor confirmado no dia atual.");return;
        }
        appendOccurrence("MOTOR_AR_RECUPERADO",toQt(id)+" -> "+toQt(nextId));
        if(recoveryCheckpointWriter_)recoveryCheckpointWriter_();
        playCurrentOrSkip(QDate::currentDate().toString(Qt::ISODate));
    });
}

void MainWindow::mixSessionFailed(const QString& why){
    ++remoteRecoverySerial_;
    recoveryHold_=true;
    if(recoveryCheckpointWriter_)recoveryCheckpointWriter_();
    if(voiceBackground_)voiceBackground_->stopAll();
    if(horaMix_&&horaMix_->active())horaMix_->stop();
    if(auto* remote=dynamic_cast<RemoteAirMixSession*>(airMix_);remote&&remote->engineActive())remote->stop();
    else if(airMix_->active())airMix_->stop();
    horaCertaActive_=false;horaCertaTrechos_.clear();horaCertaOcorrencia_.clear();
    horaCertaDeviceId_.clear();horaCertaNextItemId_.clear();horaCertaAdvancedToNext_=false;
    resetStreaming();
    timeline_.clearQueuedIds();
    arPlayer_->stop();
    timeline_.stop();
    manuallyPaused_=false;programmedPause_=false;
    pauseButton_->setText("Ⅱ PAUSAR");
    appendOccurrence("MIXAGEM_R21C_ERRO",why);
    refreshPlaylist();refreshNowPlaying();
    statusLabel_->setText("PLAYLIST COM TRANSICOES interrompida: "+why);
}

namespace {
QString operationalPathKey(const QString& path){
    if(path.isEmpty())return {};
    const auto absolute=QDir::isAbsolutePath(path)?path:QFileInfo(path).absoluteFilePath();
    return QDir::cleanPath(QDir::fromNativeSeparators(absolute)).toCaseFolded();
}
}
bool MainWindow::refreshOperationalCatalog(QString& error) const {
    const QFileInfo info(qtFileName(catalogDataFile()));
    const auto modified=info.lastModified();const auto size=info.size();
    if(operationalCatalogReady_&&modified==operationalCatalogModified_&&size==operationalCatalogSize_)return true;
    operationalCatalogReady_=false;operationalAliasesReady_=false;
    operationalCatalogEntries_.clear();operationalFirst_.clear();operationalLast_.clear();
    operationalAliasFirst_.clear();operationalAliasLast_.clear();
    catarina::catalog::Catalog catalog;std::string why;
    if(!catalog.load(catalogDataFile(),why)){error="Acervo: "+toQt(why);return false;}
    const QFileInfo after(qtFileName(catalogDataFile()));
    if(after.lastModified()!=modified||after.size()!=size){error="Acervo alterado durante a leitura.";return false;}
    operationalCatalogEntries_.reserve(static_cast<qsizetype>(catalog.records().size()));
    for(const auto& record:catalog.records()){
        const QString path=toQt(record.path),key=operationalPathKey(path);
        if(key.isEmpty())continue;
        const auto index=int(operationalCatalogEntries_.size());
        operationalCatalogEntries_.append({toQt(record.id),toQt(record.code),toQt(record.category),path});
        if(!operationalFirst_.contains(key))operationalFirst_.insert(key,index);
        operationalLast_.insert(key,index);
    }
    operationalCatalogModified_=modified;operationalCatalogSize_=size;operationalCatalogReady_=true;
    return true;
}
MainWindow::IndexedAudio MainWindow::operationalAudio(const QString& path,bool lastMatch) const {
    if(!operationalCatalogReady_||path.isEmpty())return {};
    const auto key=operationalPathKey(path);
    const auto& direct=lastMatch?operationalLast_:operationalFirst_;
    auto it=direct.constFind(key);
    if(it!=direct.cend())return operationalCatalogEntries_.at(it.value());
    // Caminhos alternativos (junctions/links): custo excepcional, uma vez
    // por versao do cadastro. Nunca varrer o disco para os caminhos normais.
    const auto canonical=QFileInfo(path).canonicalFilePath();
    if(canonical.isEmpty())return {};
    if(!operationalAliasesReady_){
        for(int index=0;index<operationalCatalogEntries_.size();++index){
            const auto resolved=QFileInfo(operationalCatalogEntries_.at(index).path).canonicalFilePath();
            if(resolved.isEmpty())continue;
            const auto normalized=operationalPathKey(resolved);
            if(!operationalAliasFirst_.contains(normalized))operationalAliasFirst_.insert(normalized,index);
            operationalAliasLast_.insert(normalized,index);
        }
        operationalAliasesReady_=true;
    }
    const auto& aliases=lastMatch?operationalAliasLast_:operationalAliasFirst_;
    const auto alias=aliases.constFind(operationalPathKey(canonical));
    return alias==aliases.cend()?IndexedAudio{}:operationalCatalogEntries_.at(alias.value());
}

bool MainWindow::loadMixData(std::vector<catarina::Item>& items,
    std::vector<catarina::mix::Profile>& rules,
    std::vector<std::optional<catarina::AudioMarkers>>& markers,QString& error) const {
    MixStore::State settings;
    if(!MixStore::load(MixStore::path(),settings,error))return false;
    if(!refreshOperationalCatalog(error))return false;
    const auto voiceCategory=[](QString category){
        category=category.toCaseFolded();
        return catarina::speech::voiceLabel(category);
    };
    catarina::catalog::FolderRegistry folderRegistry;
    std::string folderError;
    if(!folderRegistry.load(registeredFoldersFile(),folderError)){
        error="Pastas do Acervo: "+QString::fromStdString(folderError);return false;
    }
    QStringList voiceFolders;
    for(const auto& folder:folderRegistry.folders()){
        if(!voiceCategory(toQt(folder.category)))continue;
        QString root=QDir::cleanPath(toQt(folder.path)).toCaseFolded();
        if(!root.endsWith('/'))root+='/';
        voiceFolders.push_back(root);
    }
    MarkerStore::Records savedMarkers;
    if(!MarkerStore::load(MarkerStore::path(),savedMarkers,error))return false;
    const QSettings speechSettings;
    rules.clear();markers.clear();rules.reserve(items.size());markers.reserve(items.size());
    for(auto& item:items){
        const bool refrain=item.code=="REFRAO"&&item.type==ItemType::Other;
        const auto generatedTts=item.type==ItemType::Tts&&toQt(item.code).startsWith("TTS_",Qt::CaseInsensitive);
        const auto record=refrain?IndexedAudio{}:generatedTts?
            ([&]{auto it=operationalLast_.constFind(operationalPathKey(toQt(item.path)));return it==operationalLast_.cend()?IndexedAudio{}:operationalCatalogEntries_.at(it.value());})():
            operationalAudio(toQt(item.path),true);
        // Preservar a categoria e os marcadores individuais do cadastro.
        if(record.category=="TRILHA")item.type=ItemType::Track;
        const auto id=record.id;
        // Categoria LOCUCOES e independente de OUTROS: aplica-se inclusive
        // as gravacoes A/B, que nao precisam existir no Catalogo individual.
        // Override de audio permanente sempre prevalece sobre o global.
        const QString foldedPath=QDir::cleanPath(toQt(item.path)).toCaseFolded();
        bool voice=item.code=="AUTOLOC" || item.type==ItemType::Tts ||
                   voiceCategory(record.category);
        if(!voice)for(const QString& folder:voiceFolders){
            if(foldedPath.startsWith(folder)){voice=true;break;}
        }
        auto rule=(voice && (id.isEmpty() || !settings.overrides.contains(id)))
            ?settings.globals.locucao
            :(id.isEmpty()?catarina::mix::category(settings.globals,item.type):
                             MixStore::effective(settings,id,item.type));
        if(rule.style==catarina::mix::Style::Bridge){
            rule.style=catarina::mix::Style::Sequential;rule.overlapMs=0;
        }
        if((refrain&&toQt(item.path).endsWith("-F1.wav",Qt::CaseInsensitive))||isRefrainTts(item))
            rule={catarina::mix::Style::DryOverlap,catarina::refrain::fadeOutMs,0,0,0};
        rule.protectSpeech=!refrain&&!isRefrainTts(item)&&item.type!=ItemType::Track&&catarina::speech::enabled(toQt(item.path),voice,speechSettings);
        rules.push_back(rule);
        markers.push_back(catarina::speech::markers(!id.isEmpty()&&savedMarkers.contains(id)
            ?std::optional<catarina::AudioMarkers>{savedMarkers.value(id)}:std::nullopt,rule.protectSpeech));
    }
    return true;
}

bool MainWindow::isRefrainTts(const Item& item) const {
    if(item.type!=ItemType::Tts||!ttsShortcuts_)return false;
    TtsShortcuts::Entry e;
    return ttsShortcuts_->byCode(toQt(item.code),e)&&
        catarina::ttsrefrain::registeredCommand(e.command,e.program).present;
}

bool MainWindow::startMixOnPlay(qint64 recoveryOffsetMs,qint64 expectedUsefulDurationMs){
    if(!mixOnPlay_||!mixOnPlay_->isChecked()||airMix_->active())return false;
    const auto current=timeline_.current();
    if(!current || current->type==ItemType::Pause||catarina::streaming::isItem(*current))return false;
    // NO AR + proximo; mesmo quando ha apenas UM arquivo antes de PAUSA/FIXO,
    // aplica INICIO UTIL/FINAL UTIL atraves do motor de decks R21C.
    // Remote AR may carry a small descriptor reserve. Only two decoders
    // start immediately; the motor lazily prepares each following item.
    const bool independent=dynamic_cast<RemoteAirMixSession*>(airMix_)!=nullptr;
    auto future=catarina::mix::operationalWindow(timeline_,current->id,independent?catarina::mix::operationalReserveLimit:2,true);
    if(future.items.empty())return false;
    // Nao impedir o primeiro audio valido por causa de um arquivo FUTURO
    // ausente. Manter a barreira e a ordem; nunca saltar comandos ou
    // comerciais na pre-carga. O motor operacional trata a falta no cue.
    std::size_t playableCount=0;
    for(const auto& item:future.items){
        // Dynamic voice/TTS timing and BG still depend on the scheduler:
        // do not reserve them beyond the immediate next cue.
        if(independent && playableCount>=2 &&
           (item.type==ItemType::Tts||backgroundIntroForItem(item.id)>=0))break;
        // Dynamic refrain must be validated against the real playlist at its
        // entry, not locked into a decoder while the operator is editing.
        if(item.id!=current->id&&isRefrainTts(item))break;
        if(item.type==ItemType::Tts && !ttsItemReady(item))break;
        if(item.id!=current->id&&isRefrainTts(item))break;
        const QFileInfo f(toQt(item.path));
        if(!f.isFile()||!f.isReadable())break;
        ++playableCount;
    }
    if(!playableCount)return false;
    future.items.resize(playableCount);future.blockIds.resize(playableCount);
    std::vector<catarina::mix::Profile> rules;
    std::vector<std::optional<catarina::AudioMarkers>> markers;
    QString error;
    if(!loadMixData(future.items,rules,markers,error)){
        mixSessionFailed("Perfil de transicao/marker: "+error);return false;
    }
    for(std::size_t i=0;i<future.items.size();++i){
        if(future.items[i].type!=ItemType::Track)continue;
        const auto keep=i+1;
        future.items.resize(keep);future.blockIds.resize(keep);
        rules.resize(keep);markers.resize(keep);
        break;
    }
    std::vector<std::string> ids;
    for(const auto& item:future.items)ids.push_back(item.id);
    if(!timeline_.protectQueuedIds(ids))return false;
    mixRevision_=timeline_.revision();
    mixStarting_=true;
    const bool started=airMix_->start(future.items,rules,arOutput_->device(),
                                      arVolume_->value()/100.0,markers,future.blockIds,error,recoveryOffsetMs,expectedUsefulDurationMs);
    mixStarting_=false;
    if(!started){
        timeline_.clearQueuedIds();
        mixSessionFailed("Nao foi possivel iniciar a playlist continua: "+error);
        return false;
    }
    arPlayer_->stop();
    statusLabel_->setText(dynamic_cast<RemoteAirMixSession*>(airMix_)?"MOTOR AR INDEPENDENTE: sequência operacional em processo separado.":"MIXAGEM R21D: encaixes sem fade; TRILHA cadastrada toca em LOOP ate PROXIMO/STOP.");
    return true;
}

void MainWindow::refillMixOnPlay(const std::string& tailId,bool manual){
    if(!flexPendingBlock_.isEmpty())return;
    if(auto* remote=dynamic_cast<RemoteAirMixSession*>(airMix_);remote&&remote->clockMode())return;
    if(!airMix_->active() || (airMix_->lastQueuedIsLoopTrack()&&!manual))return;
    // Motor remoto: renovar a reserva de dados a cada extensao, mantendo
    // apenas um novo decoder em preparacao. Comandos manuais seguem unitarios.
    const bool independent=dynamic_cast<RemoteAirMixSession*>(airMix_)!=nullptr;
    auto future=catarina::mix::operationalWindow(timeline_,tailId,independent&&!manual?catarina::mix::operationalReserveLimit:1,false);
    // TRILHA em loop so pode ser ultrapassada por comando explicito.
    // A janela automatica a bloqueia; aqui coletamos o item imediatamente
    // seguinte, sem atravessar PAUSA, TXT ou bloco FIXO.
    if(manual && airMix_->lastQueuedIsLoopTrack()){
        future.items.clear();future.blockIds.clear();
        const auto upcoming=timeline_.upcoming();
        if(upcoming && !upcoming->path.empty() &&
           upcoming->type!=ItemType::Txt && upcoming->type!=ItemType::Pause && !catarina::streaming::isItem(*upcoming)){
            const auto currentBlock=timeline_.currentBlockId();
            for(const auto& block:timeline_.blocks())for(const auto& item:block.items){
                if(item.id!=upcoming->id)continue;
                if(block.hardStart && (!currentBlock || *currentBlock!=block.id))break;
                future.items.push_back(item);future.blockIds.push_back(block.id);
                break;
            }
        }
    }
    if(future.items.empty())return; // barreira: manter PAUSA, TXT, FIXO
    std::size_t playableCount=0;
    for(const auto& item:future.items){
        if(isRefrainTts(item))break; // revalidate at the entry through playCurrentOrSkip
        const bool dynamicVoice=item.type==ItemType::Tts||backgroundIntroForItem(item.id)>=0;
        if(independent&&playableCount>0&&dynamicVoice)break;
        if(item.type==ItemType::Tts && !ttsItemReady(item)){
            statusLabel_->setText("TTS futuro pendente: nao pre-carregar audio antigo.");
            break;
        }
        const QFileInfo f(toQt(item.path));
        if(!f.isFile()||!f.isReadable()){
            statusLabel_->setText("Arquivo futuro ausente; transicao ficara no proximo bloco seguro.");
            break;
        }
        ++playableCount;
        if(independent&&dynamicVoice)break; // dynamic voices remain single-item extensions
    }
    if(!playableCount)return;
    future.items.resize(playableCount);future.blockIds.resize(playableCount);
    std::vector<catarina::mix::Profile> rules;
    std::vector<std::optional<catarina::AudioMarkers>> markers;
    QString error;
    if(!loadMixData(future.items,rules,markers,error)){
        statusLabel_->setText("Nao foi possivel preparar a proxima sequencia: "+error);
        return;
    }
    if(!airMix_->append(future.items,rules,markers,future.blockIds,error,manual))
        statusLabel_->setText("Pre-carga adiada: "+error);
}

void MainWindow::refreshHoraCertaBanks(){
    if(clockIndexRunning_)return;
    clockIndexRunning_=true;
    auto* watcher=new QFutureWatcher<catarina::hora_certa::BankIndexes>(this);
    connect(watcher,&QFutureWatcherBase::finished,this,[this,watcher]{
        try{clockIndexes_=watcher->result();}catch(...){/* manter ultima fotografia */}
        clockIndexRunning_=false;watcher->deleteLater();
    });
    const auto path=registeredFoldersFile();
    watcher->setFuture(QtConcurrent::run([path]{
        catarina::catalog::FolderRegistry registry;std::string error;
        if(!registry.load(path,error))throw std::runtime_error(error);
        return catarina::hora_certa::indexBanks(registry);
    }));
}

bool MainWindow::isHoraCertaItem(const catarina::Item& item) const {
    // ID da insercao e o JSON operacional permanecem intactos.
    return catarina::forecast::isHoraCertaCommand(item);
}

void MainWindow::playCurrentOrSkip(const QString& initialDate) {
    if(arDeviceNeedsConfirmation_){statusLabel_->setText("PLAY BLOQUEADO: confirme a saída AR.");return;}
    QString motorWhy;
    if(!readyOperationalMotor(motorWhy)){
        statusLabel_->setText("PLAY BLOQUEADO: "+motorWhy);
        return; // do not start stream, direct audio or Hora Certa after uncertain remote stop
    }
    directVolumePercent_=100;
    resetStreaming();
    pendingDirectAudioStart_.reset();
    transitioning_ = false;
    fade_->stop();
    setFixedFadeGain(1.0);
    arOutput_->setVolume(catarina::filevolume::output(arVolume_->value()/100.0,directVolumePercent_));
    programmedPause_ = false;
    manuallyPaused_ = false;
    recoveryHold_=false;
    if(recoveryCheckpointWriter_)recoveryCheckpointWriter_();
    pauseButton_->setText("Ⅱ PAUSAR");
    // Limite para evitar recursão/travamento quando todos os arquivos estão ausentes.
    for (int tries=0; tries<=totalItems(); ++tries) {
        auto current = timeline_.current();
        if (!current) break;
        if(!initialDate.isEmpty()){
            const auto id=timeline_.currentBlockId();
            const bool sameDay=id && std::any_of(timeline_.blocks().begin(),timeline_.blocks().end(),[&](const auto& b){
                return b.id==*id && b.date==toStd(initialDate);
            });
            if(!sameDay){
                timeline_.stop();arPlayer_->stop();refreshPlaylist();refreshNowPlaying();
                statusLabel_->setText("PLAY BLOQUEADO: nenhum item disponível no dia de partida. Confira a programação.");
                return;
            }
        }
        sealThroughCurrentBlock();
        // Bloqueio de inicio antecipado: um bloco FIXO so toca na hora marcada.
        const auto currentBlock=timeline_.currentBlockId();
        if(currentBlock) for(const auto& block:timeline_.blocks()) {
            if(block.id!=*currentBlock || !block.hardStart || block.items.empty() ||
               block.items.front().id!=current->id)continue;
            const auto until=fixedMilliseconds(block);
            if(until && *until>0) {
                arPlayer_->stop();
                fixedWaiting_=true;
                currentLabel_->setToolTip("AGUARDANDO FIXO (!) — "+
                    QTime(block.minuteOfDay/60,block.minuteOfDay%60).toString("HH:mm"));
                statusLabel_->setText("AGUARDANDO BLOCO FIXO: entrada nao sera antecipada");
                refreshPlaylist();
                return;
            }
            if(until && !recordedFixedSlots_.contains(toStd(toQt(block.date+"|"+
                    std::to_string(block.minuteOfDay))))) {
                // Partida direta pelo operador no primeiro bloco do minuto
                // ou chegada natural: nao cortar o MAPA para o GRADE simultaneo.
                const QString slot=toQt(block.date+"|"+
                    std::to_string(block.minuteOfDay));
                if(!reserveFixedSlot(slot,toQt(block.id),"SEQUENCIA_NATURAL")) {
                    arPlayer_->stop(); fixedWaiting_=true;
                    statusLabel_->setText("FIXO: falha ao gravar registro, AR protegido.");
                    return;
                }
                lastTriggeredFixedSlot_=slot;
            }
            break;
        }
        fixedWaiting_=false;
        // Marcador recuperado do TXT: nao interpretar o token como comando
        // de voz/hora certa, nem tentar abrir arquivo sem caminho.
        if(catarina::forecast::isPendingItem(*current)) {
            missingItems_.insert(toQt(current->id));
            statusLabel_->setText("ITEM PENDENTE: "+toQt(current->code)+" — ignorado sem substituição");
            appendOccurrence("AUDIO_PENDENTE_TXT",toQt(current->code));
            if(!timeline_.next())break;
            continue;
        }
        if (current->type == ItemType::Pause) {
            arPlayer_->stop();
            programmedPause_ = true;
            currentLabel_->setToolTip("PAUSA PROGRAMADA — aguardando operador");
            pauseButton_->setText("▶ CONTINUAR");
            refreshPlaylist();
            return;
        }
        const QString path = toQt(current->path);
        if(catarina::streaming::isItem(*current)){
            if(!catarina::streaming::valid(*current)){
                statusLabel_->setText("STREAMING inválido — seguindo a programação.");
                if(!timeline_.next())break;continue;
            }
            beginStreaming(*current);return;
        }
        if(current->type==ItemType::Tts &&
           toQt(current->code).startsWith("TTS_",Qt::CaseInsensitive) && !ttsItemReady(*current)){
            // NUNCA tocar noticia ou locucao antiga. Um comando diario sem
            // WAV valido simplesmente nao toca; preservar o item na GRADE.
            const QString issue=ttsValidationIssue(*current);
            ttsLastError_.insert(toQt(current->id),issue);
            appendOccurrence("TTS_IGNORADO_SEM_AUDIO_ATUAL",toQt(current->code)+" | "+path+" | "+issue);
            statusLabel_->setText("TTS NAO TOCOU: "+toQt(current->code)+" | "+issue);
            if(!timeline_.next())break;
            continue;
        }
        if(isHoraCertaItem(*current)){
            // Nunca sortear o audio na carga: o relogio da parede e consultado
            // somente ao entrar no AR. Pacotes completos antes do primeiro play.
            if(airMix_->active())airMix_->stop();
            timeline_.clearQueuedIds();
            arPlayer_->stop();
            catarina::catalog::FolderRegistry voices;
            std::string error;
            if(!voices.load(registeredFoldersFile(),error)){
                statusLabel_->setText("HORA CERTA: cadastro indisponivel. "+QString::fromStdString(error));
                appendOccurrence("HORA_CERTA_PENDENTE",toQt(current->code)+" | "+QString::fromStdString(error));
                if(!timeline_.next())break;
                continue;
            }
            const auto now=QTime::currentTime();
            // Um comando HORA_CERTA sem voz explicita obedece ao locutor
            // cadastrado para o programa desse BLOCO, nao ao relogio atual.
            std::string voiceCommand=current->code;
            if(voiceCommand=="HORA_CERTA"){
                if(const auto curBlock=timeline_.currentBlockId()){
                    for(const auto& block:timeline_.blocks())if(block.id==*curBlock){
                        const auto programs=readRadioPrograms();
                        if(const auto* program=catarina::radio::findProgram(
                            programs,block.date,block.minuteOfDay)){
                            if(!program->horaVoiceCode.empty())
                                voiceCommand=program->horaVoiceCode;
                        }
                        break;
                    }
                }
            }
            const auto sequence=catarina::hora_certa::resolveIndexed(voices,clockIndexes_,voiceCommand,
                now.hour(),now.minute(),toStd(ultimaVozHoraCerta_),toStd(ultimaFraseHoraCerta_));
            if(!sequence.ok){
                missingItems_.insert(toQt(current->id));
                statusLabel_->setText("HORA CERTA ERRO: "+QString::fromStdString(sequence.error));
                appendOccurrence("HORA_CERTA_PENDENTE",toQt(current->code)+" | "+QString::fromStdString(sequence.error));
                if(!timeline_.next())break;
                continue;
            }
            horaCertaTrechos_.clear();
            for(const auto& clip:sequence.clips)horaCertaTrechos_.append(qtFileName(clip));
            ultimaVozHoraCerta_=QString::fromStdString(sequence.voiceCode);
            ultimaFraseHoraCerta_=sequence.hasIntro?horaCertaTrechos_.front():QString();

            // Os marcadores ja existentes no Acervo identificam INICIO UTIL,
            // FINAL UTIL e MIX SAIDA (ponto do sinal da vinheta). Sem um
            // marcador particular, a passagem e sequencial entre decks ja
            // pre-carregados, sem corte automatico de palavras.
            MarkerStore::Records stored;
            QString markReason;
            if(!MarkerStore::load(MarkerStore::path(),stored,markReason)){
                appendOccurrence("HORA_CERTA_MARCADORES_INDISPONIVEIS",markReason);
                stored.clear();
            }
            catarina::catalog::Catalog catalog;
            std::string catalogReason;
            const bool catalogueReady=catalog.load(catalogDataFile(),catalogReason);
            if(!catalogueReady){
                appendOccurrence("HORA_CERTA_ACERVO_INDISPONIVEL",QString::fromStdString(catalogReason));
            }
            std::vector<catarina::Item> clips;
            std::vector<catarina::mix::Profile> rules;
            std::vector<std::optional<catarina::AudioMarkers>> markers;
            std::vector<std::string> blockIds;
            for(int i=0;i<horaCertaTrechos_.size();++i){
                const QString path=horaCertaTrechos_.at(i);
                catarina::Item clip;
                clip.id=std::string("HCSEG|")+current->id+"|"+std::to_string(i);
                clip.code="HC_SEG";
                clip.title=toStd(QFileInfo(path).fileName());
                clip.path=toStd(path);
                clip.type=catarina::ItemType::Other;
                clips.push_back(std::move(clip));
                rules.push_back({catarina::mix::Style::DryOverlap,0,0,0,0});
                blockIds.push_back(current->id);
                std::optional<catarina::AudioMarkers> marked;
                if(catalogueReady){
                    const auto key=QDir::cleanPath(path).toCaseFolded();
                    QString record;
                    bool ambiguous=false;
                    for(const auto& r:catalog.records())if(
                        QDir::cleanPath(toQt(r.path)).toCaseFolded()==key){
                        if(!record.isEmpty()){ambiguous=true;break;}
                        record=toQt(r.id);
                    }
                    if(!ambiguous&&!record.isEmpty()&&stored.contains(record))
                        marked=stored.value(record);
                }
                markers.push_back(std::move(marked));
            }
            // MIX FINAL R21Z18B: ultimo MIN_YY -> proxima MUSICA por
            // perfil GLOBAL, ou pelo MIX SAIDA individual (prioridade).
            // Nunca antecipa HORA/MIN internos por padrao. Nao ultrapassa
            // PAUSA/TXT/MAPA/HORA CERTA nem o proximo bloco FIXO.
            MixStore::State mixSettings;
            QString mixReason;
            if(!MixStore::load(MixStore::path(),mixSettings,mixReason)){
                appendOccurrence("HORA_CERTA_MIX_GERAL_INDISPONIVEL",mixReason);
                // Sem um arquivo global legivel NAO publicar sequencia
                // de transicao com tempos falsos ou zerados por acidente.
                programmedPause_=true;
                pauseButton_->setText("▶ VERIFICAR HORA CERTA");
                statusLabel_->setText("HORA CERTA PARADA: ajuste de mixagem invalido. "+mixReason);
                appendOccurrence("HORA_CERTA_AGUARDANDO_CONFIGURACAO",horaCertaOcorrencia_+" | "+mixReason);
                refreshPlaylist();refreshNowPlaying();return;
            }
            horaCertaNextItemId_.clear();horaCertaAdvancedToNext_=false;
            const auto next=timeline_.upcoming();
            bool safeNextMusic=false;
            if(next){
                const auto currentBlock=timeline_.currentBlockId();
                const catarina::Block* outgoing=nullptr;
                const catarina::Block* incoming=nullptr;
                for(const auto& block:timeline_.blocks()){
                    if(currentBlock && block.id==*currentBlock)outgoing=&block;
                    if(std::any_of(block.items.begin(),block.items.end(),
                       [&](const auto& item){return item.id==next->id;}))incoming=&block;
                }
                safeNextMusic=outgoing && incoming &&
                    catarina::mix::horaCertaCanMixNext(*outgoing,*incoming,*next);
            }
            if(next && safeNextMusic &&
               !next->path.empty() && QFileInfo(toQt(next->path)).isReadable()){
                // Perfil pertence ao ultimo audio QUE TERMINA. A marca
                // individual MIN_YY/MIX SAIDA continuara prevalecendo.
                if(!rules.empty())rules.back()=mixSettings.globals.horaCerta;
                catarina::Item after=*next;
                clips.push_back(std::move(after));
                rules.push_back({catarina::mix::Style::DryOverlap,0,0,0,0});
                blockIds.push_back(current->id);
                std::optional<catarina::AudioMarkers> afterMarker;
                if(catalogueReady){
                    const auto key=QDir::cleanPath(toQt(next->path)).toCaseFolded();
                    QString record;bool ambiguous=false;
                    for(const auto& r:catalog.records())if(
                        QDir::cleanPath(toQt(r.path)).toCaseFolded()==key){
                        if(!record.isEmpty()){ambiguous=true;break;}
                        record=toQt(r.id);
                    }
                    if(!ambiguous&&!record.isEmpty()&&stored.contains(record))
                        afterMarker=stored.value(record);
                }
                markers.push_back(std::move(afterMarker));
                horaCertaNextItemId_=toQt(next->id);
            }
            horaCertaOcorrencia_=toQt(current->id);
            horaCertaDeviceId_=arOutput_->device().id();
            horaCertaIndex_=-1;
            horaCertaActive_=true;
            QString startError;
            if(!horaMix_->start(clips,rules,arOutput_->device(),
                    arOutput_->isMuted()?0.0:arVolume_->value()/100.0,
                    markers,blockIds,startError)){
                if(auto* remote=dynamic_cast<RemoteAirMixSession*>(airMix_);remote&&remote->engineActive()){
                    mixSessionFailed("Hora Certa: estado do motor AR incerto. "+startError);return;
                }
                horaCertaActive_=false;horaCertaTrechos_.clear();
                horaCertaOcorrencia_.clear();horaCertaDeviceId_.clear();horaCertaNextItemId_.clear();horaCertaAdvancedToNext_=false;
                appendOccurrence("HORA_CERTA_PENDENTE",
                    "Falha ao preparar os trechos: "+startError);
                statusLabel_->setText("HORA CERTA: "+startError);
                if(!timeline_.next())break;
                continue;
            }
            statusLabel_->setText(QString("HORA CERTA MIXADA: %1 — %2")
                .arg(ultimaVozHoraCerta_,now.toString("HH:mm")));
            appendOccurrence("HORA_CERTA_INICIADA",ultimaVozHoraCerta_+" | "+now.toString("HH:mm"));
            refreshPlaylist();refreshNowPlaying();return;
        }
        if(current->type==ItemType::Txt){
            // O TXT e uma barreira real de pre-carga: AR normal para antes
            // da janela, e a mini playlist assume a SAIDA AR selecionada.
            if(airMix_->active())airMix_->stop();
            timeline_.clearQueuedIds();
            arPlayer_->stop();
            const std::string capturedId=current->id;
            QString error;
            const bool started=beginProgrammedLeitura(this,path,arOutput_->device(),
                arOutput_->isMuted()?0.0:arVolume_->value()/100.0,
                [this,capturedId]{
                    if(!timeline_.hasStarted() || !timeline_.current() ||
                       timeline_.current()->id!=capturedId)return;
                    appendOccurrence("LEITURA_CONCLUIDA",toQt(capturedId));
                    advanceNow();
                },
                [this,capturedId]{
                    if(!timeline_.hasStarted() || !timeline_.current() ||
                       timeline_.current()->id!=capturedId)return;
                    appendOccurrence("LEITURA_INTERROMPIDA",toQt(capturedId));
                    stopOnAir(); // nunca avanca silenciosamente sem a vinheta de saida
                },error);
            if(!started){
                programmedPause_=true;
                pauseButton_->setText("▶ REABRIR LEITURA");
                statusLabel_->setText("LEITURA AGUARDANDO CONFIGURACAO: "+error);
                appendOccurrence("LEITURA_PENDENTE",toQt(capturedId)+" | "+error);
            }else{
                appendOccurrence("LEITURA_INICIADA",toQt(capturedId)+" | "+path);
                statusLabel_->setText("MINI PLAYLIST NO AR: acompanhe a janela da leitura.");
            }
            refreshPlaylist();refreshNowPlaying();
            return;
        }
        if (!QFileInfo(path).isFile() || !QFileInfo(path).isReadable()) {
            missingItems_.insert(toQt(current->id));
            statusLabel_->setText("ÁUDIO AUSENTE: " + toQt(current->code) + " — seguindo a playlist sem substituição");
            appendOccurrence("AUDIO_AUSENTE", toQt(current->code)+" "+toQt(current->path));
            if (!timeline_.next()) break;
            continue;
        }
        if(mixOnPlay_ && mixOnPlay_->isChecked() && !mixStarting_){
            if(startMixOnPlay()){
                // O primeiro cue do novo lote ja e o cursor atual. O callback
                // onCue o aceita sem avancar e nao agendava o redesenho: apos
                // LIDO/ENCERRAR a musica nova tocava mas o cartao AGORA
                // continuava com o TXT. Sincronizar no event loop, apos o PLAY,
                // sem tocar nos decks nem na logica de mixagem.
                QTimer::singleShot(0,this,[this]{
                    if(!timeline_.hasStarted())return;
                    refreshPlaylist();refreshNowPlaying();
                });
                return;
            }
            if(!timeline_.hasStarted())return; // falha critica: nunca seguir com salto
            if(dynamic_cast<RemoteAirMixSession*>(airMix_)){
                mixSessionFailed("Motor independente não aceitou o lote. Sem fallback local automático.");
                return;
            }
            statusLabel_->setText("Comando ou arquivo fora da fila de mixagem: reprodução segura preservada.");
        }
        const auto processed=catarina::processing::select(path,catarina::stampaudio::playbackFile(path));
        directVolumePercent_=processed.volume;
        arOutput_->setVolume(catarina::filevolume::output(arVolume_->value()/100.0,directVolumePercent_));
        directStampOriginal_=path;directStampSource_=processed.path;
        const QUrl source = QUrl::fromLocalFile(directStampSource_);
        arPlayer_->setSource(source);
        pendingDirectAudioStart_=*current;
        // Sem mixagem automatica, arquivo TRILHA explicitamente tipado tambem
        // deve permanecer repetindo ate o operador avancar ou parar.
        arPlayer_->setLoops(current->type==ItemType::Track?QMediaPlayer::Infinite:QMediaPlayer::Once);
        const auto bgIntro=backgroundIntroForItem(current->id);
        if(bgIntro>=0){
            beginBackgroundIntro(current->id);
            pendingVoiceIntroId_=toQt(current->id);
            // Na via direta, aguardar a vinheta de BG antes de disparar a
            // voz. O arquivo de voz e o ID da Playlist continuam os mesmos.
            QTimer::singleShot(bgIntro,this,[this,id=current->id]{
                if(pendingVoiceIntroId_!=toQt(id))return;
                pendingVoiceIntroId_.clear();
                if(!airMix_->active() && timeline_.current() && timeline_.current()->id==id){
                    beginBackgroundVoice(id);
                    arPlayer_->play();
                }
            });
        }else arPlayer_->play();
        refreshPlaylist();
        refreshNowPlaying();
        return;
    }
    arPlayer_->stop();
    refreshPlaylist();
    refreshNowPlaying();
    statusLabel_->setText("Fim da grade ou nenhum arquivo válido disponível. Não reiniciar automaticamente.");
}

void MainWindow::advance(bool withFade) {
    if(!CatarinaUsers::mayOperate()){
        QMessageBox::information(this,"Acesso restrito","Este operador não recebeu permissão para este comando.");return;
    }
    setFixedFadeGain(1.0);
    fixedWaiting_=false;
    if(!timeline_.hasStarted() || transitioning_)return;
    if(!streamId_.isEmpty()){advanceNow();return;}
    if(airMix_->active()){
        if(!withFade){advanceNow();return;}
        QString why;
        // Proximo ja decodificado: transicao imediata com fade-out EXCLUSIVO
        // do audio que sai. O deck entrante fica em volume integral.
        if(airMix_->manualNext(1800,why)){
            statusLabel_->setText("PRÓXIMO MANUAL: transição suave (1,8 s). "+why);
            return;
        }
        const auto lastId=airMix_->lastQueuedId();
        if(!lastId.empty() && timeline_.upcoming()){
            // Algumas trilhas em LOOP sao a ultima janela pre-carregada;
            // preparar o proximo de verdade, sem parar a trilha no ar.
            refillMixOnPlay(lastId,true);
            QString pending;
            if(airMix_->manualNext(1800,pending)){
                statusLabel_->setText("PRÓXIMO MANUAL: preparando a transição suave.");
                return;
            }
        }
        // Se o seguinte for PAUSA/FIXO/TXT, nao atravessar a barreira.
        // O ultimo audio faz fade-out e o motor executa a pausa ao terminar.
        QString barrier;
        if(airMix_->manualFadeToBarrier(1800,barrier)){
            statusLabel_->setText("PRÓXIMO: saída suave para PAUSA/FIXO/fim.");
            return;
        }
        statusLabel_->setText("PRÓXIMO seguro: "+why+" "+barrier+
            " — reprodução preservada, sem corte abrupto.");
        return;
    }
    // Fallback do player Qt individual: mantem fade-out legado para o modo
    // sem MIX AUTOMATICO, com as transicoes secas da playlist inalteradas.
    if(withFade && arPlayer_->playbackState()==QMediaPlayer::PlayingState &&
       arOutput_->volume()>0.01){
        transitioning_=true;fade_->setStartValue(arOutput_->volume());
        fade_->setEndValue(0.0);fade_->start();return;
    }
    advanceNow();
}

void MainWindow::advanceNow() {
    ++remoteRecoverySerial_;
    if(finishPendingFixed(true))return;
    resetStreaming();
    pendingVoiceIntroId_.clear();pendingVoiceOutroId_.clear();
    if(voiceBackground_ && timeline_.current())
        voiceBackground_->finishVoice(toQt(timeline_.current()->id));
    if(horaMix_ && horaMix_->active())horaMix_->stop();
    horaCertaActive_=false;horaCertaTrechos_.clear();horaCertaOcorrencia_.clear();horaCertaDeviceId_.clear();horaCertaNextItemId_.clear();horaCertaAdvancedToNext_=false;
    if (!timeline_.hasStarted()) return;
    cancelProgrammedLeitura();
    if(airMix_->active())airMix_->stop();
    timeline_.clearQueuedIds();
    fixedWaiting_=false;
    transitioning_ = false;
    fade_->stop();
    arPlayer_->stop();
    setFixedFadeGain(1.0);
    arOutput_->setVolume(catarina::filevolume::output(arVolume_->value()/100.0,directVolumePercent_));
    programmedPause_ = false;
    if (!timeline_.next()) {
        refreshPlaylist();
        refreshNowPlaying();
        statusLabel_->setText("GRADE ENCERRADA: nenhuma reinicialização automática");
        return;
    }
    playCurrentOrSkip();
}

void MainWindow::requestStopOnAir(){
    if(!CatarinaUsers::mayStop()){
        QMessageBox::information(this,"Acesso restrito","Este operador não recebeu permissão para este comando.");return;
    }
    const bool onAir=timeline_.hasStarted() ||
        (arPlayer_ && arPlayer_->playbackState()!=QMediaPlayer::StoppedState) ||
        (airMix_ && airMix_->active()) || programmedLeituraActive() || horaCertaActive_;
    if(!onAir){statusLabel_->setText("AR ja esta parado.");return;}
    if(QMessageBox::warning(this,"CONFIRMAR STOP AR",
        "Esta acao vai INTERROMPER A PROGRAMACAO NO AR imediatamente.\n\n"
        "Deseja realmente parar a transmissao?",
        QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes){
        statusLabel_->setText("STOP AR cancelado: programacao preservada.");return;
    }
    stopOnAir();
}

void MainWindow::stopOnAir() {
    ++remoteRecoverySerial_;
    // Commit the deliberate STOP before touching the decoder: if stopping
    // itself triggers a crash, a stale playing checkpoint must not restart AR.
    recoveryHold_=true;
    if(recoveryCheckpointWriter_)recoveryCheckpointWriter_();
    flexPendingBlock_.clear();flexPendingSlot_.clear();
    resetStreaming();
    pendingDirectAudioStart_.reset();
    recoveryReady_=false;
    pendingVoiceIntroId_.clear();pendingVoiceOutroId_.clear();
    if(voiceBackground_)voiceBackground_->stopAll();
    if(horaMix_ && horaMix_->active())horaMix_->stop();
    horaCertaActive_=false;horaCertaTrechos_.clear();horaCertaOcorrencia_.clear();horaCertaDeviceId_.clear();horaCertaNextItemId_.clear();horaCertaAdvancedToNext_=false;
    cancelProgrammedLeitura();
    if(mixUiUpdateTimer_ && mixUiUpdateTimer_->isActive()){
        mixUiUpdateTimer_->stop();
        if(timeline_.hasStarted())sealThroughCurrentBlock();
    }
    if(airMix_->active())airMix_->stop();
    timeline_.clearQueuedIds();
    fixedWaiting_=false;
    lastTriggeredFixedSlot_.clear();
    transitioning_ = false;
    fade_->stop();
    arPlayer_->stop();
    setFixedFadeGain(1.0);
    arOutput_->setVolume(catarina::filevolume::output(arVolume_->value()/100.0,directVolumePercent_));
    timeline_.stop();
    if(scanningDurations_ && autoDurationScan_)finishDurationScan("AR parado");
    if(deferredAutoDurationSave_){
        // Aplicar resultados da leitura apenas depois do STOP, com os decks parados.
        std::vector<std::pair<std::string,int>> updates;
        for(const auto& block:timeline_.blocks())for(const auto& item:block.items){
            if(item.durationSeconds>0||item.path.empty())continue;
            const auto key=QDir::cleanPath(toQt(item.path)).toCaseFolded();
            const int secs=probedDurationSeconds_.value(key,0);
            if(secs>0)updates.emplace_back(item.id,secs);
        }
        for(const auto& entry:updates)timeline_.updateItemDuration(entry.first,entry.second);
        if(savePlan())deferredAutoDurationSave_=false;
    }
    programmedPause_ = false;
    manuallyPaused_ = false;
    pauseButton_->setText("Ⅱ PAUSAR");
    refreshPlaylist();
    refreshNowPlaying();
    statusLabel_->setText("AR PARADO pelo operador");
    updateRds(true); // substituicao imediata, sem texto de musica parada
}

void MainWindow::attemptAutomaticBackup(bool manual){
    catarina::performance::Scope monitorScope(performanceMonitor_,catarina::performance::Operation::BackupSchedule,!manual);
    if(automaticBackupBusy_)return;
    QSettings s;
    const QString destination=s.value("backup/destino").toString().trimmed();
    if(destination.isEmpty()){
        if(manual)QMessageBox::information(this,"Configurar backup",
            "Escolha primeiro a pasta de destino em Ajustes > Sistema e Backup.");
        return;
    }
    if(!manual && !s.value("backup/ativo",false).toBool())return;
    const int interval=std::clamp(s.value("backup/intervalo_min",60).toInt(),15,1440);
    const auto last=s.value("backup/ultimo_sucesso_utc").toDateTime();
    if(!manual && last.isValid() && last.secsTo(QDateTime::currentDateTimeUtc())<interval*60)return;
    if(!manual&&legacyMirror_.busy())return;
    if(!flushLegacyMirror())return;
    automaticBackupBusy_=true;
    const QString appData=QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    const QString localData=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    const QString grade=s.value("txt/gradeFolder").toString();
    const QString mapa=s.value("txt/mapaFolder").toString();
    const QString rds=QDir(QCoreApplication::applicationDirPath()).filePath("RDS");
    const int retention=std::clamp(s.value("backup/retencao",10).toInt(),2,60);
    QPointer<MainWindow> safe(this);
    QThreadPool::globalInstance()->start([safe,destination,appData,localData,grade,mapa,rds,retention,manual]{
        const auto result=CatarinaBackup::create(destination,appData,localData,grade,mapa,rds,!manual);
        if(result.ok)CatarinaBackup::pruneVerified(destination,retention);
        if(!safe)return;
        QMetaObject::invokeMethod(safe.data(),[safe,result,manual]{
            if(!safe)return;
            safe->automaticBackupBusy_=false;
            if(result.ok){
                QSettings().setValue("backup/ultimo_sucesso_utc",QDateTime::currentDateTimeUtc());
                safe->statusLabel_->setText(QString("BACKUP R21Z18: %1 arquivos de dados verificados; sem MP3/WAV.")
                    .arg(result.copied));
                if(manual)QMessageBox::information(safe,"BACKUP CONCLUIDO",
                   QString("%1 arquivos de dados copiados e SHA-256 verificados.\n\n%2\n\n"
                     "MP3/WAV nao incluidos.").arg(result.copied).arg(result.directory));
            }else{
                safe->statusLabel_->setText("BACKUP NAO CONCLUIDO: "+result.error);
                if(manual)QMessageBox::warning(safe,"BACKUP NAO CONCLUIDO",result.error);
            }
        },Qt::QueuedConnection);
    });
}

void MainWindow::backupNow(){
    if(!requireAdmin())return;
    QString destination=QSettings().value("backup/destino").toString();
    if(destination.isEmpty())destination=QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)+
        "/Catarina Automacao FM/Backups";
    const QString chosen=QFileDialog::getExistingDirectory(this,"Escolha a pasta para o BACKUP SEM AUDIOS",
        destination,QFileDialog::ShowDirsOnly|QFileDialog::DontResolveSymlinks);
    if(chosen.isEmpty())return;
    QSettings().setValue("backup/destino",chosen);
    attemptAutomaticBackup(true);
}

void MainWindow::refreshInterfaceWithoutStoppingAudio(){
    // NAO e reinicio de processo; motor AR e timeline permanecem vivos.
    // Reiniciar o EXE exigiria motor de audio independente + IPC.
    if(!CatarinaUsers::mayOperate())return;
    if(libraryPanel_)libraryPanel_->refreshRegistrations(true);
    if(refreshSettingsFolders_)refreshSettingsFolders_();
    if(quickBoard_)quickBoard_->update();
    refreshPlaylist();
    statusLabel_->setText("INTERFACE ATUALIZADA — audio AR e playlist mantidos.");
}

void MainWindow::requestInterfaceRestart(){
    // Every refusal must be visible and durable. Do not interrupt AR
    // merely to display an error; use a modeless operator notice.
    const auto refused=[this](const QString& why){
        const QString message="REINÍCIO NÃO EFETUADO: "+why;
        statusLabel_->setText(message);statusLabel_->show();
        appendOccurrence("INTERFACE_REINICIO_BLOQUEADO",why);
        auto* notice=new QMessageBox(QMessageBox::Information,"Reinício da interface",why,QMessageBox::Ok,this);
        notice->setAttribute(Qt::WA_DeleteOnClose);notice->setModal(false);notice->show();
    };
    if(!CatarinaUsers::mayOperate()){refused("Usuário sem permissão para operar.");return;}
    auto* remote=dynamic_cast<RemoteAirMixSession*>(airMix_);
    const auto current=timeline_.current();
    QString why;
    if(!remote){refused("Modo convencional ativo. Abra o Catarina normalmente para usar o motor independente.");return;}
    if(!current||!timeline_.hasStarted()){refused("Inicie a programação pelo PLAY principal.");return;}
    if(current->type!=ItemType::Music&&!remote->streamMode()&&!remote->waitingForFixed()){
        refused("Aguarde uma música estável; esta ocorrência não permite reinício seguro.");return;
    }
    if(!arRouteReady()){refused("Saída AR não confirmada.");return;}
    if(unsavedChanges_){refused("Salve a GRADE antes de reiniciar.");return;}
    if(loading_||transitioning_||fixedFading_){refused("Carregamento ou transição em andamento.");return;}
    if(manuallyPaused_||programmedPause_||programmedLeituraActive()||horaCertaActive_){
        refused("Pausa, leitura ou Hora Certa em andamento.");return;
    }
    if(!fixedJournalUsable_||!interfaceRestartHandler_){refused("Registro FIXO ou rotina de reinício indisponível.");return;}
    const auto now=QDateTime::currentDateTime();
    for(const auto& block:timeline_.blocks()){
        if(!block.hardStart||block.date!=toStd(now.date().toString(Qt::ISODate)))continue;
        const auto ms=QDateTime(now.date(),QTime(block.minuteOfDay/60,block.minuteOfDay%60)).toMSecsSinceEpoch()-now.toMSecsSinceEpoch();
        if(ms>=0&&ms<60000){refused("Bloco FIXO previsto no próximo minuto.");return;}
    }
    if(now.time().msecsSinceStartOfDay()>86400000-60000){refused("Mudança de dia próxima.");return;}
    QJsonObject snapshot;
    if(!remote->canPreserveForRestart(current->id,snapshot,why)){refused(why);return;}
    if(!snapshot.value("stream").toBool()&&!snapshot.value("waitingFixed").toBool()){
        const auto live=snapshot.value("live").toArray();
        const auto window=catarina::mix::operationalWindow(timeline_,current->id,std::size_t(live.size()),true);
        if(!restartFileQueueMatches(live,window.items,window.blockIds,why)){refused(why);return;}
    }
    auto cp=recoveryCheckpoint();
    if(cp.value("motor_session").toString().isEmpty()||!cp.value("continuar").toBool()){
        refused("Checkpoint de continuidade não autorizado.");return;
    }
    const auto grant=remote->restartOperatorGrant(CatarinaUsers::name(),why).value("grant").toString();
    if(grant.isEmpty()){refused(why.isEmpty()?"Não foi possível preservar o operador atual.":why);return;}
    const auto proof=CatarinaUsers::restartOperatorProof(grant);
    if(proof.isEmpty()){refused("Operador atual não autenticado.");return;}
    cp.insert("operator_grant",grant);cp.insert("operator_proof",proof);
    if(studioHost_)QSettings().setValue("studio/painel_estado",studioHost_->saveState(1));
    QSettings().sync();
    if(!interfaceRestartHandler_(cp,why)){refused(why);return;}
    remote->preserveForInterfaceRestart();
    appendOccurrence("INTERFACE_REINICIO","Reabertura solicitada; motor AR preservado.");
    QCoreApplication::quit();
}

void MainWindow::togglePause() {
    ++remoteRecoverySerial_;
    if(!CatarinaUsers::mayOperate())return;
    if(arDeviceNeedsConfirmation_){statusLabel_->setText("PLAY BLOQUEADO: confirme a saída AR.");return;}
    setFixedFadeGain(1.0);
    if (programmedPause_) {
        if(timeline_.current()&&timeline_.current()->type==ItemType::Txt){
            programmedPause_=false;playCurrentOrSkip();
        }else advanceNow();
        return;
    }
    if(programmedLeituraActive()){
        statusLabel_->setText("LEITURA AO VIVO: use LIDO / ENCERRAR na janela do texto.");
        return;
    }
    if (!timeline_.hasStarted()) return;
    if(!streamId_.isEmpty()){
        statusLabel_->setText("STREAMING ao vivo: use PRÓXIMO ou STOP para encerrar.");return;
    }
    if(auto* remote=dynamic_cast<RemoteAirMixSession*>(airMix_);remote&&remote->waitingForFixed()){
        statusLabel_->setText("AGUARDANDO FIXO: use STOP para cancelar a entrada.");return;
    }
    if(horaMix_ && horaMix_->active()){
        if(horaMix_->paused()){
            horaMix_->resume();manuallyPaused_=false;if(recoveryCheckpointWriter_)recoveryCheckpointWriter_();
            pauseButton_->setText("Ⅱ PAUSAR");
            statusLabel_->setText("HORA CERTA retomada");
        }else{
            horaMix_->pause();manuallyPaused_=true;if(recoveryCheckpointWriter_)recoveryCheckpointWriter_();
            pauseButton_->setText("▶ CONTINUAR");
            statusLabel_->setText("HORA CERTA pausada");
        }
        return;
    }
    if(airMix_->active()){
        if(airMix_->paused()){
            airMix_->resume();manuallyPaused_=false;if(recoveryCheckpointWriter_)recoveryCheckpointWriter_();
            if(voiceBackground_)voiceBackground_->setPaused(false);
            pauseButton_->setText("Ⅱ PAUSAR");
            statusLabel_->setText("PLAY MIXADO LAB retomado");
        }else{
            airMix_->pause();manuallyPaused_=true;if(recoveryCheckpointWriter_)recoveryCheckpointWriter_();
            if(voiceBackground_)voiceBackground_->setPaused(true);
            pauseButton_->setText("▶ CONTINUAR");
            statusLabel_->setText("PLAY MIXADO LAB pausado");
        }
        return;
    }
    if (arPlayer_->playbackState() == QMediaPlayer::PlayingState) {
        arPlayer_->pause();
        if(voiceBackground_)voiceBackground_->setPaused(true);
        manuallyPaused_ = true;if(recoveryCheckpointWriter_)recoveryCheckpointWriter_();
        pauseButton_->setText("▶ CONTINUAR");
        statusLabel_->setText("AR PAUSADO");
    } else if (manuallyPaused_) {
        arPlayer_->play();
        if(voiceBackground_)voiceBackground_->setPaused(false);
        manuallyPaused_ = false;if(recoveryCheckpointWriter_)recoveryCheckpointWriter_();
        pauseButton_->setText("Ⅱ PAUSAR");
        statusLabel_->setText("AR RETOMADO");
    }
}

void MainWindow::previewPlaylistMixLab(){
    if(airMix_->active()){
        QMessageBox::warning(this,"PLAY MIXADO ativo","Pare o PLAY principal antes de abrir outra pre-escuta.");return;
    }
    std::string reason;
    // Snapshot por IDs, somente de itens consecutivos do mesmo bloco.
    // Nunca altera cursor, timeline, flags de edicao, nem JSON do dia.
    const auto selection=catarina::mix::labItemsFromSelected(timeline_,selectedItemId(),8,reason);
    if(selection.empty()){
        QMessageBox::information(this,"PLAYLIST MIXADA — LABORATÓRIO",
            QString::fromStdString(reason));
        return;
    }
    for(const auto& item:selection){
        const QFileInfo path(QString::fromStdString(item.path));
        if(!path.isFile()||!path.isReadable()){
            QMessageBox::warning(this,"PLAYLIST MIXADA — ARQUIVO AUSENTE",
                "O ensaio foi cancelado. Arquivo não encontrado: "+path.filePath());
            return;
        }
    }
    showPlaylistMixLab(this,arPlayer_,arOutput_,selection);
}

void MainWindow::previewMixFromGrade() {
    if(airMix_->active()){
        QMessageBox::warning(this,"PLAY MIXADO ativo","Pare o PLAY principal antes de abrir outra pre-escuta.");return;
    }
    // Consulta o ID permanente da OCORRENCIA selecionada, nao o indice visual:
    // reordenar a grade nao deve misturar os arquivos nem tocar um item errado.
    std::string reason;
    const auto selection=catarina::mix::selectGradeMixPreview(timeline_,selectedItemId(),reason);
    if(!selection) {
        QMessageBox::information(this,"MIXAGEM DA GRADE — PRÉ-ESCUTA",
            QString::fromStdString(reason)+
            "\n\nSelecione MÚSICA → MÚSICA ou MÚSICA → VINHETA → MÚSICA "
            "contíguas no MESMO bloco. Não pulamos comerciais, pausas ou horários FIXOS.");
        return;
    }
    PreviewGradeItems preset;
    preset.paths[0]=toQt(selection->musicAPath);
    preset.paths[1]=toQt(selection->musicBPath);
    preset.paths[2]=toQt(selection->vinhetaPath);
    preset.bridge=false;
    for(const auto& path:preset.paths)if(!path.isEmpty()) {
        const QFileInfo file(path);
        if(!file.isFile()||!file.isReadable()) {
            QMessageBox::warning(this,"MIXAGEM DA GRADE — ÁUDIO AUSENTE",
                "Não foi possível ler este áudio: "+path+
                "\nO Catarina não fará substituições nem modificará a playlist.");
            return;
        }
    }
    showRealMixPreview(this,arPlayer_,arOutput_,preset);
}

// R21L: AGORA/PRÓXIMO são cartões na própria lista. O menu resolve
// o item pelo ID permanente da timeline, NUNCA pela seleção anterior.
void MainWindow::showEmbeddedGradeCardMenu(bool onAir,const QPoint& globalPoint){
    const auto item=onAir?timeline_.current():timeline_.upcoming();
    if(!item)return;
    const std::string id=item->id;
    QMenu menu(this);
    const bool exists=!item->path.empty() && QFileInfo::exists(toQt(item->path));
    const bool audio=item->type!=ItemType::Pause && item->type!=ItemType::Txt;
    if(!onAir && item->type==ItemType::Tts && CatarinaUsers::mayTts()){
        const QString occurrence=toQt(item->id);
        menu.addAction("GERAR / ATUALIZAR VOZ TTS",this,[this,occurrence]{
            scanTtsJobs(true,occurrence);refreshPlaylist();
        });
        menu.addSeparator();
    }
    auto* edit=menu.addAction("Editar marcadores deste áudio");
    edit->setEnabled(exists && audio);
    connect(edit,&QAction::triggered,this,[this,id]{editMarkersForTimelineItem(id);});
    auto* preview=menu.addAction(isLibraryPreviewActive(toQt(item->path))?QStringLiteral("■ PARAR PRÉ-ESCUTA"):QStringLiteral("▶ ESCUTAR NA PRÉ-ESCUTA"));
    if(item->type==ItemType::Music&&!catarina::streaming::isItem(*item)){
        const auto file=toQt(item->path);menu.addAction("♫ OUVIR REFRÃO",this,[this,file]{previewRefrain(file);});
    }
    preview->setEnabled(exists && item->type!=ItemType::Pause);
    connect(preview,&QAction::triggered,this,[this,id]{previewTimelineItem(id);});
    if(!onAir){
        menu.addSeparator();
        auto* reorder=menu.addAction("Trocar com a faixa seguinte deste bloco");
        // A Timeline protege o NO AR e o histórico; o futuro pode ser
        // reorganizado mesmo quando o motor já fez pré-carga.
        std::string blockId,followingId;
        for(const auto& b:timeline_.blocks())for(std::size_t i=0;i<b.items.size();++i){
            if(b.items[i].id==id){
                blockId=b.id;
                if(i+1<b.items.size())followingId=b.items[i+1].id;
                break;
            }
        }
        reorder->setEnabled(!followingId.empty());
        connect(reorder,&QAction::triggered,this,[this,id,blockId,followingId]{
            if(!requireAdmin()||followingId.empty())return;
            const auto before=timeline_;
            const auto manualBefore=manualBlockIds_;
            if(!timeline_.moveItem(id,blockId,followingId,InsertSide::After)){
                if(statusLabel_)statusLabel_->setText("PRÓXIMO: a troca foi bloqueada pela proteção da execução.");
                return;
            }
            markManualBlock(blockId);
            if(!savePlan()){
                timeline_=before;manualBlockIds_=manualBefore;
                refreshPlaylist();
                if(statusLabel_)statusLabel_->setText("PRÓXIMO: troca não salva, sequência anterior restaurada.");
                return;
            }
            appendOccurrence("EDICAO_MANUAL","PRÓXIMO reorganizado: "+toQt(id));
            refreshPlaylist();
            if(statusLabel_)statusLabel_->setText("PRÓXIMO alterado; o áudio NO AR permanece intacto.");
        });
        auto* hint=menu.addAction("Também é possível arrastar este cartão para outra posição");
        hint->setEnabled(false);
    }
    menu.exec(globalPoint);
}

void MainWindow::attachAudioCardContextMenu(QWidget* card,bool onAir) {
    if(!card)return;
    auto showMenu=[this,onAir](const QPoint& globalPoint){
        // Consultar o estado apenas no instante do clique: os cartões se
        // atualizam a cada passagem e não devem manter IDs desatualizados.
        const auto item=(onAir && (fixedWaiting_ || programmedPause_))
            ?std::optional<catarina::Item>{}
            :(onAir?timeline_.current():timeline_.upcoming());
        const std::string id=item?item->id:std::string{};
        const bool exists=item && !item->path.empty() &&
            QFileInfo::exists(toQt(item->path));
        const bool isAudio=item && item->type!=ItemType::Pause &&
            item->type!=ItemType::Txt;
        QMenu menu(this);
        auto* edit=menu.addAction("Editar marcadores deste áudio");
        edit->setEnabled(exists && isAudio);
        connect(edit,&QAction::triggered,this,[this,id]{editMarkersForTimelineItem(id);});
        auto* preview=menu.addAction(item&&isLibraryPreviewActive(toQt(item->path))?QStringLiteral("■ PARAR PRÉ-ESCUTA"):QStringLiteral("▶ ESCUTAR NA PRÉ-ESCUTA"));
        if(item&&item->type==ItemType::Music&&!catarina::streaming::isItem(*item)){
            const auto file=toQt(item->path);menu.addAction("♫ OUVIR REFRÃO",this,[this,file]{previewRefrain(file);});
        }
        preview->setEnabled(exists && item && item->type!=ItemType::Pause);
        connect(preview,&QAction::triggered,this,[this,id]{previewTimelineItem(id);});
        if(!item || !exists || !isAudio){
            menu.addSeparator();
            auto* explanation=menu.addAction(!item?"Nenhum áudio disponível neste cartão":
                !exists?"Arquivo ausente — verifique o acervo":
                "Marcadores não se aplicam a PAUSA/LEITURA TXT");
            explanation->setEnabled(false);
        }
        menu.exec(globalPoint);
    };
    // O clique direito funciona sobre QUALQUER PARTE do cartão: fundo,
    // texto, contador, barra de progresso e forma de onda panorâmica.
    QList<QWidget*> surfaces{card};
    surfaces.append(card->findChildren<QWidget*>());
    for(auto* surface:surfaces){
        surface->setContextMenuPolicy(Qt::CustomContextMenu);
        surface->setToolTip(surface->toolTip().isEmpty()
            ?"Botão direito: editar marcadores ou pré-escutar"
            :surface->toolTip()+"\nBotão direito: editar marcadores ou pré-escutar");
        connect(surface,&QWidget::customContextMenuRequested,this,
            [surface,showMenu](const QPoint& pos){showMenu(surface->mapToGlobal(pos));});
    }
}

void MainWindow::previewSelected() {
    previewTimelineItem(selectedItemId());
}

void MainWindow::previewTimelineItem(const std::string& id) {
    if(id.empty()){
        statusLabel_->setText("PRÉ-ESCUTA: selecione a LINHA de um áudio na GRADE, não o cabeçalho do bloco.");
        return;
    }
    for(const auto& block:timeline_.blocks())for(const auto& item:block.items){
        if(item.id!=id)continue;
        if(item.type==ItemType::Pause){
            statusLabel_->setText("PRÉ-ESCUTA: PAUSA não contém áudio.");return;
        }
        if(catarina::streaming::isItem(item)){statusLabel_->setText("STREAMING: use o teste silencioso em Ajustes > Streaming e retransmissão.");return;}
        const QString file=toQt(item.path);
        if(isLibraryPreviewActive(file)){stopLibraryPreview();statusLabel_->setText("PRÉ-ESCUTA PARADA");return;}
        if(item.type==ItemType::Tts &&
           toQt(item.code).startsWith("TTS_",Qt::CaseInsensitive) && !ttsItemReady(item)){
            TtsShortcuts::Entry entry;
            const bool futureClock=ttsShortcuts_ &&
                ttsShortcuts_->byCode(toQt(item.code),entry) && entry.isHour &&
                ttsItemReady(item,false);
            if(!futureClock){
                statusLabel_->setText("PRÉ-ESCUTA TTS: ainda gerando ou WAV pendente/desatualizado.");
                return;
            }
            // Somente PRE-ESCUTA permite ouvir o minuto previsto fora da hora;
            // a reproduçao pelo AR continua bloqueada se nao for o minuto real.
            statusLabel_->setText("PRÉ-ESCUTA: Hora Certa Google preparada. O AR verifica o minuto real.");
        }
        if(item.type==ItemType::Txt){
            previewLibraryAudio(file); // inclusive mini playlist; saída pré isolada
            return;
        }
        // O mesmo caminho seguro da Biblioteca. Itens AUTOLOC são arquivos
        // físicos MP3; nunca resolver o item pelo rótulo visual ou pelo TXT.
        if(!previewOutputReady())return;
        const QFileInfo info(file);
        if(!info.isFile() || !info.isReadable()){
            QMessageBox::warning(this,"PRÉ-ESCUTA — ARQUIVO AUSENTE",
                "A locução ou áudio selecionado na GRADE não pôde ser localizado:\n"+file+
                "\n\nO áudio NO AR não será alterado.");
            return;
        }
        const auto program=radioProgramForItem(id);
        if(program && ProgramBackground::hasTrack(*program))
            previewVoiceWithProgramBg(file,id,*program);
        else
            previewLibraryAudio(file);
        return;
    }
    statusLabel_->setText("PRÉ-ESCUTA: item não localizado na GRADE atual.");
}

void MainWindow::editMarkersSelected() {
    if(!requireAdmin())return;
    const auto id=selectedItemId();
    if(id.empty()){
        QMessageBox::information(this,"Catarina Marcadores",
            "Selecione um áudio da playlist ou clique com o botão direito nos cartões AGORA/PRÓXIMO.");
        return;
    }
    editMarkersForTimelineItem(id);
}

void MainWindow::editMarkersForTimelineItem(const std::string& id) {
    if(!requireAdmin())return;
    if(id.empty())return;
    // Resolver o objeto primeiro: a seleção da grade pode apontar para
    // outro item e não deve ser usada ao editar um cartão.
    for(const auto& block:timeline_.blocks())for(const auto& item:block.items){
        if(item.id!=id)continue;
        if(item.type==ItemType::Pause || item.type==ItemType::Txt || catarina::streaming::isItem(item)){
            QMessageBox::information(this,"Marcadores",
                "O editor de marcadores é destinado a arquivos de áudio, não a PAUSA/LEITURA TXT.");
            return;
        }
        catarina::catalog::Catalog catalog;
        std::string err;
        if(!catalog.load(catalogDataFile(),err)){
            QMessageBox::warning(this,"Marcadores protegidos",
                "Não foi possível consultar o acervo: "+QString::fromStdString(err));
            return;
        }
        // A gravacao e vinculada ao Acervo. Arquivo novo em pasta ja
        // cadastrada recebe codigo automaticamente antes de abrir marcadores.
        QString why;std::string recordId;
        if(!ensureMarkerAudioRegistered(catalog,toQt(item.path),recordId,why)){
            QMessageBox::information(this,"Marcadores",
                "Nao foi possivel vincular este audio automaticamente ao Acervo.\n"+why);return;
        }
        if(const auto* found=catalog.byId(recordId)){
            const auto& record=*found;
            const auto beforeStamp=catarina::stampaudio::playbackFile(toQt(record.path));
            const auto beforeMarks=QFileInfo(MarkerStore::path()).lastModified();
            const auto beforeMix=QFileInfo(MixStore::path()).lastModified();
            const bool saved=showMarkerDialog(this,toQt(record.id),toQt(record.filename),
                toQt(record.path),arOutput_->device().id(),item.type,toQt(record.category));
            markerForecastReady_=false;
            if(saved || beforeStamp!=catarina::stampaudio::playbackFile(toQt(record.path)) ||
               beforeMarks!=QFileInfo(MarkerStore::path()).lastModified() ||
               beforeMix!=QFileInfo(MixStore::path()).lastModified())refreshStampFuture();
            refreshPlaylist();
            refreshPremiumWaveTrack();
            return;
        }
        QMessageBox::information(this,"Marcadores",
            "O áudio deste cartão não consta no acervo. Cadastre a pasta antes de definir marcadores.");
        return;
    }
}

bool MainWindow::matchesDirectSource(const QString& original)const{
    return arPlayer_->source()==QUrl::fromLocalFile(original)||
        (directStampOriginal_==original&&!directStampSource_.isEmpty()&&arPlayer_->source()==QUrl::fromLocalFile(directStampSource_));
}
QString MainWindow::previewOriginalFile()const{return previewOriginal_.isEmpty()?prePlayer_->source().toLocalFile():previewOriginal_;}
void MainWindow::refreshStampFuture(){
    if(airMix_&&airMix_->active()){QString why;if(!airMix_->refreshFuture(why)&&!why.isEmpty())statusLabel_->setText("Carimbo: "+why);}
    // Do not delete files still referenced by current or preloaded players.
    QSet<QString> pinned;
    for(auto* player:findChildren<QMediaPlayer*>()){const auto path=player->source().toLocalFile();if(catarina::stampaudio::isCacheFile(path))pinned.insert(QFileInfo(path).fileName());}
    catarina::stampaudio::cleanObsolete(pinned);
}
QString MainWindow::activeStampPlaybackFile() const{
    const auto item=timeline_.current();if(!item||!timeline_.hasStarted())return {};
    QString actual;
    if(airMix_&&airMix_->active()){
        if(airMix_->currentCueItemId()!=item->id)return {};
        actual=airMix_->currentPlaybackFile();
    }else if(matchesDirectSource(toQt(item->path)))actual=arPlayer_->source().toLocalFile();
    return catarina::stampaudio::isCacheFile(actual)?actual:QString();
}
void MainWindow::updateDuration(qint64 milliseconds) {
    const auto cur = timeline_.current();
    if (!cur || milliseconds <= 0 || !matchesDirectSource(toQt(cur->path))) return;
    const int seconds = static_cast<int>((milliseconds+999)/1000);
    if (seconds == cur->durationSeconds) return;
    // Na V0.2 ainda não há análise de duração antecipada: o player é fonte do áudio em execução.
    // A duração do item no ar é conservada no JSON para estimativas futuras.
    if (timeline_.updateItemDuration(cur->id, seconds)) { savePlan(); refreshPlaylist(); }
}

QString MainWindow::gradeDisplayTitle(const catarina::Item& item) const {
    TtsShortcuts::Entry e;
    if(item.type==ItemType::Tts&&ttsShortcuts_&&ttsShortcuts_->byCode(toQt(item.code),e))
        return e.programId.isEmpty()||e.programName.isEmpty()?e.title:e.programName+" — "+e.title;
    return playlistVisibleTitle(toQt(item.title));
}
QString MainWindow::gradeTtsDetails(const catarina::Item& item,bool onAir) const {
    if(item.type!=ItemType::Tts||!toQt(item.code).startsWith("TTS_",Qt::CaseInsensitive))return {};
    TtsShortcuts::Entry e;
    const bool known=ttsShortcuts_&&ttsShortcuts_->byCode(toQt(item.code),e);
    const bool manual=toQt(item.path).endsWith(".manual.wav",Qt::CaseInsensitive);
    const bool generating=ttsWorker_&&ttsWorker_->running(toQt(item.id));
    const QString state=onAir?QStringLiteral("NO AR"):
        ttsValidationIssue(item,false,true).isEmpty()?(known&&e.isHour?QStringLiteral("PREPARADO"):QStringLiteral("PRONTO")):
        generating?QStringLiteral("GERANDO"):
        ttsRetryAfter_.value(toQt(item.id))>QDateTime::currentDateTime()?QStringLiteral("ERRO"):
        manual?QStringLiteral("PENDENTE"):QStringLiteral("AGUARDANDO WAV");
    return QString("%1 · Google TTS · %2 · %3")
        .arg(known?e.voice.value("nome").toString("Voz nao definida"):QStringLiteral("Voz nao cadastrada"),
            manual?QStringLiteral("MANUAL"):QStringLiteral("AUTOMATICO"),state);
}
QString MainWindow::activeTitle() const {
    const auto cur = timeline_.current();
    return cur ? playlistVisibleTitle(toQt(cur->title)) : "nenhum áudio";
}
int MainWindow::totalItems() const {
    int count = 0;
    for (const auto& b : timeline_.blocks()) count += static_cast<int>(b.items.size());
    return count;
}


void MainWindow::refreshPremiumWaveTrack(){
    if(!premiumWaveform_||!premiumWaveTitle_)return;
    const auto item=timeline_.current();
    const bool playable=item && item->type!=ItemType::Pause && item->type!=ItemType::Txt;
    const QString path=playable?toQt(item->path):QString();
    const QString visible=playable?gradeDisplayTitle(*item):
        (programmedPause_?"PAUSA NA PROGRAMACAO":"AGUARDANDO REPRODUCAO");
    premiumWaveTitle_->setText(visible);
    premiumWaveTitle_->setToolTip(playable?toQt(item->path):QString());
    premiumWaveform_->setTrackTitle(visible);
    // Marcadores e informações permanecem acessíveis na própria onda. 
    const auto markerModified=QFileInfo(MarkerStore::path()).lastModified();
    const auto stamped=playable?activeStampPlaybackFile():QString();
    const bool sourceChanged=path!=premiumLastWavePath_;
    if(sourceChanged||stamped!=premiumStampPlaybackPath_){premiumStampPlaybackPath_=stamped;premiumWaveform_->setStampRegions(stamped.isEmpty()?QJsonArray{}:catarina::stampaudio::readMeta(stamped).value("regions").toArray());}
    if(!sourceChanged && markerModified==premiumMarkerLastModified_)return;
    premiumLastWavePath_=path;
    premiumMarkerLastModified_=markerModified;
    if(sourceChanged){
        premiumWaveStartMs_=0;
        premiumWaveFileDurationMs_=item?std::max(0,item->durationSeconds)*1000LL:0LL;
        premiumWaveform_->showFile(path,premiumWaveFileDurationMs_);
    }
    premiumWaveform_->showMarkers(0,std::nullopt,std::nullopt,std::nullopt);
    if(path.isEmpty()||(item&&item->code=="REFRAO"&&item->type==ItemType::Other))return;
    // Leitura de marcadores somente na troca do arquivo, nao a cada segundo.
    QString catalogError;
    if(!refreshOperationalCatalog(catalogError))return;
    const auto recordId=operationalAudio(path).id;
    if(recordId.isEmpty())return;
    MarkerStore::Records saved;QString why;
    if(!MarkerStore::load(MarkerStore::path(),saved,why))return;
    if(!saved.contains(recordId))return;
    const auto& m=saved.value(recordId);
    auto optionalToQt=[](std::optional<std::int64_t> val)->std::optional<qint64>{
        return val?std::optional<qint64>(qint64(*val)):std::nullopt;
    };
    premiumWaveStartMs_=qint64(m.usefulStartMs);
    premiumWaveform_->showMarkers(premiumWaveStartMs_,optionalToQt(m.usefulEndMs),
        optionalToQt(m.mixPointMs),optionalToQt(m.introEndMs));
}
void MainWindow::refreshPremiumTimer(qint64 position,qint64 duration){
    const auto active=timeline_.current();
    const QString activePath=active&&active->type!=ItemType::Pause&&active->type!=ItemType::Txt?
        toQt(active->path):QString();
    const bool stampChanged=activeStampPlaybackFile()!=premiumStampPlaybackPath_;
    if(activePath!=premiumLastWavePath_||stampChanged)refreshPremiumWaveTrack();
    const bool playing=airMix_&&airMix_->active()?(!airMix_->paused()&&!programmedPause_&&!fixedWaiting_):
        ((arPlayer_->playbackState()==QMediaPlayer::PlayingState||(streamFx_&&streamFx_->playing()))&&!programmedPause_&&!fixedWaiting_);
    if(premiumWaveform_){
        const qint64 absolute=airMix_&&airMix_->active()?position+premiumWaveStartMs_:position;
        premiumWaveform_->showCursor(absolute,premiumWaveFileDurationMs_,playing);
    }
    const auto fmtSeconds=[](qint64 seconds){
        seconds=std::max<qint64>(0,seconds);
        return QString("%1:%2:%3").arg(seconds/3600,2,10,QChar('0'))
            .arg(seconds%3600/60,2,10,QChar('0'))
            .arg(seconds%60,2,10,QChar('0'));
    };
    const auto now=QDateTime::currentDateTime();
    if(currentLabel_){
        currentLabel_->setText(playing?fmtSeconds(position/1000):QString("--:--:--"));
        currentLabel_->setToolTip(active?playlistVisibleTitle(toQt(active->title)):QString());
    }
    const bool stopped=programmedPause_||fixedWaiting_||manuallyPaused_;
    if(premiumPauseEta_){
        if(programmedPause_)premiumPauseEta_->setText("00:00:00");
        else if(active && active->type==ItemType::Track)
            premiumPauseEta_->setText("EM LOOP");
        else if(!stopped&&premiumPauseDeadline_.isValid())premiumPauseEta_->setText(
            fmtSeconds((std::max<qint64>(0,now.msecsTo(premiumPauseDeadline_))+999)/1000));
        else if(stopped)premiumPauseEta_->setText("PAUSADO");
        // Se a duração ainda está sendo lida, conservar CALCULANDO/SEM TEMPO.

    }
    if(premiumBlockEta_){
        if(!stopped&&premiumBlockDeadline_.isValid())
            premiumBlockEta_->setText(fmtSeconds((std::max<qint64>(0,now.msecsTo(premiumBlockDeadline_))+999)/1000));
        else if(premiumBlockEta_->text()!="APÓS PAUSA" &&
                premiumBlockEta_->text()!="TRILHA LOOP")
            premiumBlockEta_->setText("--:--:--");
    }
    const bool looping=airMix_&&airMix_->active()&&airMix_->loopingTrack();
    if(premiumNextEta_){
        if(!stopped&&!looping&&timeline_.upcoming()){
            // Plano real dos decks, considerando inicio antecipado por MIX.
            const auto until=airMix_&&airMix_->active()?airMix_->millisecondsToNextCue():std::optional<qint64>();
            if(until)premiumNextEta_->setText(fmtSeconds((*until+999)/1000));
            else if(!(airMix_&&airMix_->active())&&duration>0)
                premiumNextEta_->setText(fmtSeconds((std::max<qint64>(0,duration-position)+999)/1000));
            else premiumNextEta_->setText("--:--:--");
        } else premiumNextEta_->setText("--:--:--");
    }
}

void MainWindow::updateRds(bool forceInterval){
    // O RDS e espelho de telemetria do player. NUNCA consome a playlist,
    // edita o JSON ou executa qualquer operacao no motor de audio.
    // Timeline::current() returns std::optional<Item>, not a pointer.
    // Keep one stable snapshot alive throughout the RDS publication.
    const std::optional<Item> currentSnapshot=timeline_.hasStarted()
        ? timeline_.current() : std::nullopt;
    const Item* current=currentSnapshot ? &*currentSnapshot : nullptr;
    const bool mixing=airMix_ && airMix_->active();
    const bool hourMixActive=horaMix_&&horaMix_->active();
    const bool audioPlaying=hourMixActive
        ?(!horaMix_->paused()&&horaCertaAdvancedToNext_&&current&&
          horaMix_->currentCueItemId()==current->id)
        :(mixing
          ?(!airMix_->paused() && current && !airMix_->currentCueItemId().empty() &&
            airMix_->currentCueItemId()==current->id)
          :(arPlayer_ && arPlayer_->playbackState()==QMediaPlayer::PlayingState));
    const bool hourStillAnnouncing=horaCertaActive_&&!horaCertaAdvancedToNext_;
    const bool music=!forceInterval && catarina::rds::publishMusic(current,audioPlaying,
        manuallyPaused_,fixedWaiting_,programmedPause_,hourStillAnnouncing);
    QString output;
    if(music){
        output=playlistVisibleTitle(toQt(current->title)).trimmed();
        if(output.isEmpty()) output=QFileInfo(toQt(current->path)).completeBaseName().trimmed();
        // Converter apenas o separador convencional Artista - Musica,
        // sem tentar adivinhar artista/titulo a partir de outras pontuacoes.
        output.replace(QStringLiteral(" - "),QStringLiteral(" – "));
    }else{
        output=QSettings().value("rds/frase_intervalo",
            QStringLiteral("Catarina FM 87.9 - A rádio da nossa terra")).toString().trimmed();
    }
    // RadioText deve ter uma unica linha; evitar CR/LF, caracteres de controle
    // e qualquer string vazia caso o operador apague o campo nos Ajustes.
    for(qsizetype k=0;k<output.size();++k){
        if(output.at(k).unicode()<32 || output.at(k).unicode()==127)output[k]=QChar(' ');
    }
    output=output.simplified().left(180);
    if(output.isEmpty())output=QStringLiteral("Catarina FM 87.9 - A rádio da nossa terra");
    const QString folder=QDir(QCoreApplication::applicationDirPath()).filePath("RDS");
    const QString file=QDir(folder).filePath("RDS.txt");
    if(output==rdsLastPublished_ && QFileInfo::exists(file))return;
    if(!QDir().mkpath(folder))return;
    QSaveFile out(file); // substituicao atomica; sem arquivo truncado para o streamer
    if(!out.open(QIODevice::WriteOnly|QIODevice::Text))return;
    const QByteArray bytes=output.toUtf8()+"\n";
    if(out.write(bytes)!=bytes.size()) {out.cancelWriting();return;}
    if(!out.commit())return;
    rdsLastPublished_=output;
}

void MainWindow::refreshNowPlaying() {
    catarina::performance::Scope monitorScope(performanceMonitor_,catarina::performance::Operation::NowPlaying);
    // Nomes somente na forma de onda e cartões da grade, jamais nos contadores.
    const auto up = timeline_.upcoming();
    const QSettings iconPrefs;
    auto updateIcon=[&](QLabel* title,const auto& item){
        if(!title)return;
        auto* icon=title->parentWidget()->findChild<QLabel*>("gradeItemIcon");if(!icon)return;
        const QString key=item?gradeIconId(*item,iconPrefs):QString();
        if(icon->property("iconId").toString()==key)return;
        icon->setProperty("iconId",key);if(key.isEmpty())icon->clear();else icon->setPixmap(catarina::icons::icon(key).pixmap(16,16));
    };
    updateIcon(gradeNowTitle_,timeline_.current());updateIcon(gradeNextTitle_,up);
    if(currentLabel_)currentLabel_->setToolTip(activeTitle());
    if(upcomingLabel_)upcomingLabel_->setToolTip(up?playlistVisibleTitle(toQt(up->title)):QString());
    if(gradeNowTitle_){
        const auto nowItem=timeline_.current();
        if(fixedWaiting_)gradeNowTitle_->setText("AGUARDANDO HORÁRIO FIXO");
        else if(programmedPause_)gradeNowTitle_->setText("PAUSA — aguardando operador");
        else gradeNowTitle_->setText(nowItem?gradeDisplayTitle(*nowItem):"Nenhum áudio no ar");
        QString details=nowItem&&!programmedPause_&&!fixedWaiting_?gradeTtsDetails(*nowItem,true):QString();
        QString nowTip=nowItem?gradeDisplayTitle(*nowItem):QString();
        if(nowItem&&!fixedWaiting_&&!programmedPause_&&timeline_.hasStarted()){
            QString actual;
            if(airMix_&&airMix_->active()&&airMix_->currentCueItemId()==nowItem->id)actual=airMix_->currentPlaybackFile();
            else if(matchesDirectSource(toQt(nowItem->path)))actual=arPlayer_->source().toLocalFile();
            QString fx;
            if(catarina::processing::isProcessedFile(actual)){
                const auto original=toQt(nowItem->path);const auto desired=catarina::processing::job(original,catarina::stampaudio::playbackFile(original),QSettings());
                fx=actual==desired.target?QStringLiteral("FX: PROCESSADO"):QStringLiteral("FX: PROCESSADO (ajuste anterior)");
                // The sidecar is immutable after publication. Cache metadata by actual playback path.
                static QString lastFxPath,lastFxInfo;
                if(lastFxPath!=actual){lastFxInfo.clear();QFile meta(actual+".json");if(meta.open(QIODevice::ReadOnly)&&meta.size()<16384){lastFxPath=actual;const auto o=QJsonDocument::fromJson(meta.readAll()).object();if(o.value("gain_db").isDouble())lastFxInfo=QString(" | ganho %1 dB").arg(o.value("gain_db").toDouble(),0,'f',1);if(o.value("input").isDouble()&&o.value("output").isDouble())lastFxInfo+=QString(" | %1 → %2 LUFS").arg(o.value("input").toDouble(),0,'f',1).arg(o.value("output").toDouble(),0,'f',1);}}
                fx+=lastFxInfo;
            }else if(!actual.isEmpty())fx=catarina::processing::profile(toQt(nowItem->path),QSettings()).active()?QStringLiteral("FX: ORIGINAL — tratamento não aplicado"):QStringLiteral("FX: ORIGINAL");
            if(!fx.isEmpty()){nowTip+="\n"+fx;if(!details.isEmpty())details+=" · ";details+=fx;}
        }
        gradeNowTitle_->setToolTip(nowTip);
        if(gradeNowDetails_){gradeNowDetails_->setText(details);gradeNowDetails_->setVisible(!details.isEmpty());}
        if(!nowItem||programmedPause_||fixedWaiting_){
            gradeNowTime_->setText("--:--");
            gradeNowProgress_->setValue(0);
        }
    }
    if(gradeNextTitle_){
        gradeNextTitle_->setText(up?gradeDisplayTitle(*up):"Fim da programação");
        if(gradeNextDetails_){const QString d=up?gradeTtsDetails(*up,false):QString();gradeNextDetails_->setText(d);gradeNextDetails_->setVisible(!d.isEmpty());}
        gradeNextTitle_->setToolTip(up?gradeDisplayTitle(*up):QString());
        const int nextSeconds=up?(up->durationSeconds>0?up->durationSeconds:
            probedDurationSeconds_.value(QDir::cleanPath(toQt(up->path)).toCaseFolded(),0)):0;
        gradeNextTime_->setText(up&&catarina::forecast::isPendingItem(*up)?QStringLiteral("00:00"):
            clockForSeconds(nextSeconds));
    }
    refreshPremiumWaveTrack();
    if(premiumWaveform_)premiumWaveform_->prepareNext(up && up->type!=ItemType::Pause &&
        up->type!=ItemType::Txt && !catarina::streaming::isItem(*up)?toQt(up->path):QString());
    int todayBlocks=0,todayItems=0;
    const auto day=QDate::currentDate().toString("yyyy-MM-dd");
    for(const auto& b:timeline_.blocks())if(toQt(b.date)==day){
        ++todayBlocks;todayItems+=int(b.items.size());
    }
    countsLabel_->setText(QString("HOJE: %1 blocos / %2 itens")
      .arg(todayBlocks).arg(todayItems));
}

void MainWindow::refreshMarkerForecast(){
    catarina::performance::Scope monitorScope(performanceMonitor_,catarina::performance::Operation::MarkerForecast);
    // Cache de leitura: Mixer, Marcadores e Catalogo sao acessados apenas
    // quando a grade ou um desses arquivos muda, nunca a cada segundo.
    const auto content=timeline_.contentToken(),media=timeline_.mediaToken();
    const QFileInfo ttsCatalog(ttsShortcuts_?ttsShortcuts_->catalogFile():QString());
    const auto ttsModified=ttsCatalog.lastModified();const auto ttsSize=ttsCatalog.size();
    const bool ttsChanged=forecastTtsCatalogModified_!=ttsModified||forecastTtsCatalogSize_!=ttsSize;
    const QDateTime markTime=QFileInfo(MarkerStore::path()).lastModified();
    const QDateTime catalogTime=QFileInfo(catalogDataFile()).lastModified();
    const QDateTime mixTime=QFileInfo(MixStore::path()).lastModified();
    const auto speechEpoch=catarina::speech::revision().load();
    const auto folderTime=QFileInfo(qtFileName(registeredFoldersFile())).lastModified();
    const bool speechChanged=forecastSpeechEpoch_!=speechEpoch||forecastSpeechFoldersModified_!=folderTime;
    if(markerForecastReady_&&markerForecastContent_==content&&
       markerForecastProbeRevision_==probeDurationRevision_&&
       markerForecastModified_==markTime&&markerCatalogModified_==catalogTime&&
       forecastMixStoreModified_==mixTime&&!ttsChanged&&!speechChanged)return;
    const bool reloadSources=!markerForecastReady_ || markerForecastModified_!=markTime ||
        markerCatalogModified_!=catalogTime || forecastMixStoreModified_!=mixTime;
    const bool probeChanged=markerForecastProbeRevision_!=probeDurationRevision_;
    const bool resetValues=reloadSources||ttsChanged||speechChanged;
    forecastSpeechEpoch_=speechEpoch;forecastSpeechFoldersModified_=folderTime;
    const bool orderOnly=!resetValues&&!probeChanged&&markerForecastMedia_==media;
    markerForecastReady_=true;markerForecastContent_=content;markerForecastMedia_=media;
    markerForecastProbeRevision_=probeDurationRevision_;++markerForecastEpoch_;
    forecastTtsCatalogModified_=ttsModified;forecastTtsCatalogSize_=ttsSize;
    // The ETA basis is invalidated by the new epoch, but media facts did not change.
    if(orderOnly)return;
    if(ttsChanged&&ttsShortcuts_)ttsShortcuts_->reloadIfChanged();
    markerForecastModified_=markTime;markerCatalogModified_=catalogTime;
    forecastMixStoreModified_=mixTime;
    if(resetValues){
        gradeUsefulDurations_.clear();gradeMarkerDetails_.clear();gradeIntroMarks_.clear();
        forecastProfiles_.clear();forecastMarkers_.clear();markerForecastKeys_.clear();forecastSpeechCache_.clear();
    }
    if(reloadSources){
        QString error;
        if(!MarkerStore::load(MarkerStore::path(),forecastSourceRecords_,error))forecastSourceRecords_.clear();
        if(!MixStore::load(MixStore::path(),forecastSourceMix_,error))forecastSourceMix_=MixStore::State{};
        forecastSourceIdsByPath_.clear();
        QString catalogError;
        if(refreshOperationalCatalog(catalogError)){
            forecastSourceIdsByPath_.reserve(operationalCatalogEntries_.size());
            for(const auto& record:operationalCatalogEntries_)
                forecastSourceIdsByPath_.insert(QDir::cleanPath(record.path).toCaseFolded(),record.id);
        }
    }
    const auto& records=forecastSourceRecords_;
    const auto& mixing=forecastSourceMix_;
    const auto& byPath=forecastSourceIdsByPath_;
    QSettings speechSettings;
    if(reloadSources||speechChanged){
        forecastVoiceRoots_.clear();
        catarina::catalog::FolderRegistry speechFolders;std::string speechError;
        if(speechFolders.load(registeredFoldersFile(),speechError))for(const auto& folder:speechFolders.folders())if(catarina::speech::voiceLabel(toQt(folder.category))){auto root=QDir::cleanPath(toQt(folder.path)).toCaseFolded();if(!root.endsWith('/'))root+='/';forecastVoiceRoots_.append(root);}
    }
    const auto& voiceRoots=forecastVoiceRoots_;
    for(const auto& block:timeline_.blocks())for(const auto& item:block.items){
        if(item.path.empty()||item.type==ItemType::Pause||item.type==ItemType::Txt||catarina::streaming::isItem(item))continue;
        const auto occurrence=toQt(item.id);
        const auto path=QDir::cleanPath(toQt(item.path)).toCaseFolded();
        const int probe=item.durationSeconds>0?0:probedDurationSeconds_.value(path,0);
        auto cached=markerForecastKeys_.find(occurrence);
        if(cached!=markerForecastKeys_.end()&&cached->path==item.path&&
           cached->type==item.type&&cached->code==item.code&&cached->duration==item.durationSeconds&&cached->probe==probe){
            cached->epoch=markerForecastEpoch_;continue;
        }
        gradeUsefulDurations_.erase(item.id);gradeMarkerDetails_.remove(occurrence);
        gradeIntroMarks_.remove(occurrence);forecastProfiles_.remove(occurrence);forecastMarkers_.remove(occurrence);
        markerForecastKeys_.insert(occurrence,{item.path,item.code,item.type,item.durationSeconds,probe,markerForecastEpoch_});
        const auto id=byPath.value(path);
        auto profile=id.isEmpty()?catarina::mix::category(mixing.globals,item.type):
            MixStore::effective(mixing,id,item.type);
        if(profile.style==catarina::mix::Style::Bridge){
            profile.style=catarina::mix::Style::Sequential;profile.overlapMs=0;
        }
        if((item.code=="REFRAO"&&item.type==ItemType::Other&&path.endsWith("-f1.wav"))||isRefrainTts(item))
            profile={catarina::mix::Style::DryOverlap,catarina::refrain::fadeOutMs,0,0,0};
        bool voice=item.type==ItemType::Tts||item.code=="AUTOLOC";
        if(!voice&&!id.isEmpty()){const auto found=operationalFirst_.constFind(operationalPathKey(toQt(item.path)));if(found!=operationalFirst_.cend())voice=catarina::speech::voiceLabel(operationalCatalogEntries_.at(found.value()).category);}
        if(!voice)for(const auto& root:voiceRoots)if(path.startsWith(root)){voice=true;break;}
        if(item.code!="REFRAO"&&!isRefrainTts(item)&&item.type!=ItemType::Track){
            const QString speechKey=path+(voice?"|V":"|N");
            auto savedSpeech=forecastSpeechCache_.constFind(speechKey);
            if(savedSpeech==forecastSpeechCache_.cend()){
                const bool protect=catarina::speech::enabled(toQt(item.path),voice,speechSettings);
                forecastSpeechCache_.insert(speechKey,protect);profile.protectSpeech=protect;
            }else profile.protectSpeech=savedSpeech.value();
        }else profile.protectSpeech=false;
        forecastProfiles_.insert(toQt(item.id),profile);
        if(id.isEmpty()||!records.contains(id))continue;
        // Protected speech deliberately has no active markers. Never dereference
        // a disengaged optional, including during the first playlist refresh.
        const auto activeMarkers=catarina::speech::markers(records.value(id),profile.protectSpeech);
        if(!activeMarkers.has_value())continue;
        const auto& m=activeMarkers.value();
        forecastMarkers_.insert(toQt(item.id),m);
        const int fallback=item.durationSeconds>0?0:probedDurationSeconds_.value(path,0);
        const auto actual=item.durationSeconds>0 ?
            std::optional<std::int64_t>{std::int64_t(item.durationSeconds)*1000}:
            fallback>0?std::optional<std::int64_t>{std::int64_t(fallback)*1000}:std::nullopt;
        const auto useful=catarina::mix::estimatedUsefulSeconds(m,actual);
        if(useful)gradeUsefulDurations_.emplace(item.id,*useful);
        if(m.introEndMs){
            gradeIntroMarks_.insert(toQt(item.id),qMakePair(qint64(*m.introEndMs),
                qint64(*m.introEndMs-m.usefulStartMs)));
        }
        const auto time=[](std::int64_t ms){return QString::number(double(ms)/1000.0,'f',3)+"s";};
        const QString detail=QString("INÍCIO ÚTIL: %1\nFINAL ÚTIL: %2\nMIX SAÍDA: %3\n"
            "MIX ENTRADA (DURAÇÃO): %4\nFIM DA INTRO/LOCUÇÃO: %5\n"
            "O contador de locução é visual; não controla o microfone. "
            "Na MIXAGEM AUTOMÁTICA as marcas individuais são aplicadas ao áudio real.")
            .arg(time(m.usefulStartMs))
            .arg(m.usefulEndMs?time(*m.usefulEndMs):QString("fim original"))
            .arg(m.mixPointMs?time(*m.mixPointMs):QString("sem ponto manual"))
            .arg(m.mixInDurationMs?time(*m.mixInDurationMs):QString("padrão"))
            .arg(m.introEndMs?time(*m.introEndMs):QString("não marcado"));
        gradeMarkerDetails_.insert(toQt(item.id),detail);
    }
    // Excluidos ou convertidos em comandos deixam todos os caches; a ordem
    // continua recalculada pelo epoch de previsao mesmo se os marcadores nao mudaram.
    for(auto it=markerForecastKeys_.begin();it!=markerForecastKeys_.end();){
        if(it->epoch==markerForecastEpoch_){++it;continue;}
        const auto id=it.key();
        gradeUsefulDurations_.erase(toStd(id));gradeMarkerDetails_.remove(id);
        gradeIntroMarks_.remove(id);forecastProfiles_.remove(id);forecastMarkers_.remove(id);
        it=markerForecastKeys_.erase(it);
    }
}

void MainWindow::refreshPlaylist(bool manualEdit, const std::optional<std::string>& preferredItem) {
    if(manualEdit)notePlaylistActivity();
    catarina::performance::Scope monitorScope(performanceMonitor_,catarina::performance::Operation::Playlist);
    QElapsedTimer perf;perf.start();
    // R21L: edicoes futuras sao livres. Se o operador trocou o PROXIMO,
    // liberar apenas os decks NAO iniciados, sem parar o audio no AR.
    // O onCue atualiza mixRevision_ para nao confundir avance normal com edicao.
    if(airMix_ && airMix_->active() && !mixStarting_ &&
       timeline_.revision()!=mixRevision_){
        const auto pendingRevision=timeline_.revision();
        QString why;
        if(manualEdit && airMix_->preparedFutureMatches(timeline_)){
            // Nenhuma mudanca na sequencia pre-carregada: nao destruir decks.
            mixRevision_=pendingRevision;
        }else if(airMix_->refreshFuture(why)){
            mixRevision_=pendingRevision;
            QTimer::singleShot(1600,this,[this]{
                appendOccurrence("FILA_REPROGRAMADA","Fila futura atualizada; NO AR preservado.");
            });
        }else {
            // An RPC refusal/timeout is not a synchronization acknowledgement.
            // Leave the revision pending for the next playlist refresh.
            if(!why.isEmpty())statusLabel_->setText("Atualizacao futura pendente: "+why);
            appendOccurrence("FILA_REPROGRAMACAO_PENDENTE",
                QString("revisao=%1 | %2").arg(qulonglong(pendingRevision)).arg(why));
        }
    }
    // A timeline completa e a fila do motor permanecem intactas.
    // Apenas a tabela mostra 6 anteriores e cerca de +3 horas por padrao.
    const auto queueMs=perf.elapsed();
    refreshMarkerForecast();
    const auto markersMs=perf.elapsed();
    const auto chosenId=preferredItem?*preferredItem:selectedItemId();
    const auto chosenBlock=preferredItem?std::string{}:selectedBlockId();
    const int previousScroll=playlist_->verticalScrollBar()->value();
    // Store stable row identities and their screen offsets. The pixel scrollbar alone
    // cannot preserve position when the AGORA/PROXIMO cards change height or rows move.
    struct ViewAnchor { QString kind,id; int y; };
    std::vector<ViewAnchor> anchors;
    if(playlistEditingHold_){
        const int first=std::max(0,playlist_->rowAt(0));
        for(int row=first;row<playlist_->rowCount() && anchors.size()<8;++row){
            const auto* cell=playlist_->item(row,0);
            if(!cell)continue;
            const auto kind=cell->data(Qt::UserRole).toString();
            if(kind!="item" && kind!="block")continue;
            const auto id=cell->data(Qt::UserRole+(kind=="item"?2:1)).toString();
            if(!id.isEmpty() && (!manualEdit || kind!="item" || id!=toQt(chosenId)))
                anchors.push_back({kind,id,playlist_->rowViewportPosition(row)});
        }
    }
    const auto playing=timeline_.current();
    const QString onAirId=playing?toQt(playing->id):QString();
    const bool changedItem=onAirId!=lastObservedAirItemId_;
    lastObservedAirItemId_=onAirId;
    if(changedItem && !onAirId.isEmpty() && !gradeActualStarts_.contains(onAirId))
        gradeActualStarts_.insert(onAirId,QDateTime::currentDateTime());
    const bool centerNewItem=QSettings().value("playlist/holdSeconds",120).toInt()>0&&playlistFollowOnAir_&&!playlistEditingHold_&&changedItem&&!onAirId.isEmpty();
    const auto next=timeline_.upcoming();
    // Identifica as ocorrencias anteriores ao cursor (sem depender do nome/codigo).
    std::size_t onAirOrdinal=std::numeric_limits<std::size_t>::max();
    if(playing){
        std::size_t ordinal=0;
        for(const auto& b:timeline_.blocks()){
            const auto found=std::find_if(b.items.begin(),b.items.end(),[&](const Item& item){return item.id==playing->id;});
            if(found!=b.items.end()){
                onAirOrdinal=ordinal+std::size_t(std::distance(b.items.begin(),found));break;
            }
            ordinal+=b.items.size();
        }
    }
    const auto now=QDateTime::currentDateTime();
    const auto limit=now.addSecs(24*3600);
    const QString date=now.date().toString("yyyy-MM-dd");
    const QString limitDate=limit.date().toString("yyyy-MM-dd");
    const int minuteNow=now.time().hour()*60+now.time().minute();
    const int minuteLimit=limit.time().hour()*60+limit.time().minute();
    const auto slice=catarina::rollingPlaylistView(timeline_.blocks(),toStd(date),minuteNow,
        toStd(limitDate),minuteLimit,
        playlistFollowOnAir_?toStd(playlistEditingHold_&&!playlistHeldAirId_.isEmpty()?playlistHeldAirId_:onAirId):std::string{},playlistFocusBlockId_,
        playlistFollowOnAir_?std::string{}:toStd(playlistManualDate_),
        playlistFollowOnAir_?-1:playlistManualMinute_,
        playlistHistoryItems_+(playlistFollowOnAir_?25:0),
        playlistAheadHours_,gradeUsefulDurations_);
    lastPlaylistVisualTotal_=slice.total;

    const QSignalBlocker blockSignals(playlist_);
    playlist_->setUpdatesEnabled(false);
    playlist_->clearSelection();
    playlist_->setCurrentCell(-1,-1);
    const auto clearCells=[this](int row,int first,int last){
        for(int c=first;c<=last;++c)if(playlist_->item(row,c))delete playlist_->takeItem(row,c);
    };
    const bool noCivilDayItems=playlistFollowOnAir_ && !playing &&
        !timeline_.startBlockForTime(toStd(date),minuteNow);
    // Alocar todas as linhas de uma vez evita uma notificacao estrutural do modelo por linha.
    int requiredRows=noCivilDayItems?1:0;
    int wantedNow=-1,wantedNext=-1;
    QHash<int,int> wantedSpans;
    QStringList wantedRows;
    if(noCivilDayItems){wantedSpans.insert(0,playlist_->columnCount());wantedRows<<QStringLiteral("warning");}
    std::size_t countCursor=0,countEmpty=0;
    for(const auto& b:timeline_.blocks()){
        const auto begin=countCursor;
        const auto end=begin+b.items.size();
        countCursor=end;
        const bool empty=b.items.empty();
        const bool inHorizon=toQt(b.date)>=date && toQt(b.date)<=limitDate;
        const bool visible=empty
            ?(inHorizon && (slice.total==0 ? countEmpty<80 : (begin>=slice.first&&begin<slice.last)))
            :(slice.first<slice.last&&end>slice.first&&begin<slice.last);
        if(!visible || (noCivilDayItems && b.date!=toStd(date)))continue;
        wantedSpans.insert(requiredRows,3);
        wantedRows<<QStringLiteral("block:")+toQt(b.id);
        if(empty){++countEmpty;wantedSpans.insert(requiredRows+1,4);wantedRows<<QStringLiteral("empty:")+toQt(b.id);requiredRows+=2;}
        else {
            const auto first=std::max(begin,slice.first),last=std::min(end,slice.last);
            for(auto ordinal=first;ordinal<last;++ordinal){
                const auto& item=b.items[ordinal-begin];
                const int row=requiredRows+1+int(ordinal-first);
                wantedRows<<QStringLiteral("item:")+toQt(item.id);
                if(playing&&playing->id==item.id){wantedNow=row;wantedSpans.insert(row,4);}
                if(next&&next->id==item.id){wantedNext=row;wantedSpans.insert(row,4);}
            }
            requiredRows+=1+static_cast<int>(last-first);
        }
    }
    // When only a single ordinary row is inserted/deleted, shift existing
    // Qt rows instead of replacing every cell below the changed position.
    if(manualEdit&&std::abs(playlist_->rowCount()-requiredRows)==1){
        QStringList existing;
        for(int r=0;r<playlist_->rowCount();++r){
            const auto* cell=playlist_->item(r,0);
            if(!cell){existing<<QStringLiteral("unknown");continue;}
            const auto kind=cell->data(Qt::UserRole).toString();
            existing<<(kind.isEmpty()?QStringLiteral("warning"):kind+":"+cell->data(Qt::UserRole+(kind=="item"?2:1)).toString());
        }
        const bool inserting=requiredRows>playlist_->rowCount();
        const auto& longer=inserting?wantedRows:existing;
        const auto& shorter=inserting?existing:wantedRows;
        qsizetype at=0;
        while(at<shorter.size()&&longer[at]==shorter[at])++at;
        bool single=longer.size()==shorter.size()+1&&at<longer.size()&&longer[at].startsWith("item:");
        for(qsizetype i=at;single&&i<shorter.size();++i)single=shorter[i]==longer[i+1];
        // Do not shift live card widgets. Only optimize rows after both cards.
        if(single&&at>std::max(wantedNow,wantedNext)){
            if(inserting&&wantedSpans.value(int(at),1)==1)playlist_->insertRow(int(at));
            else if(!inserting&&!playlist_->cellWidget(int(at),0)&&playlist_->columnSpan(int(at),0)==1)playlist_->removeRow(int(at));
        }
    }
    bool sameSpans=playlist_->rowCount()==requiredRows;
    if(sameSpans)for(int row=0;row<requiredRows;++row){
        if(playlist_->columnSpan(row,0)!=wantedSpans.value(row,1)){sameSpans=false;break;}
    }
    if(manualEdit&&sameSpans&&wantedRows.size()==requiredRows&&playlist_->columnCount()==4){
        // A pure reorder within the displayed ordinary rows can move the cells
        // themselves. Do not recycle live cards, headers or partially visible moves.
        std::vector<int> changedRows;QHash<QString,int> sourceById;
        bool reusableOrder=true;
        for(int r=0;r<requiredRows;++r){
            const auto* cell=playlist_->item(r,0);
            if(!cell){reusableOrder=false;break;}
            const auto kind=cell->data(Qt::UserRole).toString();
            const auto identity=kind.isEmpty()?QStringLiteral("warning"):kind+":"+cell->data(Qt::UserRole+(kind=="item"?2:1)).toString();
            if(identity==wantedRows.at(r))continue;
            if(kind!="item"||!wantedRows.at(r).startsWith("item:")||
               wantedSpans.value(r,1)!=1||playlist_->cellWidget(r,0)||
               r<=std::max(wantedNow,wantedNext)||sourceById.contains(identity)){
                reusableOrder=false;break;
            }
            for(int c=0;c<4;++c)if(!playlist_->item(r,c))reusableOrder=false;
            if(!reusableOrder)break;
            sourceById.insert(identity,int(changedRows.size()));changedRows.push_back(r);
        }
        for(int r:changedRows)if(!sourceById.contains(wantedRows.at(r)))reusableOrder=false;
        if(reusableOrder&&!changedRows.empty()){
            std::vector<std::array<QTableWidgetItem*,4>> cells(changedRows.size());
            for(std::size_t i=0;i<changedRows.size();++i)for(int c=0;c<4;++c)
                cells[i][c]=playlist_->takeItem(changedRows[i],c);
            for(int r:changedRows){
                auto& source=cells[std::size_t(sourceById.value(wantedRows.at(r)))];
                for(int c=0;c<4;++c)playlist_->setItem(r,c,source[c]);
            }
        }
    }
    if(!sameSpans)playlist_->clearSpans();
    const auto ensureSpan=[this](int row,int columns){if(playlist_->columnSpan(row,0)!=columns)playlist_->setSpan(row,0,1,columns);};
    // Um ajuste no fim da lista nao precisa destruir os cartoes ativos.
    // Reutilizar somente se a ocorrencia, funcao e linha forem identicas.
    const auto sameCard=[this](int row,const QString& id,const QString& role,int itemType){
        if(row<0||row>=playlist_->rowCount()||!playlist_->cellWidget(row,0))return false;
        const auto* item=playlist_->item(row,0);
        return item&&item->data(Qt::UserRole+2).toString()==id&&item->data(Qt::UserRole+6).toString()==role&&item->data(Qt::UserRole+21).toInt()==itemType;
    };
    const bool keepNow=playing&&sameCard(wantedNow,toQt(playing->id),"card-now",int(playing->type));
    const bool keepNext=next&&sameCard(wantedNext,toQt(next->id),"card-next",int(next->type));
    if(!keepNow){gradeNowDetails_=nullptr;gradeNowTitle_=nullptr;gradeNowTime_=nullptr;
        gradeNowProgress_=nullptr;gradeNowScheduled_=nullptr;}
    if(!keepNext){gradeNextDetails_=nullptr;gradeNextTitle_=nullptr;gradeNextTime_=nullptr;gradeNextScheduled_=nullptr;}
    for(int r=0;r<playlist_->rowCount();++r){
        if((keepNow&&r==wantedNow)||(keepNext&&r==wantedNext))continue;
        if(playlist_->cellWidget(r,0))playlist_->removeCellWidget(r,0);
    }
    if(playlist_->rowCount()!=requiredRows)playlist_->setRowCount(requiredRows);
    const int customRowHeight=catarina::visual::number(QSettings{},"visual/lista_altura",30,25,55);
    const QSettings cardSettings;
    const int cardExtra=std::max(0,catarina::visual::number(cardSettings,"visual/agora_fonte",16,12,24)-16)*2;
    const auto setHeight=[this](int row,int height){if(playlist_->rowHeight(row)!=height)playlist_->setRowHeight(row,height);};
    const auto assignCell=[this](int row,int col,QTableWidgetItem* cell)->QTableWidgetItem*{
        auto* old=playlist_->item(row,col);
        const auto role=cell->data(Qt::UserRole+6).toString();
        const bool dynamic=role=="future"||role=="history";
        cell->setData(Qt::UserRole+22,cell->toolTip());
        if(old && old->flags()==cell->flags() && (old->text()==cell->text()||(dynamic&&col==0)) && old->font()==cell->font() &&
           old->textAlignment()==cell->textAlignment() && old->background()==cell->background() &&
           old->foreground()==cell->foreground() && old->data(Qt::UserRole+22)==cell->data(Qt::UserRole+22)){
            bool same=true;
            for(int r:{0,1,2,5,6,7,8,20,21,23,24,25,26})if(old->data(Qt::UserRole+r)!=cell->data(Qt::UserRole+r)){same=false;break;}
            if(same){delete cell;return old;}
        }
        if(old&&dynamic&&old->data(Qt::UserRole+6)==cell->data(Qt::UserRole+6)){
            // Reuse ordinary cells even when another occurrence shifted into this row.
            // Preserve volatile estimate data only for the very same occurrence.
            if(old->data(Qt::UserRole+2)==cell->data(Qt::UserRole+2)&&
               old->data(Qt::UserRole+22)==cell->data(Qt::UserRole+22)){
                cell->setData(Qt::UserRole+4,old->data(Qt::UserRole+4));
                cell->setData(Qt::UserRole+9,old->data(Qt::UserRole+9));
                if(col==0)cell->setText(old->text());
                if(col==0||col==1)cell->setToolTip(old->toolTip());
            }
            *old=*cell;delete cell;return old;
        }
        playlist_->setItem(row,col,cell);return cell;
    };
    const auto writeIdentity=[this](QTableWidgetItem* cell,const Item& item){
        QStringList tracks,artists;
        if(item.type==ItemType::Music)for(const auto& key:musicIdentity(item)){
            if(key.kind==catarina::rules::Kind::Track)tracks<<toQt(key.value);
            else if(key.kind==catarina::rules::Kind::Artist)artists<<toQt(key.value);
        }
        cell->setData(Qt::UserRole+23,tracks);
        cell->setData(Qt::UserRole+24,artists);
    };
    int nextRow=0;
    if(noCivilDayItems){
        ++nextRow;
        auto* warning=new QTableWidgetItem("SEM PROGRAMAÇÃO DE HOJE — "+now.date().toString("dd/MM/yyyy")+". Confira GRADE/MAPA.");
        warning->setFlags(Qt::ItemIsEnabled);
        warning->setBackground(QColor("#53351f"));warning->setForeground(QColor("#ffe1a3"));
        clearCells(0,1,3);setHeight(0,29);
        assignCell(0,0,warning);ensureSpan(0,playlist_->columnCount());
    }
    std::size_t cursor=0;
    std::size_t shownItems=0;
    // Para um dia sem itens, exibir seus blocos vazios para edicao, ate 80.
    std::size_t emptyShown=0;
    const auto palette=catarina::ui::readPlaylistPalette(QSettings{});
    for(const auto& b:timeline_.blocks()) {
        const std::size_t blockBegin=cursor;
        const std::size_t blockEnd=cursor+b.items.size();
        const bool isEmpty=b.items.empty();
        const bool inHorizon=(toQt(b.date)>=date && toQt(b.date)<=limitDate);
        const bool visible=isEmpty
            ?(inHorizon && (slice.total==0 ? emptyShown<80 : (cursor>=slice.first&&cursor<slice.last)))
            :(slice.first<slice.last&&blockEnd>slice.first&&blockBegin<slice.last);
        cursor=blockEnd;
        if(!visible || (noCivilDayItems && b.date!=toStd(date)))continue;
        if(isEmpty)++emptyShown;
        const int header=nextRow++;
        const QString source=b.type==BlockType::Musical?QStringLiteral("GRADE"):QStringLiteral("MAPA");
        QString name=toQt(b.label).trimmed();
        const QString prefix=source+QStringLiteral(" / ");
        if(name.startsWith(prefix))name=name.mid(prefix.size()).trimmed();
        if(name.isEmpty() || name==source)
            name=b.type==BlockType::Musical?QStringLiteral("GRADE"):QStringLiteral("COMERCIAL");
        const QString blockLabel=QString("%1   %2%3   [%4 itens]")
            .arg(toQt(b.date), QTime(b.minuteOfDay/60,b.minuteOfDay%60).toString("HH:mm"),
                 b.hardStart?(b.flexibleStart?QStringLiteral("  ~ FLEXÍVEL"):QStringLiteral("  ! RÍGIDO")):QString())
            .arg(static_cast<qlonglong>(b.items.size()));
        auto* cell=new QTableWidgetItem(blockLabel);
        cell->setData(Qt::UserRole+20,(b.hardStart?(b.flexibleStart?QStringLiteral("~ FLEXÍVEL · "):QStringLiteral("! RÍGIDO · ")):QString())+name);
        cell->setData(Qt::UserRole,"block");
        cell->setData(Qt::UserRole+1,toQt(b.id));
        cell->setData(Qt::UserRole+61,b.type==BlockType::Musical?palette.gradeOutline:palette.mapOutline);
        const bool headerInHistory=timeline_.hasStarted() && onAirOrdinal!=std::numeric_limits<std::size_t>::max() && blockEnd<=onAirOrdinal;
        cell->setBackground(headerInHistory?palette.historyHeader:
            (b.hardStart?(b.flexibleStart?QColor("#e6b62f"):QColor("#a82934")):
                (b.type==BlockType::Musical?palette.gradeHeader:palette.mapHeader)));
        cell->setForeground(headerInHistory?palette.historyText:(b.hardStart?(b.flexibleStart?QColor("#181818"):QColor("#ffffff")):palette.blockText));
        cell->setToolTip(name+" — "+source+"\n"+(b.hardStart?(b.flexibleStart?QStringLiteral("HORÁRIO FIXO FLEXÍVEL (~) — "):QStringLiteral("HORÁRIO FIXO RÍGIDO (!) — ")):QString())+
            toQt(b.date)+" "+QTime(b.minuteOfDay/60,b.minuteOfDay%60).toString("HH:mm"));
        QFont font=cell->font();font.setBold(true);cell->setFont(font);
        clearCells(header,1,2);
        cell=assignCell(header,0,cell);
        ensureSpan(header,3);
        const auto total=catarina::blockDuration(b,[this](const Item& i){
            return i.durationSeconds>0?i.durationSeconds:probedDurationSeconds_.value(QDir::cleanPath(toQt(i.path)).toCaseFolded(),0);
        });
        const QString time=QString("%1:%2:%3").arg(qlonglong(total.seconds/3600),2,10,QChar('0'))
            .arg(qlonglong(total.seconds/60%60),2,10,QChar('0')).arg(qlonglong(total.seconds%60),2,10,QChar('0'));
        auto* durationCell=new QTableWidgetItem(total.partial?(total.seconds>0?time+"+":QStringLiteral("—")):time);
        durationCell->setTextAlignment(Qt::AlignRight|Qt::AlignVCenter);
        durationCell->setFont(font);durationCell->setForeground(cell->foreground());durationCell->setBackground(cell->background());
        durationCell->setData(Qt::UserRole,"block");durationCell->setData(Qt::UserRole+1,toQt(b.id));
        durationCell->setToolTip(total.partial?"Total conhecido; pausa, loop, leitura ou áudio sem duração tornam o bloco parcial.":"Soma nominal dos itens, sem descontar sobreposições da mixagem.");
        assignCell(header,3,durationCell);
        setHeight(header,29);
        if(isEmpty){
            const int r=nextRow++;
            auto* empty=new QTableWidgetItem("     BLOCO VAZIO / SEM ITENS — execução ignora sem esperar");
            empty->setData(Qt::UserRole,"empty");
            empty->setData(Qt::UserRole+1,toQt(b.id));
            empty->setForeground(QColor("#929eac"));
            clearCells(r,1,3);setHeight(r,29);
            assignCell(r,0,empty);
            ensureSpan(r,4);
        }
        const auto firstVisible=std::max(blockBegin,slice.first);
        const auto lastVisible=std::min(blockEnd,slice.last);
        for(std::size_t global=firstVisible;global<lastVisible;++global){
            const auto index=global-blockBegin;
            const auto& item=b.items[index];
            // AGORA e PRÓXIMO sao linhas especiais DENTRO da lista rolável.
            // Uma ocorrência só, no mesmo lugar da execução real.
            const bool onAirCard=playing && playing->id==item.id;
            const bool nextCard=next && next->id==item.id;
            if(onAirCard || nextCard){
                const int row=nextRow++;
                auto* placeholder=new QTableWidgetItem;
                placeholder->setData(Qt::UserRole,"item");
                placeholder->setData(Qt::UserRole+1,toQt(b.id));
                placeholder->setData(Qt::UserRole+2,toQt(item.id));
                placeholder->setData(Qt::UserRole+6,onAirCard?"card-now":"card-next");
                placeholder->setData(Qt::UserRole+21,int(item.type));
                writeIdentity(placeholder,item);
                placeholder->setToolTip(gradeDisplayTitle(item)+
                    (nextCard?"\nArraste para reorganizar o PRÓXIMO antes de tocar.":
                     "\nO audio no AR e protegido; botão direito para marcadores."));
                clearCells(row,1,3);
                assignCell(row,0,placeholder);
                ensureSpan(row,4);
                setHeight(row,(item.type==ItemType::Tts?(onAirCard?133:116):(onAirCard?103:86)) + cardExtra + (onAirCard?catarina::visual::number(cardSettings,"visual/agora_altura",0,0,60):0));
                if(!((onAirCard&&keepNow&&row==wantedNow)||(nextCard&&keepNext&&row==wantedNext)))
                    playlist_->setCellWidget(row,0,createEmbeddedGradeCard(onAirCard));
                ++shownItems;
                continue;
            }
            const bool historical=timeline_.hasStarted() && onAirOrdinal!=std::numeric_limits<std::size_t>::max() && global<onAirOrdinal;
            const int row=nextRow++;
            ++shownItems;
            const bool onAir=playing&&playing->id==item.id;
            const bool upNext=next&&next->id==item.id;
            const bool ttsCommand=item.type==ItemType::Tts &&
                toQt(item.code).startsWith("TTS_",Qt::CaseInsensitive);
            const QString ttsIssue=ttsCommand?ttsValidationIssue(item,true,true):QString();
            const bool ttsReady=ttsCommand&&ttsIssue.isEmpty();
            const bool ttsRunning=ttsCommand&&ttsWorker_&&ttsWorker_->running(toQt(item.id));
            const bool missing=!ttsCommand&&
                ((item.type!=ItemType::Pause&&item.path.empty()&&!isHoraCertaItem(item))||
                 missingItems_.contains(toQt(item.id)));
            const bool pendingItem=catarina::forecast::isPendingItem(item);
            const bool absentPlaceholder=catarina::forecast::isMissingAudioPlaceholder(item);
            const bool ttsManual=ttsCommand&&toQt(item.path).endsWith(".manual.wav",Qt::CaseInsensitive);
            const bool clockCommand=ttsCommand&&ttsShortcuts_&&
                [&]{TtsShortcuts::Entry e;return ttsShortcuts_->byCode(toQt(item.code),e)&&e.isHour;}();
            const bool clockPreview=clockCommand&&!ttsReady&&ttsValidationIssue(item,false,true).isEmpty();
            const QString state=ttsCommand?(ttsReady?QStringLiteral("PRONTO"):
                ttsRunning?QStringLiteral("GERANDO"):
                clockPreview?QStringLiteral("HORA PREV."):
                ttsRetryAfter_.value(toQt(item.id))>QDateTime::currentDateTime()?QStringLiteral("ERRO"):
                clockCommand&&(!ttsManual||ttsHourManualArmed_.contains(toQt(item.id)))?QStringLiteral("AGUARDA"):
                ttsManual?QStringLiteral("MANUAL"):QStringLiteral("PENDENTE")):
                absentPlaceholder?"AUSENTE":pendingItem?"PENDENTE":missing?"AUSENTE":onAir?"NO AR":upNext?"PRÓXIMO":QString();
            // Destaques operacionais: PAUSA, TRILHA e LEITURA são obstáculos na fila.
            const QString obstacle=pendingItem?QString():item.type==ItemType::Pause?QStringLiteral("pause"):
                item.type==ItemType::Track?QStringLiteral("track"):
                item.type==ItemType::Txt?QStringLiteral("txt"):QString();
            const auto util=gradeUsefulDurations_.find(item.id);
            const int probedSeconds=item.durationSeconds>0?0:probedDurationSeconds_.value(QDir::cleanPath(toQt(item.path)).toCaseFolded(),0);
            const int displayedSeconds=item.durationSeconds>0?item.durationSeconds:probedSeconds;
            // R21U: a palavra "ÚTIL" era cortada na coluna TEMPO. O símbolo ≈
            // identifica a estimativa; a explicação completa fica no tooltip.
            const bool useful=util!=gradeUsefulDurations_.end();
            const int provisional=item.type==ItemType::Music?210:item.type==ItemType::Vinheta?18:
                item.type==ItemType::Commercial?30:isHoraCertaItem(item)?12:60;
            const bool estimated=displayedSeconds<=0&&!pendingItem&&!missing&&
                item.type!=ItemType::Pause&&item.type!=ItemType::Txt&&item.type!=ItemType::Track;
            const QString durationText=useful
                ?QStringLiteral("≈ ")+clockForSeconds(util->second)
                :(displayedSeconds>0?clockForSeconds(displayedSeconds):estimated?
                  QStringLiteral("≈ ")+clockForSeconds(provisional):QStringLiteral("--:--"));
            const auto tooltip=gradeMarkerDetails_.value(toQt(item.id));
            // A duração vai na última coluna. O horário de entrada da
            // programação corrida é calculado depois, na PRIMEIRA coluna.
            const QString textTime=pendingItem?QStringLiteral("00:00"):
                item.type==ItemType::Track
                ?QStringLiteral("LOOP"):
                (item.type==ItemType::Pause || item.type==ItemType::Txt)
                    ?QStringLiteral("—"):durationText;
            const QString ttsFullTitle=ttsCommand?gradeDisplayTitle(item):QString();
            const QString itemTitle=catarina::streaming::isItem(item)?QStringLiteral("STREAMING • ")+toQt(item.title):ttsCommand?
                QStringLiteral("🎙 ")+ttsFullTitle+
                (clockCommand?QStringLiteral("  · RELOGIO REAL"):QString()) :
                item.type==ItemType::Txt?
                QStringLiteral("MINI PLAYLIST • ")+playlistVisibleTitle(toQt(item.title)):
                item.type==ItemType::Track&&!pendingItem?
                QStringLiteral("⟲ ")+playlistVisibleTitle(toQt(item.title)):
                playlistVisibleTitle(toQt(item.title));
            const QString historyFlag=fixedSkipped_.contains(toQt(item.id))?QStringLiteral("PULADO · "):fixedInterrupted_.contains(toQt(item.id))?QStringLiteral("INTERROMPIDO · "):QString();
            const QStringList columns{QStringLiteral("—"),historical?historyFlag+itemTitle:itemTitle,
                                      historical?QString():state,textTime};
            setHeight(row,playlist_->isColumnHidden(1)?std::max(48,customRowHeight):(historical?std::max(25,customRowHeight-5):customRowHeight));
            const bool highlightedJingle=!historical&&b.type==BlockType::Musical&&
                item.type==ItemType::Vinheta&&cardSettings.value("playlist/highlight_jingles",true).toBool();
            const QColor rowBg=historical?(global%2?palette.historyB:palette.historyA):highlightedJingle?palette.jingleBg:
                (b.type==BlockType::Musical
                    ?(global%2?palette.gradeB:palette.gradeA)
                    :(global%2?palette.mapB:palette.mapA));
            const QColor bg=ttsCommand&&!historical?
                (ttsReady?QColor("#174b3f"):QColor("#534321")):
                missing&&!historical?QColor("#68272b"):
                (!historical&&obstacle=="pause"?QColor("#514015"):
                 (!historical&&obstacle=="track"?QColor("#164b56"):
                  (!historical&&obstacle=="txt"?QColor("#493364"):rowBg)));
            const QColor fg=historical?palette.historyText:
                (missing?QColor("#ffe1d9"):highlightedJingle?palette.jingleText:
                    (b.type==BlockType::Musical?palette.gradeText:palette.mapText));
            // Do not reconstruct four Qt items for unchanged ordinary rows.
            // Exclude TTS/Hora Certa (live status), and keep base marker tooltip,
            // identity, duration, palette and block membership in the signature.
            const bool reusable=!ttsCommand&&!isHoraCertaItem(item);
            const QString itemIconId=gradeIconId(item,cardSettings);
            const QStringList visualKey{toQt(b.id),toQt(item.id),toQt(item.title),toQt(item.path),toQt(item.code),
                QString::number(int(item.type)),historyFlag+itemTitle,state,textTime,tooltip,obstacle,itemIconId,
                QString::number(historical),QString::number(useful),durationText,bg.name(QColor::HexArgb),fg.name(QColor::HexArgb),
                (b.type==BlockType::Musical?palette.gradeOutline:palette.mapOutline).name()};
            const auto* existing=playlist_->item(row,0);
            if(reusable&&existing&&playlist_->item(row,1)&&playlist_->item(row,2)&&playlist_->item(row,3)){
                const auto oldKey=existing->data(Qt::UserRole+25).toStringList();
                if(oldKey==visualKey)continue;
                // Inserir/excluir alterna a cor de todas as linhas seguintes.
                // Se apenas a paleta mudou, atualizar as cores em vez de alocar células.
                if(oldKey.size()==visualKey.size()&&oldKey.mid(0,oldKey.size()-2)==visualKey.mid(0,visualKey.size()-2)){
                    for(int col=0;col<4;++col){
                        auto* c=playlist_->item(row,col);
                        if(c->background().color()!=bg)c->setBackground(bg);
                        if(c->foreground().color()!=fg)c->setForeground(fg);
                    }
                    playlist_->item(row,0)->setData(Qt::UserRole+25,visualKey);
                    continue;
                }
            }
            for(int col=0;col<4;++col){
                auto* c=new QTableWidgetItem(columns[col]);
                if(col==1){c->setIcon(catarina::icons::icon(itemIconId));c->setData(Qt::UserRole+26,itemIconId);}
                c->setData(Qt::UserRole,"item");
                c->setData(Qt::UserRole+1,toQt(b.id));
                c->setData(Qt::UserRole+61,b.type==BlockType::Musical?palette.gradeOutline:palette.mapOutline);
                c->setData(Qt::UserRole+2,toQt(item.id));
                c->setData(Qt::UserRole+6,historical?QStringLiteral("history"):QStringLiteral("future"));
                c->setData(Qt::UserRole+7,historical?QString():obstacle);
                if(col==1){
                    c->setToolTip(toQt(item.title)+(ttsCommand?
                        "\nCodigo: "+toQt(item.code)+"\nArquivo: "+toQt(item.path)+
                        "\nStatus: "+state+
                        (ttsIssue.isEmpty()?QString():"\nMotivo: "+ttsIssue)+
                        (ttsLastError_.value(toQt(item.id)).isEmpty()?QString():
                            "\nGerador: "+ttsLastError_.value(toQt(item.id)))+
                        "\nClique direito para detalhes, gerar ou ouvir":QString())+
                        (tooltip.isEmpty()?QString():"\n"+tooltip));
                    c->setData(Qt::UserRole+8,itemTitle);  // Título original, nunca sobrescrever no cálculo.
                }
                else if(col==3){
                    QString explanation=ttsCommand?
                        (ttsReady?QStringLiteral("TTS gerado e validado. Áudio pronto para pré-escuta."):
                            clockCommand && state=="AGUARDA"
                                ?QStringLiteral("Hora Certa: geração aguardando a entrada ser a próxima e faltar até 75 segundos. Não tocará minutos antigos.")
                                :QStringLiteral("TTS ainda nao liberado: ")+ttsIssue):
                        pendingItem?
                        QStringLiteral("ÁUDIO AUSENTE/PENDENTE: não é reproduzido; 0 segundos na previsão."):
                        item.type==ItemType::Track
                        ?QStringLiteral("TRILHA em loop: horário de entrada previsível; saída depende de PRÓXIMO."):
                        useful?QStringLiteral("Tempo útil estimado: ")+clockForSeconds(util->second)
                              :estimated?QStringLiteral("Duração provisória: ")+durationText+QStringLiteral(" — aguardando leitura do arquivo.")
                              :QStringLiteral("Duração do item: ")+durationText;
                    if(!tooltip.isEmpty())explanation+="\n"+tooltip;
                    c->setToolTip(explanation);
                }
                else if(!tooltip.isEmpty())c->setToolTip(tooltip);
                if(col==1&&highlightedJingle){QFont f=c->font();f.setBold(true);c->setFont(f);}
                if(col==3){
                    QFont f=c->font();f.setBold(true);f.setPointSizeF(std::max(8.0,f.pointSizeF()-0.4));c->setFont(f);
                }
                if(col==0){
                    c->setTextAlignment(Qt::AlignCenter);
                    c->setData(Qt::UserRole+5,tooltip); // tooltip base de marcadores
                    if(reusable)c->setData(Qt::UserRole+25,visualKey);
                    writeIdentity(c,item);
                    QFont f=c->font();f.setBold(true);f.setPointSizeF(std::max(8.0,f.pointSizeF()-0.5));c->setFont(f);
                }else if(col==1){
                    // Reduz discretamente a fonte da GRADE e conserva o nome integral
                    // no tooltip; não modifica título ou caminho do arquivo real.
                    QFont f=c->font();f.setPointSizeF(std::max(8.0,f.pointSizeF()-0.6));c->setFont(f);
                }
                if(col==2 || col==3){
                    c->setTextAlignment(Qt::AlignCenter);
                    if(state=="NO AR"||state=="PRÓXIMO"){
                        QFont f=c->font();f.setBold(true);c->setFont(f);
                    }
                }
                c->setBackground(bg);
                c->setForeground(fg);
                if(historical){
                    QFont old=c->font();old.setBold(false);c->setFont(old);
                }
                assignCell(row,col,c);
            }
        }
    }
    int restoredRow=-1;
    const QString chosenItemKey=toQt(chosenId),chosenBlockKey=toQt(chosenBlock);
    for(int row=0;row<playlist_->rowCount();++row){
        const auto* c=playlist_->item(row,0);
        if(c&&((!chosenItemKey.isEmpty()&&c->data(Qt::UserRole+2).toString()==chosenItemKey)||
            (chosenItemKey.isEmpty()&&!chosenBlockKey.isEmpty()&&c->data(Qt::UserRole+1).toString()==chosenBlockKey&&
             c->data(Qt::UserRole).toString()=="block"))){
            // selectRow sozinho pode nao atualizar currentRow (alvo do Delete).
            playlist_->setCurrentCell(row,0,QItemSelectionModel::ClearAndSelect|QItemSelectionModel::Rows);
            restoredRow=row;break;
        }
    }
    playlist_->verticalScrollBar()->setValue(previousScroll);
    bool anchorRestored=false;
    for(const auto& anchor:anchors){
        for(int row=0;row<playlist_->rowCount();++row){
            const auto* cell=playlist_->item(row,0);
            if(!cell || cell->data(Qt::UserRole).toString()!=anchor.kind ||
               cell->data(Qt::UserRole+(anchor.kind=="item"?2:1)).toString()!=anchor.id)continue;
            auto* bar=playlist_->verticalScrollBar();
            bar->setValue(bar->value()+playlist_->rowViewportPosition(row)-anchor.y);
            anchorRestored=true;break;
        }
        if(anchorRestored)break;
    }
    if(preferredItem&&restoredRow>=0){
        // Preserve a rolagem quando o sucessor ja estiver visivel.
        const auto rect=playlist_->visualItemRect(playlist_->item(restoredRow,0));
        if(!playlist_->viewport()->rect().intersects(rect))
            playlist_->scrollToItem(playlist_->item(restoredRow,0),QAbstractItemView::EnsureVisible);
    }
    updateSelectedTtsPanel();
    updateLastPlayedFooter();
    applyPlaylistAppearance(wantedNow,wantedNext,true); // sem varrer todas as linhas duas vezes
    playlist_->setUpdatesEnabled(true);
    playlist_->verticalHeader()->viewport()->update();
    if(playlistViewLabel_){
        const QString mode=playlistEditingHold_?"CONSULTA / EDIÇÃO | T centraliza":playlistFollowOnAir_?"NO AR":
            (playlistManualDate_.isEmpty()&&!playlistFocusBlockId_.empty()?"FIXO":
             QString("CONSULTA %1 %2h").arg(playlistManualDate_)
             .arg(playlistManualMinute_/60,2,10,QChar('0')));
        playlistViewLabel_->setText(QString("%1 | -%2 itens | +%3h (~%4) | %5 linhas de %6 itens")
            .arg(mode)
            .arg(static_cast<qulonglong>(slice.focus-slice.first))
            .arg(playlistAheadHours_)
            .arg(clockForSeconds(slice.estimatedAheadSeconds))
            .arg(static_cast<qulonglong>(shownItems))
            .arg(static_cast<qulonglong>(slice.total)));
    }
    if(playlistMoreButton_)
        playlistMoreButton_->setEnabled(playlistAheadHours_<24 && slice.last<slice.total &&
            slice.estimatedAheadSeconds>=playlistAheadHours_*3600);
    if(playlistMoreHistoryButton_)
        playlistMoreHistoryButton_->setEnabled(slice.first>0);
    const auto tableMs=perf.elapsed();
    refreshNowPlaying();
    // Manual edits can paint immediately; coalesce the expensive forecast on
    // a short GUI timer. Automatic transitions still update synchronously.
    if(manualEdit&&manualForecastTimer_)manualForecastTimer_->start();
    else {if(manualForecastTimer_)manualForecastTimer_->stop();refreshEstimates();refreshFixedIndicator();}
    const auto elapsed=perf.elapsed();
    if(elapsed>=(manualEdit?40:250))appendOccurrence("PERF_GRADE",QString("VISUAL total=%1ms fila=%2ms marcadores=%3ms tabela=%4ms pos_tabela=%5ms linhas=%6")
        .arg(elapsed).arg(queueMs).arg(markersMs-queueMs).arg(tableMs-markersMs).arg(elapsed-tableMs).arg(nextRow));
    if(centerNewItem){
        QTimer::singleShot(0,this,[this,onAirId]{
            const auto current=timeline_.current();
            if(QSettings().value("playlist/holdSeconds",120).toInt()>0&&playlistFollowOnAir_&&!playlistEditingHold_&&current&&toQt(current->id)==onAirId)centerOnAir();
        });
    }
}

void MainWindow::refreshFixedIndicator() {
    if(!fixedAlertPanel_ || !nextFixedLabel_ || !locateFixedButton_) return;
    const auto now=QDateTime::currentDateTime();
    const auto localDate=toStd(now.date().toString("yyyy-MM-dd"));
    const auto millis=now.time().msecsSinceStartOfDay();
    const auto triggered=toStd(lastTriggeredFixedSlot_);
    // Preserva o registro de ocorrencias anterior, independente do aviso visual.
    const auto diagnostic=catarina::nextFixedForIndicator(
        timeline_,localDate,millis,triggered,fixedWaiting_,recordedFixedSlots_);
    if(diagnostic){
        const auto delay=diagnostic->millisecondsUntil;
        const QString key=toQt(diagnostic->date+"|"+std::to_string(diagnostic->minuteOfDay));
        if(delay < -5000 && timeline_.hasStarted() && toQt(diagnostic->blockId)!=flexPendingBlock_ && !missedFixedSlots_.contains(key)){
            missedFixedSlots_.insert(key);
            appendOccurrence("FIXO_VENCIDO",key+" — nao foi disparado retroativamente");
        }
        if(delay>=0 && delay<=300000 && timeline_.hasStarted() && !manuallyPaused_ && !programmedPause_ && !warnedFixedSlots_.contains(key)){
            warnedFixedSlots_.insert(key);
            appendOccurrence("AVISO_5_MIN", "Proximo FIXO: "+key);
        }
    }
    const QSettings settings;
    int warningMinutes=settings.value("fixed/warningMinutes",5).toInt();
    if(warningMinutes!=1 && warningMinutes!=3 && warningMinutes!=5 && warningMinutes!=10 && warningMinutes!=15)warningMinutes=5;
    const auto match=catarina::nextFixedForWarning(timeline_,localDate,millis,triggered,
        fixedWaiting_,recordedFixedSlots_,settings.value("fixed/indicator",true).toBool()?warningMinutes:0,
        toStd(flexPendingBlock_));
    if(!match){
        fixedAlertPanel_->hide();nextFixedBlockId_.clear();locateFixedButton_->setEnabled(false);
        return;
    }
    nextFixedBlockId_=toQt(match->blockId);
    const auto pending=match->millisecondsUntil;
    const bool urgent=(pending>=0 && pending<=60000);
    locateFixedButton_->setEnabled(true);
    const QString date=QDate::fromString(toQt(match->date),"yyyy-MM-dd").toString("dd/MM/yyyy");
    const QString hour=QTime(match->minuteOfDay/60,match->minuteOfDay%60).toString("HH:mm");
    const QString source=match->type==BlockType::Commercial ? "MAPA" : "GRADE";
    QString state;
    if(match->millisecondsUntil < 0) {
        const qint64 late=(-match->millisecondsUntil+999)/1000;
        state=(late<=5 ? QString("ATRASO DE %1s — JANELA DE DISPARO").arg(late)
                       : QString("ATRASADO HÁ %1s — NÃO DISPARA RETROATIVAMENTE").arg(late));
    } else {
        const qint64 seconds=(match->millisecondsUntil+999)/1000;
        const qint64 days=seconds/86400;
        const qint64 hours=(seconds%86400)/3600;
        const qint64 mins=(seconds%3600)/60;
        const qint64 secs=seconds%60;
        const QString clock=QString("%1:%2:%3")
            .arg(hours,2,10,QChar('0')).arg(mins,2,10,QChar('0'))
            .arg(secs,2,10,QChar('0'));
        state=seconds==0 ? "AGORA" :
            (days>0 ? QString("FALTAM %1d %2").arg(days).arg(clock)
                    : QString("FALTAM %1").arg(clock));
    }
    if(urgent && pending>0)state.prepend("ATENÇÃO: ATÉ 1 MINUTO  |  ");
    if(!timeline_.hasStarted()) state+="  |  AR PARADO";
    else if(manuallyPaused_ || programmedPause_) state+="  |  AR PAUSADO";
    else if(match->isCurrentWaitingBlock) state+="  |  AGUARDANDO";
    if(!fixedJournalUsable_)state+="  |  REGISTRO DO FIXO INDISPONÍVEL: DISPARO BLOQUEADO";
    if(toQt(match->blockId)==flexPendingBlock_)state="AGUARDANDO TÉRMINO DO ÁUDIO";
    const bool pulse=pending>=0&&pending<=10000&&(now.time().second()%2==0);
    const bool bright=urgent && (pending>10000 || pulse);
    const QString fixedStyle=match->flexible ?
        (bright?"QLabel#fixedIndicator{color:#181818;background:#ffdb63;border:2px solid white;border-radius:5px;padding:3px;font-weight:bold;}":"QLabel#fixedIndicator{color:#181818;background:#e6b62f;border:2px solid #e6b62f;border-radius:5px;padding:3px;font-weight:bold;}"):
        (bright?"QLabel#fixedIndicator{color:white;background:#ed4753;border:2px solid white;border-radius:5px;padding:3px;font-weight:bold;}":"QLabel#fixedIndicator{color:white;background:#a82934;border:2px solid #a82934;border-radius:5px;padding:3px;font-weight:bold;}");
    if(nextFixedLabel_->styleSheet()!=fixedStyle)nextFixedLabel_->setStyleSheet(fixedStyle);
    nextFixedLabel_->setText(QString("%1  %2 %3 | %4 | %5")
        .arg(match->flexible?QStringLiteral("~ FIXO FLEXÍVEL"):QStringLiteral("! FIXO RÍGIDO"),date,hour,source,state));
    fixedAlertPanel_->show();
}

void MainWindow::locateNextFixedBlock(){
    if(nextFixedBlockId_.isEmpty()||!playlist_)return;
    const QString today=QDate::currentDate().toString("yyyy-MM-dd");
    bool found=false;
    for(const auto& b:timeline_.blocks())if(toQt(b.id)==nextFixedBlockId_){
        if(toQt(b.date)<today || toQt(b.date)>QDate::currentDate().addDays(1).toString("yyyy-MM-dd")){
            statusLabel_->setText("O próximo FIXO está fora da janela atual de programação.");
            return;
        }
        found=true;break;
    }
    if(!found)return;
    clearPlaylistActivity();
    playlistFollowOnAir_=false;
    playlistManualMinute_=-1;
    playlistFocusBlockId_=toStd(nextFixedBlockId_);
    playlistHistoryItems_=catarina::kDefaultPlaylistHistoryItems;
    playlistAheadHours_=3;
    playlistManualDate_.clear();
    refreshPlaylist();
    for(int row=0;row<playlist_->rowCount();++row){
        auto* cell=playlist_->item(row,0);
        if(cell&&cell->data(Qt::UserRole).toString()=="block"&&
           cell->data(Qt::UserRole+1).toString()==nextFixedBlockId_){
            playlist_->scrollToItem(cell,QAbstractItemView::PositionAtCenter);return;
        }
    }
}

std::vector<catarina::punctuality::ProgramSchedule> MainWindow::monitoredRadioSchedules() const{
    std::vector<catarina::punctuality::ProgramSchedule> schedules;
    for(const auto& program:readRadioPrograms()){
        if(!program.enabled || program.code.empty() || program.startMinute<0 ||
           program.startMinute>=1440)continue;
        catarina::punctuality::ProgramSchedule schedule;
        schedule.id=toQt(program.code);
        schedule.name=toQt(program.name.empty()?program.code:program.name);
        schedule.startTime=QTime(program.startMinute/60,program.startMinute%60);
        schedule.monitored=program.monitorPunctuality;
        schedule.toleranceMinutes=program.punctualityToleranceMinutes;
        schedule.openingAudioPath=toQt(program.openingAudioPath);
        // Programacao da Radio: domingo bit 0. Pontualidade: segunda bit 0.
        schedule.weekdaysMask=0;
        for(int i=0;i<7;++i)if(program.daysMask&(1u<<i))
            schedule.weekdaysMask|=1<<((i+6)%7);
        schedules.push_back(std::move(schedule));
    }
    return schedules;
}

void MainWindow::refreshEstimates() {
    const int customRowHeight=catarina::visual::number(QSettings{},"visual/lista_altura",30,25,55);
    catarina::performance::Scope monitorScope(performanceMonitor_,catarina::performance::Operation::Forecast);
    if(!playlist_)return;
    QElapsedTimer forecastPerf;forecastPerf.start();
    const auto current=timeline_.current();
    const auto now=QDateTime::currentDateTime();
    const auto setForecastLabel=[](QLabel* label,const QDateTime& when,
                                   const QString& missing,bool conditional=false,bool approximate=false){
        if(!label)return;
        // Em cartões estreitos, manter o detalhe integral no tooltip,
        // mostrando uma legenda compacta que caiba abaixo do cronômetro.
        const QString shortMissing=missing.startsWith(QStringLiteral("Após TRILHA"))
            ?QStringLiteral("APÓS TRILHA • PRÓXIMO"):
            missing.startsWith(QStringLiteral("Após PAUSA"))
            ?QStringLiteral("APÓS PAUSA • CONTINUAR"):
            missing.size()>28?QStringLiteral("SEM PREVISÃO"):missing;
        const QString prefix=conditional?QStringLiteral("SE CONTINUAR  "):
            approximate?QStringLiteral("≈ PREVISTA  "):QStringLiteral("PREVISTA  ");
        label->setText(when.isValid()?prefix+when.toString("HH:mm:ss"):shortMissing);
        label->setToolTip(when.isValid()
            ?QStringLiteral("Entrada estimada: ")+when.toString("dd/MM/yyyy HH:mm:ss")+
                 (conditional?QStringLiteral("\nCONDICIONAL: depende de PAUSA, TRILHA, TXT ou FIXO."):
                    approximate?QStringLiteral("\nEstimativa: duracao provisoria de audio."):
                        QStringLiteral("\nPrevisão dinâmica, não horário fixo."))
            :missing);
    };
    if(!QApplication::activeModalWidget())beginUpcomingDurationScan();
    if(!current){
        if(premiumPauseCaption_)premiumPauseCaption_->setText("Ⅱ  PRÓXIMA PAUSA");
        nextPauseLabel_->setText("SEM PAUSA PREVISTA");
        premiumPauseDeadline_=QDateTime();premiumBlockDeadline_=QDateTime();
        if(premiumPauseEta_)premiumPauseEta_->setText("SEM PAUSA");
        if(premiumBlockEta_)premiumBlockEta_->setText("--:--:--");
        setForecastLabel(premiumPauseClock_,{},"SEM PREVISÃO");
        setForecastLabel(premiumBlockClock_,{},"SEM PREVISÃO");
        return;
    }
    // Motor de audio nao e modificado: apenas consultamos o tempo restante,
    // o estado do MIX e a configuracao de marcadores previamente cacheada.
    const bool lab=mixOnPlay_&&mixOnPlay_->isChecked();
    const bool mixActive=airMix_&&airMix_->active();
    const bool playing=horaMix_&&horaMix_->active()?!horaMix_->paused():
        (mixActive?!airMix_->paused():
        (arPlayer_->playbackState()==QMediaPlayer::PlayingState||(streamFx_&&streamFx_->playing())));
    const bool suspended=programmedPause_||manuallyPaused_||fixedWaiting_||!playing;
    std::optional<qint64> remainingMs;
    if(!suspended && horaMix_&&horaMix_->active()&&horaMix_->currentDuration()>0)
        remainingMs=horaMix_->currentRemaining();
    else if(!suspended && mixActive && airMix_->currentDuration()>0)
        remainingMs=std::max<qint64>(0,airMix_->currentRemaining());
    else if(!suspended && !mixActive && arPlayer_->duration()>0)
        remainingMs=std::max<qint64>(0,arPlayer_->duration()-arPlayer_->position());
    if(!streamId_.isEmpty()&&streamEnd_.isValid())remainingMs=std::max<qint64>(0,now.msecsTo(streamEnd_));
    if(!suspended && horaCertaActive_ && current && isHoraCertaItem(*current)){
        // O QMediaPlayer expõe apenas o TRECHO atual (FR/HORA/MIN), nao a
        // locucao completa. Somar os trechos restantes para nao antecipar
        // incorretamente o proximo audio enquanto a Hora Certa esta NO AR.
        qint64 left=horaMix_&&horaMix_->active()?horaMix_->currentRemaining():
            (arPlayer_->duration()>0?
             std::max<qint64>(0,arPlayer_->duration()-arPlayer_->position()):4000);
        for(int i=horaCertaIndex_+1;i<horaCertaTrechos_.size();++i){
            const QString key=QDir::cleanPath(horaCertaTrechos_.at(i)).toCaseFolded();
            left+=horaCertaClipDurationMs_.value(key,4000);
        }
        remainingMs=left;
    }
    const auto firstCue=(!suspended&&horaMix_&&horaMix_->active())
        ?horaMix_->millisecondsToNextCue()
        :((!suspended&&mixActive)?airMix_->millisecondsToNextCue():std::optional<qint64>{});

    // Arquivos que ainda nao possuem duracao sao consultados no probe silencioso.
    // Esta funcao NAO executa a leitura no AR e NAO altera a ordem da fila.
    refreshMarkerForecast();
    // Reutilizar somente a base estatica; o relogio e a posicao sao dinamicos.
    const bool rebuildBasis=!forecastBasisReady_ || forecastBasisEpoch_!=markerForecastEpoch_ ||
        forecastBasisLab_!=lab;
    if(rebuildBasis){
        forecastBaseDurations_.clear();forecastBaseLeads_.clear();
        struct ForecastAudio {std::optional<catarina::mix::PlaybackWindow> window;
                              catarina::mix::Profile profile;};
        ForecastAudio previousAudio;
        std::size_t count=0;
        for(const auto& block:timeline_.blocks())count+=block.items.size();
        forecastBaseDurations_.reserve(count);forecastBaseLeads_.reserve(count);
        const Item* previous=nullptr;
        bool previousDifferentBlock=false;
        for(const auto& block:timeline_.blocks()){
            for(const auto& item:block.items){
                const QString id=toQt(item.id);
                const int probed=item.durationSeconds>0?0:probedDurationSeconds_.value(QDir::cleanPath(toQt(item.path)).toCaseFolded(),0);
                const qint64 rawMs=std::int64_t(item.durationSeconds>0?item.durationSeconds:probed)*1000;
                ForecastAudio currentAudio;
                currentAudio.profile=forecastProfiles_.value(id,catarina::mix::Profile{});
                if(!catarina::forecast::isPendingItem(item) && item.type!=ItemType::Pause && item.type!=ItemType::Txt && !catarina::streaming::isItem(item) && rawMs>0){
                    std::string err;
                    const std::optional<catarina::AudioMarkers> markers=lab?
                        forecastMarkers_.value(id,std::nullopt):std::nullopt;
                    currentAudio.window=catarina::mix::playbackWindow(markers,rawMs,err);
                    if(!currentAudio.window && !lab)
                        currentAudio.window=catarina::mix::PlaybackWindow{0,rawMs,rawMs};
                }
                const qint64 effective=catarina::forecast::isPendingItem(item)?0:lab && currentAudio.window?
                    currentAudio.window->durationMs:
                    lab && forecastMarkers_.contains(id) && rawMs>0 && !currentAudio.window?
                        0:rawMs;
                forecastBaseDurations_[item.id]=effective;
                if(previous && lab && currentAudio.window &&
                   previousAudio.window &&
                   !(block.hardStart&&previousDifferentBlock)){
                    const auto& outgoing=previousAudio;
                    const auto actual=catarina::mix::operationalOutgoingProfile(
                        previous->type,item.type,*outgoing.window,*currentAudio.window,outgoing.profile,currentAudio.profile.protectSpeech);
                    if(actual.style==catarina::mix::Style::DryOverlap && actual.overlapMs>0)
                        forecastBaseLeads_[previous->id]=actual.overlapMs;
                }
                previousAudio=std::move(currentAudio);
                previous=&item;
                previousDifferentBlock=false;
            }
            // No limite entre blocos FIXOS, a transicao nao e antecipada.
            previousDifferentBlock=true;
        }
        forecastBasisEpoch_=markerForecastEpoch_;forecastBasisLab_=lab;
        forecastBasisReady_=true;
    }
    // Ajustes dinamicos de Hora Certa e AR nao contaminam o cache.
    auto effectiveDurations=forecastBaseDurations_;
    const auto& outgoingLeads=forecastBaseLeads_;
    const auto basisMs=forecastPerf.elapsed();
    if(mixActive && current->type!=ItemType::Pause &&
       effectiveDurations[current->id]<=0 && airMix_->currentDuration()>0)
        effectiveDurations[current->id]=airMix_->currentDuration();

    // Hora Certa e dinamica: estimativa provisoria de 12 segundos no core.
    // Nunca varrer diretorios nem iniciar probes de voz na thread visual.
    // R21Z18D: horizonte ABSOLUTO (nao reseta em 00:00) e fallback
    // sinalizado quando MP3 ainda nao tem metadados. O motor e read-only.
    const int horizonHours=catarina::punctuality::QtBridge::readHorizon(QSettings());
    catarina::long_forecast::FixedClock forecastClock;
    forecastClock.localDate=toStd(now.date().toString("yyyy-MM-dd"));
    forecastClock.millisOfDay=now.time().msecsSinceStartOfDay();
    forecastClock.defaultWaitSeconds=QSettings().value("fixed/waitSeconds",120).toInt();
    forecastClock.recordedSlots=recordedFixedSlots_;
    if(!lastTriggeredFixedSlot_.isEmpty())forecastClock.recordedSlots.insert(toStd(lastTriggeredFixedSlot_));
    forecastClock.pendingFlexibleBlock=toStd(flexPendingBlock_);
    forecastClock.waitingCurrent=fixedWaiting_;
    forecastClock.overridesStops=QSettings().value("fixed/programmedPause",true).toBool();
    const bool forecastSuspended=manuallyPaused_||arDeviceNeedsConfirmation_||!fixedJournalUsable_||
        (!playing&&!programmedPause_&&!fixedWaiting_)||(programmedPause_&&!forecastClock.overridesStops);
    auto horizonInput=catarina::long_forecast::fromTimeline(
        timeline_,now.toMSecsSinceEpoch(),remainingMs,effectiveDurations,
        outgoingLeads,{},firstCue,forecastSuspended,forecastClock);
    QSet<QString> clockItems;
    for(const auto& event:horizonInput.ordered)
        if(event.kind==catarina::long_forecast::Kind::HoraCerta)
            clockItems.insert(toQt(event.itemId));
    catarina::long_forecast::Config horizonConfig;
    horizonConfig.horizonHours=horizonHours;
    const auto longResult=catarina::long_forecast::calculate(horizonInput,horizonConfig);
    const auto projectionMs=forecastPerf.elapsed();
    QHash<QString,std::optional<qint64>> offsets;
    QHash<QString,QString> reasons;
    QHash<QString,bool> approximateClock;
    QHash<QString,bool> conditionalClock;
    offsets.reserve(static_cast<qsizetype>(longResult.entries.size()));
    reasons.reserve(static_cast<qsizetype>(longResult.entries.size()));
    for(const auto& entry:longResult.entries){
        const QString id=toQt(entry.itemId);
        offsets.insert(id,entry.millisecondsFromNow);
        reasons.insert(id,QString::fromStdString(entry.warning));
        approximateClock.insert(id,entry.confidence!=catarina::long_forecast::Confidence::Exact);
        conditionalClock.insert(id,entry.confidence==catarina::long_forecast::Confidence::OperatorDependent);
    }
    QSet<QString> projectedSkipped;
    for(const auto& id:longResult.skippedByFixed){
        projectedSkipped.insert(toQt(id));
        reasons.insert(toQt(id),QStringLiteral("PREVISTO DESCARTE PELO FIXO"));
    }
    if(punctualityPanel_){
        const auto schedules=monitoredRadioSchedules();
        punctualityPanel_->setRegisteredPrograms(schedules);
        punctualityPanel_->setTimelineMarkers(timeline_);
        const auto programmed=catarina::punctuality::QtBridge::occurrences(
            catarina::punctuality::QtBridge::applyPreferences(schedules,QSettings()),
            now,horizonHours);
        const auto dashboard=catarina::punctuality::calculate(
            timeline_,std::move(horizonInput),programmed,horizonConfig);
        punctualityPanel_->setDashboard(dashboard);
    }
    const auto targetTime=[&](const QString& id)->QDateTime{
        if(!offsets.contains(id))return {};
        const auto ms=offsets.value(id);
        if(!ms || *ms<0 || *ms>7LL*24*3600*1000)return {};
        return now.addMSecs(*ms);
    };
    const auto unavailability=[&](const QString& id)->QString{
        const QString reason=reasons.value(id);
        if(reason=="APOS PAUSA MANUAL")return "Após PAUSA: depende de CONTINUAR";
        if(reason=="TRILHA EM LOOP")return "Após TRILHA: depende de PRÓXIMO";
        if(reason=="DURACAO DA LEITURA INDETERMINADA")return "Após LEITURA/TXT: duração ainda não previsível";
        if(reason=="DURACAO DO AUDIO DESCONHECIDA")return scanningDurations_?
            "Calculando duração de áudio anterior":"Duração de áudio anterior desconhecida";
        if(reason=="REPRODUCAO PAUSADA")return "AR parado ou pausado";
        return reason.isEmpty()?QStringLiteral("Horário indisponível"):reason;
    };
    const auto fmtCountdown=[](qint64 ms){
        const qint64 sec=std::max<qint64>(0,(ms+999)/1000);
        return QString("%1:%2:%3").arg(sec/3600,2,10,QChar('0'))
            .arg((sec%3600)/60,2,10,QChar('0'))
            .arg(sec%60,2,10,QChar('0'));
    };

    // R21W: TRILHA e PAUSA sao a MESMA barreira operacional para a
    // programacao corrida. Sua ENTRADA e calculavel; o fim nao e, porque
    // depende do comando manual do operador. O motor AR nao e alterado.
    const auto& nextStop=longResult.nextStop;
    const QString stopId=nextStop?toQt(nextStop->itemId):QString();
    const bool stopIsTrack=nextStop && nextStop->kind==catarina::long_forecast::Kind::TrackLoop;
    const bool trackOnAir=current->type==ItemType::Track;
    const bool pauseOnAir=programmedPause_ || current->type==ItemType::Pause;
    const QString stopName=stopIsTrack?QStringLiteral("TRILHA"):QStringLiteral("PAUSA");
    premiumPauseDeadline_=(trackOnAir||pauseOnAir)?QDateTime():targetTime(stopId);
    const QString stopMissing=trackOnAir?QStringLiteral("TRILHA em loop: depende de PRÓXIMO"):
        pauseOnAir?QStringLiteral("PAUSA ativa: depende de CONTINUAR"):
        stopId.isEmpty()?QStringLiteral("SEM PAUSA/TRILHA NA GRADE CARREGADA"):unavailability(stopId);
    if(premiumPauseCaption_)premiumPauseCaption_->setText(trackOnAir
        ?QStringLiteral("♫  TRILHA NO AR"):
        pauseOnAir?QStringLiteral("Ⅱ  PAUSA ATIVA"):
        stopIsTrack?QStringLiteral("♫  PRÓXIMA TRILHA"):
        QStringLiteral("Ⅱ  PRÓXIMA PAUSA"));
    if(nextPauseLabel_)nextPauseLabel_->setText(premiumPauseDeadline_.isValid()
        ?stopName+QStringLiteral(" PREVISTA PARA ")+premiumPauseDeadline_.toString("HH:mm:ss")
        :stopMissing);
    if(premiumPauseEta_){
        const bool reachable=nextStop&&premiumPauseDeadline_.isValid();
        premiumPauseEta_->setText(trackOnAir?QStringLiteral("EM LOOP"):
            pauseOnAir?QStringLiteral("00:00:00"):
            reachable?(approximateClock.value(stopId)?QStringLiteral("≈ "):QString())+
                fmtCountdown(nextStop->millisecondsFromNow):
            stopId.isEmpty()?QStringLiteral("SEM PARADA"):
            scanningDurations_?QStringLiteral("CALCULANDO"):QStringLiteral("SEM TEMPO"));
        premiumPauseEta_->setToolTip(reachable
            ?QStringLiteral("%1 estimada às %2 (%3)\n%4")
                .arg(stopName,premiumPauseDeadline_.toString("dd/MM HH:mm:ss"),
                     fmtCountdown(nextStop->millisecondsFromNow),
                     stopIsTrack?QStringLiteral("A trilha toca em loop até PRÓXIMO; a PAUSA depois dela depende do operador."):
                                 QStringLiteral("A PAUSA interrompe a sequência até CONTINUAR."))
            :stopMissing);
    }
    // Segundo campo reforca o horario de chegada a TRILHA, sem inventar
    // o horario da PAUSA posterior ao loop.
    if(premiumPauseClock_){
        if(trackOnAir){
            premiumPauseClock_->setText("AGUARDANDO PRÓXIMO");
            premiumPauseClock_->setToolTip(stopMissing);
        }else if(pauseOnAir){
            premiumPauseClock_->setText("AGUARDANDO CONTINUAR");
            premiumPauseClock_->setToolTip(stopMissing);
        }
        else setForecastLabel(premiumPauseClock_,premiumPauseDeadline_,stopMissing,
            conditionalClock.value(stopId),approximateClock.value(stopId));
        if(stopIsTrack && premiumPauseDeadline_.isValid())
            premiumPauseClock_->setToolTip("TRILHA prevista às "+premiumPauseDeadline_.toString("dd/MM HH:mm:ss")+
                "\nDepois do início, a programação depende de PRÓXIMO.");
    }

    // Proximo BLOCO: o seu primeiro item e a referencia. Se antes dele
    // houver PAUSA/TRILHA, nao fabricar um horario a partir dos minutos do TXT.
    premiumBlockDeadline_=QDateTime();
    QString blockId;
    QString blockReason="SEM BLOCO FUTURO";
    const auto currentBlock=timeline_.currentBlockId();
    bool passedCurrent=false;
    for(const auto& block:timeline_.blocks()){
        if(!passedCurrent){
            if(currentBlock && block.id==*currentBlock)passedCurrent=true;
            continue;
        }
        if(block.items.empty())continue;
        blockId=toQt(block.items.front().id);
        if(projectedSkipped.contains(blockId)){
            blockId.clear();
            for(const auto& item:block.items)if(!projectedSkipped.contains(toQt(item.id))){blockId=toQt(item.id);break;}
            if(blockId.isEmpty())continue;
        }
        blockReason=unavailability(blockId);
        premiumBlockDeadline_=targetTime(blockId);
        break;
    }
    if(premiumBlockEta_){
        if(premiumBlockDeadline_.isValid() && offsets.value(blockId))
            premiumBlockEta_->setText((approximateClock.value(blockId)?QStringLiteral("≈ "):QString())+
                                     fmtCountdown(*offsets.value(blockId)));
        else if(blockReason.startsWith("Após PAUSA"))premiumBlockEta_->setText("APÓS PAUSA");
        else if(blockReason.startsWith("Após TRILHA"))premiumBlockEta_->setText("TRILHA LOOP");
        else premiumBlockEta_->setText("--:--:--");
        premiumBlockEta_->setToolTip(premiumBlockDeadline_.isValid()
            ?QStringLiteral("Próximo bloco previsto para ")+premiumBlockDeadline_.toString("dd/MM HH:mm:ss")+
                (approximateClock.value(blockId)?QStringLiteral("\n≈ Inclui Hora Certa estimada; voz e duracao definitivas so no AR."):QString())
            :blockReason);
    }
    setForecastLabel(premiumBlockClock_,premiumBlockDeadline_,blockReason,
        conditionalClock.value(blockId),approximateClock.value(blockId));

    // ENTRADA à esquerda; DURAÇÃO à direita, mantendo o título ao centro.
    // No painel estreito, as duas horas vão na primeira linha e o título na segunda.
    const bool narrow=playlist_->isColumnHidden(1);
    for(int row=0;row<playlist_->rowCount();++row){
        auto* primary=playlist_->item(row,0);
        if(!primary || primary->data(Qt::UserRole).toString()!="item")continue;
        const QString id=primary->data(Qt::UserRole+2).toString();
        const QString role=primary->data(Qt::UserRole+6).toString();
        const QDateTime estimated=targetTime(id);
        const QDateTime actual=gradeActualStarts_.value(id);
        QString clock="—";
        QString detail;
        if(role=="history"){
            if(fixedSkipped_.contains(id)){detail="PULADO pelo horário FIXO — não reproduzido";}
            else if(actual.isValid()){
                clock=actual.toString("HH:mm:ss");
                detail="Executado em "+actual.toString("dd/MM/yyyy HH:mm:ss");
            }else detail="Horário real anterior não registrado nesta sessão";
        }else if(role=="card-now"){
            clock=actual.isValid()?actual.toString("HH:mm:ss"):QStringLiteral("NO AR");
            detail=actual.isValid()?"NO AR desde "+actual.toString("dd/MM/yyyy HH:mm:ss"):
                QStringLiteral("NO AR");
            if(gradeNowScheduled_)gradeNowScheduled_->setText(actual.isValid()
                ?"NO AR DESDE  "+clock:QStringLiteral("NO AR"));
        }else{
            if(estimated.isValid()){
                clock=(approximateClock.value(id)?QStringLiteral("≈"):QString())+
                    estimated.toString("HH:mm:ss");
                detail="Entrada prevista: "+estimated.toString("dd/MM/yyyy HH:mm:ss")+
                    "\nEstimativa dinâmica; horários FIXOS limitam a sequência."+
                    (conditionalClock.value(id)?"\nCONDICIONAL: a sequência depende de PAUSA/TRILHA/FIXO/TXT.":"")+
                    (approximateClock.value(id)?
                        "\nPrevisão aproximada: duração ou condição operacional ainda variável.":"");
            }else {
                detail=unavailability(id);
                if(projectedSkipped.contains(id))clock=QStringLiteral("FIXO");
            }
            if(role=="card-next" && gradeNextScheduled_)
                gradeNextScheduled_->setText(estimated.isValid()
                    ?"ENTRADA PREVISTA  "+clock:QStringLiteral("ENTRADA  INDETERMINADA"));
        }
        // A Hora Certa nao perde a propria coluna de DURACAO: o relogio
        // precisa continuar estimado ate o proximo item e proximo bloco.
        if(clockItems.contains(id)){
            const auto d=effectiveDurations.find(toStd(id));
            const qint64 ms=(d!=effectiveDurations.end()&&d->second>0)
                ?d->second:catarina::forecast::kHoraCertaFallbackMs;
            const QString label=QStringLiteral("≈ ")+clockForSeconds(
                static_cast<int>((ms+999)/1000));
            if(role=="card-next" && gradeNextTime_)gradeNextTime_->setText(label);
            if(role!="card-next"&&role!="card-now"){
                if(auto* durationCell=playlist_->item(row,3)){
                    durationCell->setText(label);
                    durationCell->setToolTip(QStringLiteral("Hora Certa: duração PREVISTA, variável pelo locutor e trechos FR/HORA/MIN. A contagem seguinte permanece ativa."));
                }
            }
        }
        const auto estimatedText=estimated.isValid()?estimated.toString("dd/MM HH:mm:ss"):QString();
        if(primary->data(Qt::UserRole+4).toString()!=estimatedText)primary->setData(Qt::UserRole+4,estimatedText);
        if(primary->data(Qt::UserRole+9).toString()!=clock)primary->setData(Qt::UserRole+9,clock);
        const auto primaryTip=(primary->data(Qt::UserRole+5).toString()+"\n"+detail).trimmed();
        if(primary->toolTip()!=primaryTip)primary->setToolTip(primaryTip);
        if(role!="card-now" && role!="card-next"){
            // O horário previsto SEMPRE ocupa a primeira posição da linha.
            const QString display=narrow?QString():clock;
            if(primary->text()!=display)primary->setText(display);
            const int desired=narrow?std::max(48,customRowHeight):(role=="history"?std::max(25,customRowHeight-5):customRowHeight);
            if(playlist_->rowHeight(row)!=desired)playlist_->setRowHeight(row,desired);
        }
        if(auto* name=playlist_->item(row,1)){
            const QString original=name->data(Qt::UserRole+8).toString();
            if(!original.isEmpty()){
                if(name->text()!=original)name->setText(original);
                const auto nameTip=original+"\n"+detail;
                if(name->toolTip()!=nameTip)name->setToolTip(nameTip);
            }
        }
    }
    const auto totalMs=forecastPerf.elapsed();
    if(totalMs>=250 && (!lastForecastPerfLog_.isValid() || lastForecastPerfLog_.secsTo(now)>=60 ||
                       lastForecastPerfLog_>now)){
        lastForecastPerfLog_=now;
        appendOccurrence("PERF_PREVISAO",QString("total=%1ms base=%2ms projecao=%3ms painel=%4ms cache=%5 itens=%6")
            .arg(totalMs).arg(basisMs).arg(projectionMs-basisMs).arg(totalMs-projectionMs)
            .arg(rebuildBasis?"RECALCULADO":"REUTILIZADO").arg(static_cast<qulonglong>(effectiveDurations.size())));
    }
}

