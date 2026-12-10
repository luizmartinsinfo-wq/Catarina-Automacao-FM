#include "playlistmixlabdialog.hpp"
#include "mixstore.hpp"
#include "audio_catalog.hpp"
#include "playlist_mix_lab.hpp"
#include "acervodialog.hpp"
#include <QAudioDevice>
#include <QAudioOutput>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDialog>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMediaDevices>
#include <QMediaPlayer>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <algorithm>
#include <cstdint>
#include <memory>
#include <vector>

namespace {
using catarina::mix::LabItem;
using catarina::mix::LabPlan;
using catarina::mix::Profile;

class PlaylistMixLabDialog final:public QDialog {
public:
    PlaylistMixLabDialog(QWidget* parent,QMediaPlayer* official,QAudioOutput* officialOutput,
                         std::vector<catarina::Item> snapshot)
       :QDialog(parent),official_(official),officialOutput_(officialOutput),
        snapshot_(std::move(snapshot)),devices_(new QMediaDevices(this)){
        setWindowTitle("CATARINA V0.15.0 — PLAYLIST MIXADA (PRÉ-ESCUTA LAB)");
        resize(840,600);
        auto* root=new QVBoxLayout(this);
        auto* warning=new QLabel("LABORATÓRIO: reprodução isolada da programação oficial. "
            "A saída escolhida emitirá SOM REAL; nunca ligue este teste ao transmissor. "
            "Vinheta-ponte: até 3 áudios a 100% podem somar picos e distorcer. ",this);
        warning->setWordWrap(true);warning->setStyleSheet("color:#ffd18b;font-weight:600;");
        root->addWidget(warning);
        auto* list=new QListWidget(this);
        for(std::size_t i=0;i<snapshot_.size();++i){
            const auto& x=snapshot_[i];
            list->addItem(QString("%1. [%2] %3")
                .arg(int(i+1)).arg(QString::fromStdString(x.code),QString::fromStdString(x.title)));
        }
        list->setMinimumHeight(145);root->addWidget(list);
        auto* row=new QHBoxLayout;
        row->addWidget(new QLabel("Placa de PRÉ-ESCUTA:",this));
        deviceCombo_=new QComboBox(this);deviceCombo_->setMinimumWidth(230);
        row->addWidget(deviceCombo_,1);
        row->addWidget(new QLabel("Últimos",this));
        tailSeconds_=new QSpinBox(this);tailSeconds_->setRange(5,600);
        tailSeconds_->setValue(30);tailSeconds_->setSuffix(" s do 1º áudio");
        row->addWidget(tailSeconds_);root->addLayout(row);
        bridge_=new QCheckBox("Habilitar VINHETA-PONTE no ensaio (3 decks em 100%, sem ducking)",this);
        bridge_->setChecked(false);bridge_->hide();root->addWidget(bridge_);
        consent_=new QCheckBox("CONFIRMO: placa compartilhada desconectada fisicamente da transmissão",this);
        consent_->setStyleSheet("color:#ffd18b;font-weight:600;");
        root->addWidget(consent_);
        deviceInfo_=new QLabel(this);deviceInfo_->setWordWrap(true);root->addWidget(deviceInfo_);
        stateInfo_=new QLabel(this);stateInfo_->setWordWrap(true);root->addWidget(stateInfo_);
        result_=new QLabel("A sequência será calculada pelas durações reais dos arquivos e pelos perfis salvos.",this);
        result_->setWordWrap(true);result_->setStyleSheet("color:#8adfc1;font-weight:600;");root->addWidget(result_);
        auto* actions=new QHBoxLayout;
        playButton_=new QPushButton("▶ REPRODUZIR TRECHO MIXADO",this);
        stopButton_=new QPushButton("■ PARAR PRÉ-ESCUTA",this);
        auto* close=new QPushButton("FECHAR",this);
        actions->addWidget(playButton_);actions->addWidget(stopButton_);actions->addStretch();actions->addWidget(close);
        root->addLayout(actions);
        connect(close,&QPushButton::clicked,this,&QDialog::reject);
        connect(playButton_,&QPushButton::clicked,this,[this]{prepare();});
        connect(stopButton_,&QPushButton::clicked,this,[this]{stopAll("Pré-escuta interrompida.");});
        connect(deviceCombo_,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this](int){
            consent_->setChecked(false);sharedAuthorized_=false;refreshWarnings();
        });
        refreshDevices();refreshWarnings();
        connect(devices_,&QMediaDevices::audioOutputsChanged,this,[this]{
            const auto selected=deviceCombo_->currentData().toByteArray();
            refreshDevices();
            if((preparing_||playing_)&&deviceCombo_->findData(selected)<0)
                stopAll("Dispositivo de pré-escuta desconectado. Reprodução interrompida.");
        });
        connect(official_,&QMediaPlayer::playbackStateChanged,this,[this](QMediaPlayer::PlaybackState s){
            refreshWarnings();
            if(s==QMediaPlayer::PlayingState && (preparing_||playing_) && isShared())
                stopAll("AR iniciou na placa compartilhada: pré-escuta interrompida.");
        });
        for(std::size_t i=0;i<snapshot_.size();++i){
            auto* output=new QAudioOutput(this);
            auto* player=new QMediaPlayer(this);
            player->setAudioOutput(output);output->setVolume(0);
            outputs_.push_back(output);players_.push_back(player);
            started_.push_back(false);
            finished_.push_back(false);
            connect(player,&QMediaPlayer::durationChanged,this,[this](qint64){
                if(preparing_)tryStart();
            });
            connect(player,&QMediaPlayer::errorOccurred,this,[this,i](QMediaPlayer::Error e,const QString& reason){
                if(e!=QMediaPlayer::NoError&&(preparing_||playing_))
                    stopAll("Falha no áudio "+QString::number(i+1)+": "+reason);
            });
        }
        ticker_=new QTimer(this);ticker_->setInterval(30);ticker_->setTimerType(Qt::PreciseTimer);
        connect(ticker_,&QTimer::timeout,this,[this]{tick();});
        timeout_=new QTimer(this);timeout_->setSingleShot(true);
        connect(timeout_,&QTimer::timeout,this,[this]{if(preparing_)stopAll("Tempo esgotado ao ler os áudios.");});
    }
    ~PlaylistMixLabDialog() override{stopAll({});}
protected:
    void closeEvent(QCloseEvent* event) override{stopAll({});QDialog::closeEvent(event);}
private:
    void refreshDevices(){
        const auto selected=deviceCombo_->currentData().toByteArray();
        deviceCombo_->blockSignals(true);deviceCombo_->clear();
        deviceCombo_->addItem("SELECIONE UMA PLACA",QByteArray());
        for(const auto& d:devices_->audioOutputs())deviceCombo_->addItem(d.description(),d.id());
        const auto previous=deviceCombo_->findData(selected);
        const auto fallback=deviceCombo_->findData(QMediaDevices::defaultAudioOutput().id());
        deviceCombo_->setCurrentIndex(previous>0?previous:(fallback>0?fallback:0));
        deviceCombo_->blockSignals(false);refreshWarnings();
    }
    bool isShared() const{
        const auto id=deviceCombo_->currentData().toByteArray();
        return !id.isEmpty()&&id==officialOutput_->device().id();
    }
    void refreshWarnings(){
        if(!deviceInfo_)return;
        const auto state=official_->playbackState();
        stateInfo_->setText(QString("PLAYER AR DETECTADO: %1")
            .arg(state==QMediaPlayer::PlayingState?"REPRODUZINDO":
                 state==QMediaPlayer::PausedState?"PAUSADO":"PARADO"));
        consent_->setVisible(isShared());consent_->setEnabled(isShared());
        deviceInfo_->setText(isShared()?"MESMA PLACA DO AR: requer player parado/pausado e confirmação explícita de isolamento físico.":
            "Saída independente do AR. Não altera a placa principal.");
    }
    bool safety(bool ask){
        const auto id=deviceCombo_->currentData().toByteArray();
        if(id.isEmpty()){
            if(ask)QMessageBox::warning(this,"Pré-escuta","Selecione uma placa disponível.");
            return false;
        }
        bool exists=false;
        for(const auto& d:devices_->audioOutputs())if(d.id()==id)exists=true;
        if(!exists)return false;
        if(!isShared())return true;
        if(official_->playbackState()==QMediaPlayer::PlayingState){
            if(ask)QMessageBox::critical(this,"Saída AR protegida",
                "O AR está REPRODUZINDO nessa placa. Pare o AR e desconecte a placa da transmissão.");
            return false;
        }
        if(!ask)return consent_->isChecked()&&sharedAuthorized_;
        if(!consent_->isChecked()){
            QMessageBox::warning(this,"Isolamento obrigatório",
                "Confirme que a mesma placa está DESCONECTADA FISICAMENTE do transmissor.");return false;
        }
        const auto answer=QMessageBox::warning(this,"PRÉ-ESCUTA REAL — PLACA COMPARTILHADA",
            "A mixagem será audível pela saída do AR, inclusive com até 3 decks em 100%. "
            "Você confirma que a saída está fisicamente isolada da transmissão?",
            QMessageBox::Yes|QMessageBox::No,QMessageBox::No);
        sharedAuthorized_=answer==QMessageBox::Yes;return sharedAuthorized_;
    }
    void controls(bool enabled){
        playButton_->setEnabled(enabled);deviceCombo_->setEnabled(enabled);
        bridge_->setEnabled(enabled);tailSeconds_->setEnabled(enabled);
    }
    Profile individualProfile(const catarina::catalog::Catalog& catalog,
                              const MixStore::State& state,const catarina::Item& item){
        const auto local=QFileInfo(QString::fromStdString(item.path)).canonicalFilePath();
        for(const auto& rec:catalog.records()){
            if(QFileInfo(QString::fromStdString(rec.path)).canonicalFilePath()==local)
                return MixStore::effective(state,QString::fromStdString(rec.id),item.type);
        }
        return catarina::mix::category(state.globals,item.type);
    }
    void prepare(){
        if(preparing_||playing_)return;
        for(const auto& item:snapshot_){
            const auto info=QFileInfo(QString::fromStdString(item.path));
            if(!info.isFile()||!info.isReadable()){
                QMessageBox::warning(this,"Áudio ausente","Arquivo indisponível: "+info.filePath());return;
            }
        }
        sharedAuthorized_=false;
        if(!safety(true))return;
        MixStore::State state;QString error;
        if(!MixStore::load(MixStore::path(),state,error)){
            QMessageBox::critical(this,"Perfil protegido","Não foi possível ler a mixagem: "+error);return;
        }
        catarina::catalog::Catalog catalog;std::string catalogError;
        if(!catalog.load(catalogDataFile(),catalogError)){
            QMessageBox::critical(this,"Acervo protegido",QString::fromStdString(catalogError));return;
        }
        rules_.clear();rules_.reserve(snapshot_.size());
        for(const auto& item:snapshot_)rules_.push_back(individualProfile(catalog,state,item));
        const auto id=deviceCombo_->currentData().toByteArray();
        std::optional<QAudioDevice> audioDevice;
        for(const auto& d:devices_->audioOutputs())if(d.id()==id)audioDevice=d;
        if(!audioDevice){QMessageBox::warning(this,"Placa ausente","A saída não está disponível.");return;}
        plan_.reset();preparing_=true;playing_=false;sourcesAssigned_=false;
        std::fill(started_.begin(),started_.end(),false);
        std::fill(finished_.begin(),finished_.end(),false);
        for(std::size_t i=0;i<players_.size();++i){
            players_[i]->stop();outputs_[i]->setVolume(0);
            outputs_[i]->setDevice(*audioDevice);
            players_[i]->setSource(QUrl::fromLocalFile(QString::fromStdString(snapshot_[i].path)));
        }
        controls(false);
        result_->setText("Carregando durações reais; áudio ainda não iniciado...");
        if(!preparing_)return;
        sourcesAssigned_=true;timeout_->start(20000);tryStart();
    }
    void tryStart(){
        if(!preparing_||!sourcesAssigned_)return;
        for(const auto* p:players_)if(p->duration()<=0)return;
        std::vector<LabItem> items;
        for(std::size_t i=0;i<snapshot_.size();++i)
            items.push_back({snapshot_[i].id,snapshot_[i].type,players_[i]->duration(),rules_[i]});
        std::string why;
        for(auto& x:items)if(x.profile.style==catarina::mix::Style::Bridge){
            x.profile.style=catarina::mix::Style::Sequential;x.profile.overlapMs=0;
        }
        const auto candidate=catarina::mix::planPlaylistMix(items,false,why);
        if(!candidate){stopAll("Transição recusada: "+QString::fromStdString(why));return;}
        if(!safety(false)){stopAll("Saída AR mudou durante a preparação. Teste cancelado.");return;}
        plan_=*candidate;
        preparing_=false;playing_=true;timeout_->stop();
        offset_=std::max<qint64>(0,plan_->cues.front().durationMs-qint64(tailSeconds_->value())*1000);
        // Sem mover nenhum item da timeline; apenas o relógio de ensaio salta
        // para perto do primeiro ponto de transição.
        clock_.start();lastUi_.invalidate();
        ticker_->start();tick();
    }
    static double volumeAt(const catarina::mix::LabCue& cue,qint64 now){
        const auto relative=now-cue.startMs;
        if(relative<0||relative>=cue.durationMs)return 0;
        double gain=1;
        // A vinheta-ponte nao sofre ducking, fade-in nem normalizacao;
        // apenas fades referentes a transicoes POSTERIORES podem agir.
        if(!cue.bridgeFullVolume&&cue.fadeInMs>0&&relative<cue.fadeInMs)
            gain=std::min(gain,double(relative)/double(cue.fadeInMs));
        if(cue.fadeOutMs>0&&relative>cue.durationMs-cue.fadeOutMs)
            gain=std::min(gain,double(cue.durationMs-relative)/double(cue.fadeOutMs));
        return std::clamp(gain,0.0,1.0);
    }
    void tick(){
        if(!playing_||!plan_)return;
        if(!safety(false)){stopAll("Segurança do AR/placa: ensaio interrompido.");return;}
        const qint64 t=offset_+clock_.elapsed();
        if(t>=plan_->endMs){stopAll("Trecho mixado concluído. Playlist oficial intacta.");return;}
        int active=0;
        for(std::size_t i=0;i<plan_->cues.size();++i){
            const auto& cue=plan_->cues[i];
            const auto gain=volumeAt(cue,t);
            outputs_[i]->setVolume(gain);
            if(gain<=0){
                // Se a faixa já terminou, parar o deck libera recursos do decodificador.
                if(started_[i]&&!finished_[i]&&t>=cue.startMs+cue.durationMs){
                    players_[i]->stop();finished_[i]=true;
                }
                continue;
            }
            ++active;
            if(!started_[i]){
                started_[i]=true;
                if(t>cue.startMs+150)
                    players_[i]->setPosition(std::min<qint64>(cue.durationMs-1,t-cue.startMs));
                players_[i]->play();
            }
        }
        if(!lastUi_.isValid()||lastUi_.elapsed()>=500){
            result_->setText(QString("PLAYLIST MIXADA (LAB) — T+%1 s | %2/%3 decks simultâneos | %4 itens. "
                "AR e GRADE/MAPA intactos. ")
                .arg(double(t)/1000.0,0,'f',1).arg(active).arg(plan_->peakActive).arg(plan_->cues.size()));
            lastUi_.restart();
        }
    }
    void stopAll(const QString& reason){
        if(ticker_) ticker_->stop();
        if(timeout_) timeout_->stop();
        preparing_=false;playing_=false;sourcesAssigned_=false;sharedAuthorized_=false;
        plan_.reset();
        for(std::size_t i=0;i<players_.size();++i){
            outputs_[i]->setVolume(0);players_[i]->stop();
        }
        if(playButton_)controls(true);
        if(!reason.isEmpty()&&result_)result_->setText(reason);
    }
    QMediaPlayer* official_;
    QAudioOutput* officialOutput_;
    std::vector<catarina::Item> snapshot_;
    QMediaDevices* devices_;
    QComboBox* deviceCombo_=nullptr;
    QSpinBox* tailSeconds_=nullptr;
    QCheckBox* bridge_=nullptr;
    QCheckBox* consent_=nullptr;
    QLabel* deviceInfo_=nullptr;
    QLabel* stateInfo_=nullptr;
    QLabel* result_=nullptr;
    QPushButton* playButton_=nullptr;
    QPushButton* stopButton_=nullptr;
    QTimer* ticker_=nullptr;
    QTimer* timeout_=nullptr;
    QElapsedTimer clock_,lastUi_;
    std::vector<QMediaPlayer*> players_;
    std::vector<QAudioOutput*> outputs_;
    std::vector<bool> started_;
    std::vector<bool> finished_;
    std::vector<Profile> rules_;
    std::optional<LabPlan> plan_;
    qint64 offset_=0;
    bool preparing_=false,playing_=false,sourcesAssigned_=false,sharedAuthorized_=false;
};
}

void showPlaylistMixLab(QWidget* parent,QMediaPlayer* arPlayer,QAudioOutput* arOutput,
                        const std::vector<catarina::Item>& selectedItems){
    PlaylistMixLabDialog dialog(parent,arPlayer,arOutput,selectedItems);
    dialog.exec();
}
