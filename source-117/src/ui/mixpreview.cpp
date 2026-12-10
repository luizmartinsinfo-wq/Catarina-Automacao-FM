#include "mixpreview.hpp"
#include "mixstore.hpp"
#include "acervodialog.hpp"
#include "audio_catalog.hpp"
#include "mix_engine.hpp"
#include "mix_preview_safety.hpp"
#include <QAudioDevice>
#include <QAudioOutput>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QElapsedTimer>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMediaDevices>
#include <QMediaPlayer>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <algorithm>
#include <array>
#include <optional>
#include <string>

namespace {
using catarina::mix::LivePreviewPlan;
using catarina::mix::Profile;
class RealMixDialog final : public QDialog {
public:
    RealMixDialog(QWidget* parent,QMediaPlayer* official,QAudioOutput* officialOutput,
        const std::optional<PreviewGradeItems>& fromGrade)
      :QDialog(parent),official_(official),officialOutput_(officialOutput),devices_(new QMediaDevices(this)) {
        setWindowTitle("CATARINA — MIXAGEM REAL EM PRÉ-ESCUTA | V0.15.0 LAB");
        resize(850,430);
        auto* root=new QVBoxLayout(this);
        auto* warning=new QLabel("LABORATÓRIO: os três decks são independentes da playlist. "
           "NÃO controla NO AR, não altera GRADE/MAPA ou marcadores. "
           "A pré-escuta não muda o AR, mas o SOM do teste sai fisicamente pela placa selecionada. "
           "Na mesma Realtek do AR: pause ou pare o player e confirme que a placa NÃO está "
           "conectada ao transmissor. Nunca use este laboratório durante transmissão.",this);
        warning->setWordWrap(true);warning->setStyleSheet("color:#ffd187;font-weight:600;");
        root->addWidget(warning);
        auto* form=new QFormLayout;
        const std::array<QString,3> titles={"MÚSICA 1 (saída)","MÚSICA 2 (entrada)","VINHETA-PONTE (opcional)"};
        for(int i=0;i<3;++i){
            auto* row=new QHBoxLayout;
            names_[i]=new QLineEdit(this);names_[i]->setReadOnly(true);
            names_[i]->setPlaceholderText(i==2?"Opcional — escolha uma vinheta":"Selecione arquivo de áudio cadastrado no acervo");
            choose_[i]=new QPushButton("ESCOLHER...",this);
            row->addWidget(names_[i],1);row->addWidget(choose_[i]);
            form->addRow(titles[static_cast<std::size_t>(i)],row);
            connect(choose_[i],&QPushButton::clicked,this,[this,i]{
                const QString folder=QSettings().value("acervo/pasta",QDir::homePath()).toString();
                const auto path=QFileDialog::getOpenFileName(this,"Escolher áudio para teste",folder,
                    "Áudios (*.mp3 *.wav *.flac *.ogg *.aac *.m4a *.wma);;Todos os arquivos (*)");
                if(path.isEmpty())return;
                paths_[i]=path;names_[i]->setText(QFileInfo(path).fileName());
                names_[i]->setToolTip(path);
            });
        }
        root->addLayout(form);
        useBridge_=new QCheckBox("TESTAR VINHETA-PONTE (3 áudios simultâneos)",this);
        useBridge_->setChecked(false);useBridge_->hide();root->addWidget(useBridge_);
        auto* bridgeNote=new QLabel("Com 3 áudios, esta prévia usa VINHETA-PONTE apenas no teste. "
            "Se a vinheta ainda estiver em modo sequencial no perfil, a prévia assume 4 s de "
            "sobreposição provisória. Não grava essa alteração no acervo.",this);
        bridgeNote->setWordWrap(true);
        bridgeNote->hide();root->addWidget(bridgeNote);
        auto* volumeNote=new QLabel(
            "MODO 100% (VINHETA-PONTE): cada um dos 3 áudios toca com seu volume original, "
            "sem redução da música sob a vinheta e sem divisão de volume entre decks. "
            "Os fades e reduções anteriormente salvos ficam preservados, mas não são "
            "aplicados nesta prévia de 3 áudios. A soma pode distorcer; use fora do AR.",this);
        volumeNote->setWordWrap(true);
        volumeNote->setStyleSheet("color:#9be0f4;font-weight:600;");
        volumeNote->hide();root->addWidget(volumeNote);
        names_[2]->setEnabled(false);choose_[2]->setEnabled(false);
        connect(useBridge_,&QCheckBox::toggled,this,[this](bool enabled){
            names_[2]->setEnabled(enabled);choose_[2]->setEnabled(enabled);
        });
        auto* optionRow=new QHBoxLayout;
        optionRow->addWidget(new QLabel("Placa de PRÉ-ESCUTA (escolha manual):",this));
        deviceCombo_=new QComboBox(this);deviceCombo_->setMinimumWidth(270);
        optionRow->addWidget(deviceCombo_,1);
        optionRow->addWidget(new QLabel("Testar só os últimos",this));
        tailSeconds_=new QSpinBox(this);tailSeconds_->setRange(5,600);
        tailSeconds_->setValue(30);tailSeconds_->setSuffix(" s da Música 1");
        optionRow->addWidget(tailSeconds_);
        root->addLayout(optionRow);
        sharedConsent_=new QCheckBox("CONFIRMO: a placa compartilhada está FORA DA TRANSMISSÃO "
            "(AR pausado/parado e cabo do transmissor desconectado)",this);
        sharedConsent_->setStyleSheet("color:#ffc878;font-weight:600;");
        sharedConsent_->setChecked(false);
        root->addWidget(sharedConsent_);
        deviceHint_=new QLabel(this);
        deviceHint_->setWordWrap(true);
        root->addWidget(deviceHint_);
        arStateLabel_=new QLabel(this);
        arStateLabel_->setWordWrap(true);
        root->addWidget(arStateLabel_);
        connect(deviceCombo_,QOverload<int>::of(&QComboBox::currentIndexChanged),
            this,[this](int){ updateDeviceWarning(); });
        info_=new QLabel("Pronto para escolher arquivos e saída. Nenhum áudio iniciado.",this);
        info_->setWordWrap(true);info_->setStyleSheet("color:#8edfc0;font-weight:600;");
        root->addWidget(info_);
        auto* actions=new QHBoxLayout;
        listen_=new QPushButton("▶ OUVIR MIXAGEM REAL",this);
        stop_=new QPushButton("■ PARAR OS 3 DECKS",this);
        auto* close=new QPushButton("FECHAR",this);
        actions->addWidget(listen_);actions->addWidget(stop_);actions->addStretch();actions->addWidget(close);
        root->addLayout(actions);
        connect(listen_,&QPushButton::clicked,this,[this]{prepare();});
        connect(stop_,&QPushButton::clicked,this,[this]{stopAll("Pré-escuta interrompida.");});
        connect(close,&QPushButton::clicked,this,&QDialog::reject);
        refreshDevices();
        updateAirState();
        connect(official_,&QMediaPlayer::playbackStateChanged,this,
            [this](QMediaPlayer::PlaybackState state){
                updateAirState();
                if(state==QMediaPlayer::PlayingState && (preparing_||playing_) &&
                   deviceCombo_->currentData().toByteArray()==officialOutput_->device().id())
                    stopAll("AR retomou a reprodução: 3 decks interrompidos imediatamente.");
            });
        connect(devices_,&QMediaDevices::audioOutputsChanged,this,[this]{
            const auto old=deviceCombo_->currentData().toByteArray();
            refreshDevices();
            if((preparing_||playing_)&&deviceCombo_->findData(old)<0)
                stopAll("A placa de pré-escuta foi desconectada. Reprodução interrompida.");
        });
        for(int i=0;i<3;++i){
            players_[i]=new QMediaPlayer(this);
            outputs_[i]=new QAudioOutput(this);
            players_[i]->setAudioOutput(outputs_[i]);
            outputs_[i]->setVolume(0);
            connect(players_[i],&QMediaPlayer::durationChanged,this,[this](qint64){
                if(preparing_)tryStart();
            });
            connect(players_[i],&QMediaPlayer::errorOccurred,this,
                [this,i](QMediaPlayer::Error error,const QString& reason){
                    if(error!=QMediaPlayer::NoError&&(preparing_||playing_))
                        stopAll("Falha no deck "+QString::number(i+1)+": "+reason);
                });
        }
        ticker_=new QTimer(this);ticker_->setInterval(30);ticker_->setTimerType(Qt::PreciseTimer);
        connect(ticker_,&QTimer::timeout,this,[this]{tick();});
        loadingTimeout_=new QTimer(this);loadingTimeout_->setSingleShot(true);
        connect(loadingTimeout_,&QTimer::timeout,this,[this]{
            if(preparing_)stopAll("Tempo esgotado ao carregar duração dos áudios.");
        });
        // Carrega SOMENTE caminhos ja escolhidos na playlist operacional.
        // Nenhum item e movido, excluido ou marcado como executado.
        if(fromGrade) {
            paths_=fromGrade->paths;
            useBridge_->setChecked(false);
            for(int i=0;i<3;++i)if(!paths_[i].isEmpty()) {
                names_[i]->setText(QFileInfo(paths_[i]).fileName());
                names_[i]->setToolTip(paths_[i]);
            }
            info_->setText(fromGrade->bridge?
                "MÚSICA → VINHETA → MÚSICA da GRADE carregadas. Clique OUVIR para pré-escutar, sem mexer no AR.":
                "Duas MÚSICAS da GRADE carregadas. Clique OUVIR para pré-escutar, sem mexer no AR.");
        }
    }
    ~RealMixDialog() override { stopAll({}); }
protected:
    void closeEvent(QCloseEvent* e) override { stopAll({});QDialog::closeEvent(e); }
private:
    void refreshDevices(){
        const auto previous=deviceCombo_->currentData().toByteArray();
        deviceCombo_->blockSignals(true);deviceCombo_->clear();
        deviceCombo_->addItem("SELECIONE UMA PLACA",QByteArray());
        for(const auto& dev:devices_->audioOutputs())deviceCombo_->addItem(dev.description(),dev.id());
        const auto index=deviceCombo_->findData(previous);
        // Prefere a placa padrao do Windows, sem mudar a configuracao do AR.
        const auto defaultId=QMediaDevices::defaultAudioOutput().id();
        const auto defaultIndex=deviceCombo_->findData(defaultId);
        deviceCombo_->setCurrentIndex(index>0?index:(defaultIndex>0?defaultIndex:0));
        deviceCombo_->blockSignals(false);
        updateDeviceWarning();
    }
    void updateDeviceWarning(){
        if(!sharedConsent_||!deviceHint_)return;
        const auto id=deviceCombo_->currentData().toByteArray();
        const bool same=!id.isEmpty()&&id==officialOutput_->device().id();
        if(!same)sharedConsent_->setChecked(false);
        sharedConsent_->setEnabled(same);
        sharedConsent_->setVisible(same);
        if(id.isEmpty())deviceHint_->setText("Escolha a saída de pré-escuta. O Catarina não muda a saída AR.");
        else if(same)deviceHint_->setText("MESMA PLACA DO AR: pode testar com player PAUSADO ou PARADO, "
             "mas somente FORA DA TRANSMISSÃO, com confirmação. Nenhum áudio é silenciado automaticamente.");
        else deviceHint_->setText("Saída de pré-escuta diferente da do AR. A playlist continua independente.");
    }
    void updateAirState(){
        if(!arStateLabel_)return;
        // Este estado e o do QMediaPlayer oficial, nao um detector de
        // audio externo conectado fisicamente ao transmissor.
        const auto state=official_->playbackState();
        if(state==QMediaPlayer::StoppedState){
            arStateLabel_->setText("ESTADO DETECTADO DO PLAYER PRINCIPAL: PARADO. "
                "A mesma placa pode ser escolhida para o teste, com confirmacao de isolamento da transmissao.");
            arStateLabel_->setStyleSheet("color:#8edfc0;font-weight:600;");
        }else if(state==QMediaPlayer::PausedState){
            arStateLabel_->setText("ESTADO DETECTADO DO PLAYER PRINCIPAL: PAUSADO. "
                "Nao ha audio em reproducao pelo player, mas confirme isolamento fisico antes do teste.");
            arStateLabel_->setStyleSheet("color:#ffd187;font-weight:600;");
        }else{
            arStateLabel_->setText("ESTADO DETECTADO DO PLAYER PRINCIPAL: REPRODUZINDO. "
                "Teste na mesma placa bloqueado para proteger o AR.");
            arStateLabel_->setStyleSheet("color:#ff8989;font-weight:600;");
        }
    }
    std::optional<QAudioDevice> selectedDevice()const {
        const auto id=deviceCombo_->currentData().toByteArray();
        if(id.isEmpty())return std::nullopt;
        for(const auto& dev:devices_->audioOutputs())if(dev.id()==id)return dev;
        return std::nullopt;
    }
    bool checkAirSafety(bool ask){
        const auto selected=selectedDevice();
        if(!selected){
            if(ask)QMessageBox::warning(this,"Pré-escuta","Selecione uma placa disponível.");
            return false;
        }
        if(ask)updateAirState();
        const bool shared=selected->id()==officialOutput_->device().id();
        const bool arPlaying=official_->playbackState()==QMediaPlayer::PlayingState;
        const auto gate=catarina::mix::previewOutputGate(shared,arPlaying,
            sharedConsent_->isChecked()&&sameDeviceAuthorized_);
        if(gate==catarina::mix::PreviewOutputGate::SeparateDevice)return true;
        if(gate==catarina::mix::PreviewOutputGate::SharedArPlaying){
            if(ask)QMessageBox::critical(this,"SAÍDA AR PROTEGIDA",
                "A Realtek está também selecionada para o AR, que está REPRODUZINDO. "
                "PAUSE ou PARE o player principal antes de testar. Não precisa trocar a placa. "
                "O Catarina não interromperá automaticamente o AR.");
            return false;
        }
        if(!ask)return catarina::mix::previewOutputAllowed(gate);
        if(!sharedConsent_->isChecked()){
            QMessageBox::warning(this,"TESTE NA MESMA PLACA",
                "Para ouvir na mesma Realtek: 1) mantenha o AR pausado ou parado; "
                "2) desconecte FISICAMENTE essa placa da transmissão; "
                "3) marque a caixa de confirmação logo abaixo da escolha da placa.");
            return false;
        }
        const auto reply=QMessageBox::warning(this,"LABORATÓRIO: ÁUDIO PELA REALTEK",
            "A mesma placa atende o AR, que neste momento não está tocando. "
            "O teste de mixagem será AUDÍVEL fisicamente nessa placa, inclusive com 3 decks. "
            "Você confirma que ela está desconectada do transmissor e o teste é fora do ar?",
            QMessageBox::Yes|QMessageBox::No,QMessageBox::No);
        sameDeviceAuthorized_=reply==QMessageBox::Yes;
        return sameDeviceAuthorized_;
    }
    Profile effectiveProfile(const catarina::catalog::Catalog& catalog,
                             const MixStore::State& store,const QString& path,catarina::ItemType fallback){
        const auto normalized=QFileInfo(path).canonicalFilePath();
        for(const auto& record:catalog.records()){
            const auto recordPath=QString::fromUtf8(record.path.data(),static_cast<qsizetype>(record.path.size()));
            if(QFileInfo(recordPath).canonicalFilePath()==normalized)
                return MixStore::effective(store,QString::fromStdString(record.id),fallback);
        }
        return catarina::mix::category(store.globals,fallback);
    }
    void prepare(){
        if(preparing_||playing_)return;
        if(paths_[0].isEmpty()||paths_[1].isEmpty()||(useBridge_->isChecked()&&paths_[2].isEmpty())){
            QMessageBox::warning(this,"Faltam áudios","Escolha Música 1, Música 2 e, se ativada, a vinheta.");return;
        }
        for(int i=0;i<3;++i)if((i<2||useBridge_->isChecked())&&
             (!QFileInfo(paths_[i]).isFile()||!QFileInfo(paths_[i]).isReadable())){
            QMessageBox::warning(this,"Arquivo ausente","Arquivo de teste indisponível: "+paths_[i]);return;
        }
        sameDeviceAuthorized_=false;
        if(!checkAirSafety(true))return;
        const auto selected=selectedDevice();
        if(!selected){
            QMessageBox::warning(this,"Pré-escuta","A placa escolhida foi desconectada.");
            return;
        }
        MixStore::State state;QString error;
        if(!MixStore::load(MixStore::path(),state,error)){
            QMessageBox::critical(this,"Mixagem protegida","Perfil inválido. Não iniciado: "+error);return;
        }
        catarina::catalog::Catalog catalog;std::string catalogError;
        if(!catalog.load(catalogDataFile(),catalogError)){
            QMessageBox::critical(this,"Acervo protegido","Não foi possível consultar os IDs individuais: "+
                QString::fromStdString(catalogError));return;
        }
        ruleA_=effectiveProfile(catalog,state,paths_[0],catarina::ItemType::Music);
        ruleB_=effectiveProfile(catalog,state,paths_[1],catarina::ItemType::Music);
        ruleV_=effectiveProfile(catalog,state,paths_[2],catarina::ItemType::Vinheta);
        // Somente neste ensaio: ativa o modo ponte sem mexer no JSON global.
        // Quem ja configurou VINHETA PONTE conserva a regulagem original.
        bool temporaryBridge=false;
        if(useBridge_->isChecked()&&ruleV_.style!=catarina::mix::Style::Bridge){
            ruleV_.style=catarina::mix::Style::Bridge;
            if(ruleV_.overlapMs<=0)ruleV_.overlapMs=4000;
            temporaryBridge=true;
        }
        if(temporaryBridge)info_->setText(
            "VINHETA-PONTE provisória: 4 s de sobreposição apenas neste teste; nada foi salvo.");
        plan_.reset();preparing_=true;sourcesAssigned_=false;clockRunning_=false;playing_=false;
        for(int i=0;i<3;++i){
            started_[i]=false;
            players_[i]->stop();outputs_[i]->setVolume(0);
            if(i<2||useBridge_->isChecked()){
                outputs_[i]->setDevice(*selected);
                players_[i]->setSource(QUrl::fromLocalFile(paths_[i]));
            }else players_[i]->setSource(QUrl());
        }
        setControls(false);
        info_->setText("Carregando os áudios na saída de pré-escuta... Ainda sem som.");
        if(!preparing_)return; // Uma falha síncrona já interrompeu os decks.
        sourcesAssigned_=true;loadingTimeout_->start(15000);tryStart();
    }
    void setControls(bool enabled){
        listen_->setEnabled(enabled);deviceCombo_->setEnabled(enabled);
        tailSeconds_->setEnabled(enabled);useBridge_->setEnabled(enabled);
        for(auto* b:choose_)b->setEnabled(enabled &&
            (b!=choose_[2]||useBridge_->isChecked()));
    }
    void tryStart(){
        if(!preparing_||!sourcesAssigned_)return;
        for(int i=0;i<3;++i)if((i<2||useBridge_->isChecked())&&players_[i]->duration()<=0)return;
        const auto planned=catarina::mix::planLivePreview(players_[0]->duration(),
            players_[1]->duration(),useBridge_->isChecked()?players_[2]->duration():0,
            ruleA_,ruleB_,ruleV_);
        if(!planned){stopAll("Perfil de mixagem incompatível com a prévia.");return;}
        if(!checkAirSafety(false)){stopAll("Saída AR mudou. Teste cancelado.");return;}
        plan_=*planned;preparing_=false;playing_=true;loadingTimeout_->stop();
        safetyPoll_.invalidate();lastDisplay_.invalidate();
        // Permite ouvir a transicao sem esperar a musica inteira. O plano
        // mantem as duracoes integrais; a prévia apenas inicia perto do fim.
        offset_=std::max<qint64>(0,plan_->durationA-qint64(tailSeconds_->value())*1000);
        players_[0]->setPosition(offset_);
        started_[0]=true;outputs_[0]->setVolume(0); // tick() aplica o ganho inicial antes/depois de play()
        players_[0]->play();
        clock_.start();clockRunning_=true;
        info_->setText("MIXAGEM REAL EM PRÉ-ESCUTA — reproduzindo últimos "+
             QString::number(tailSeconds_->value())+" s da Música 1. AR e playlist intactos.");
        ticker_->start();tick();
    }
    void tick(){
        if(!playing_||!plan_||!clockRunning_)return;
        // Hotplug e tratado imediatamente pelo QMediaDevices; varredura de
        // hardware extra a cada 800 ms, nunca 30 vezes por segundo no mixer.
        if(!checkAirSafety(false)){
            stopAll("AR ativado na mesma saída: teste interrompido.");return;
        }
        if(!safetyPoll_.isValid()||safetyPoll_.elapsed()>=800){
            if(!selectedDevice()){
                stopAll("Placa de pré-escuta indisponível: teste interrompido.");return;
            }
            safetyPoll_.restart();
        }
        const qint64 t=offset_+clock_.elapsed();
        if(t>=plan_->end){stopAll("Prévia finalizada. Nenhuma alteração na playlist.");return;}
        const auto startDeck=[this,t](int index,qint64 start){
            if(started_[index]||t<start)return;
            started_[index]=true;
            // Compensa pequeno atraso de agendamento sem recortar manualmente o conteúdo.
            if(t>start+200)players_[index]->setPosition(std::min<qint64>(t-start,players_[index]->duration()-1));
            players_[index]->play();
        };
        startDeck(1,plan_->startB);
        if(plan_->bridge)startDeck(2,plan_->startV);
        // Preserva o crossfade padrao de 2 musicas. Na VINHETA-PONTE,
        // modo 100% por deck, ignorando ducking, fade e normalizacao.
        const auto mode=plan_->bridge?
            catarina::mix::PreviewGainMode::FullVolumeBridge:
            catarina::mix::PreviewGainMode::Standard;
        const auto gain=catarina::mix::gainsAt(*plan_,t,mode);
        outputs_[0]->setVolume(gain.a);
        outputs_[1]->setVolume(gain.b);
        outputs_[2]->setVolume(gain.v);
        if(!lastDisplay_.isValid()||lastDisplay_.elapsed()>400){
            info_->setText(QString("%5 | T+%1 s | Música 1: %2% | Música 2: %3% | Vinheta: %4%")
               .arg(double(t)/1000,0,'f',1)
               .arg(int(gain.a*100)).arg(int(gain.b*100)).arg(int(gain.v*100))
               .arg(plan_->bridge?"VINHETA-PONTE 100% (SEM DUCKING)":"CROSSFADE 2 MUSICAS"));
            lastDisplay_.restart();
        }
    }
    void stopAll(const QString& reason){
        if(ticker_)ticker_->stop();
        if(loadingTimeout_)loadingTimeout_->stop();
        preparing_=false;playing_=false;sourcesAssigned_=false;clockRunning_=false;plan_.reset();
        for(int i=0;i<3;++i){if(outputs_[i])outputs_[i]->setVolume(0);
            if(players_[i])players_[i]->stop();}
        if(listen_)setControls(true);
        if(!reason.isEmpty()&&info_)info_->setText(reason);
    }
    QMediaPlayer* official_;
    QAudioOutput* officialOutput_;
    QMediaDevices* devices_;
    std::array<QMediaPlayer*,3> players_{};
    std::array<QAudioOutput*,3> outputs_{};
    std::array<QLineEdit*,3> names_{};
    std::array<QPushButton*,3> choose_{};
    std::array<QString,3> paths_{};
    std::array<bool,3> started_{};
    QCheckBox* useBridge_=nullptr;
    QComboBox* deviceCombo_=nullptr;
    QCheckBox* sharedConsent_=nullptr;
    QLabel* deviceHint_=nullptr;
    QLabel* arStateLabel_=nullptr;
    QSpinBox* tailSeconds_=nullptr;
    QLabel* info_=nullptr;
    QPushButton* listen_=nullptr;
    QPushButton* stop_=nullptr;
    QTimer* ticker_=nullptr;
    QTimer* loadingTimeout_=nullptr;
    QElapsedTimer clock_,lastDisplay_,safetyPoll_;
    Profile ruleA_,ruleB_,ruleV_;
    std::optional<LivePreviewPlan> plan_;
    qint64 offset_=0;
    bool preparing_=false,playing_=false,sourcesAssigned_=false,clockRunning_=false,sameDeviceAuthorized_=false;
};
}
void showRealMixPreview(QWidget* parent,QMediaPlayer* officialPlayer,QAudioOutput* officialOutput,
    const std::optional<PreviewGradeItems>& fromGrade){
    RealMixDialog dlg(parent,officialPlayer,officialOutput,fromGrade);
    dlg.exec();
}
