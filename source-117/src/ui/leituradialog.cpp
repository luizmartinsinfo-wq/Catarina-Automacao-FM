#include "leituradialog.hpp"

#include <QAudioOutput>
#include <QCloseEvent>
#include <QCryptographicHash>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QSizePolicy>
#include <QMediaPlayer>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QResizeEvent>
#include <QPointer>
#include <QProcess>
#include <QPushButton>
#include <QSaveFile>
#include <QSignalBlocker>
#include <QCheckBox>
#include <QMenu>
#include <QRegularExpression>
#include <QUuid>
#include <QDialog>
#include <QSettings>
#include <QSlider>
#include <QStandardPaths>
#include <QTimer>
#include <QScrollBar>
#include <QUrl>
#include <QVBoxLayout>
#include <algorithm>
#include <utility>

namespace {
QPointer<class LeituraWindow> activeWindow;

QString canonicalTxt(const QString& path) {
    const QFileInfo f(path);
    const QString canonical=f.canonicalFilePath();
    if(!canonical.isEmpty())return QDir::cleanPath(canonical);
    const QString parent=QFileInfo(f.absolutePath()).canonicalFilePath();
    return QDir::cleanPath(parent.isEmpty()?f.absoluteFilePath():QDir(parent).filePath(f.fileName()));
}
QString txtSettingsKey(const QString& path) {
    const QByteArray digest=QCryptographicHash::hash(
        canonicalTxt(path).toCaseFolded().toUtf8(),QCryptographicHash::Sha256).toHex();
    return QStringLiteral("leitura/arquivos/")+QString::fromLatin1(digest);
}
QString readTxt(const QString& filename,QString& error) {
    QFile file(filename);
    if(!QFileInfo(filename).isFile() || !file.open(QIODevice::ReadOnly)) {
        error="TXT ausente ou sem permissao de leitura: "+filename;return {};
    }
    if(file.size()>1024*1024){error="TXT excede 1 MB: "+filename;return {};}
    const QByteArray bytes=file.readAll();
    if(file.error()!=QFile::NoError){error="Erro na leitura do TXT: "+filename;return {};}
    if(bytes.trimmed().isEmpty()){error="TXT vazio: "+filename;return {};}
    return QString::fromUtf8(bytes);
}

class LeituraWindow final : public QDialog {
public:
    explicit LeituraWindow(QWidget* parent,const QAudioDevice& preDevice,double preVolume,bool isolated)
        :QDialog(parent),previewIsolated_(isolated),previewDevice_(preDevice),
         previewVolume_(std::clamp(preVolume,0.0,1.0)) {
        setAttribute(Qt::WA_DeleteOnClose);
        setModal(false);setWindowModality(Qt::NonModal);
        setWindowTitle("Catarina FM | LEITURA / MINI PLAYLIST POR TXT");
        // Janela de operacao: maximizar/restaurar pelo controle do Windows ou
        // com duplo clique no titulo, sem transformar a leitura em modal.
        setWindowFlags(Qt::Window|Qt::WindowMinMaxButtonsHint|Qt::WindowCloseButtonHint);
        setMinimumSize(820,590);resize(1110,770);
        auto* root=new QVBoxLayout(this);
        auto* header=new QHBoxLayout;
        fileLabel_=new QLabel("Nenhum arquivo selecionado",this);
        fileLabel_->setStyleSheet("font-weight:bold;color:#7ee4d3;font-size:15px;");
        auto* openTxt=new QPushButton("ESCOLHER TXT",this);
        auto* folder=new QPushButton("PASTA LEITURA/TXT",this);
        header->addWidget(fileLabel_,1);header->addWidget(openTxt);header->addWidget(folder);
        root->addLayout(header);
        auto* subtitle=new QLabel("SEQUÊNCIA DA LEITURA  •  Entrada  →  Trilha em loop  +  TXT ao vivo  →  Saída  →  Retorno à GRADE",this);
        subtitle->setWordWrap(true);
        subtitle->setStyleSheet("color:#a8c9de;font-size:12px;padding:4px 1px 0;");
        root->addWidget(subtitle);
        // Os tres audios sao configurados tocando no proprio cartao. Cada
        // cartao identifica a funcao e o arquivo, sem repetir ESCOLHER AUDIO.
        auto* audioRow=new QHBoxLayout;
        audioRow->setSpacing(9);
        const QString colors[]={"#36c797","#45c8e7","#f5b75b"};
        const QString back[]={"#193e39","#18394b","#443222"};
        for(int i=0;i<3;++i){
            auto* card=new QPushButton(this);
            card->setMinimumHeight(82);
            card->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
            card->setCursor(Qt::PointingHandCursor);
            card->setStyleSheet(QString(
                "QPushButton{background:%1;color:#f2f9fd;border:1px solid %2;"
                "border-radius:10px;text-align:left;padding:10px 14px;font-weight:600;}"
                "QPushButton:hover{background:#285065;border:2px solid %2;}"
                "QPushButton:disabled{background:#25303c;color:#8c9eaa;border-color:#43536a;}")
                .arg(back[i],colors[i]));
            audioCards_[i]=card;
            audioProbe_[i]=new QMediaPlayer(this); // SOMENTE metadados, sem QAudioOutput
            connect(audioProbe_[i],&QMediaPlayer::durationChanged,this,[this,i](qint64 ms){
                if(ms<=0 || audio_[i].isEmpty() ||
                   audioProbe_[i]->source()!=QUrl::fromLocalFile(audio_[i]))return;
                audioDuration_[i]=ms;
                refreshAudioNames();
            });
            audioRow->addWidget(card,1);
            connect(card,&QPushButton::clicked,this,[this,i]{chooseAudio(i);});
            card->setContextMenuPolicy(Qt::CustomContextMenu);
            connect(card,&QWidget::customContextMenuRequested,this,[this,i,card](const QPoint& pos){
                if(!ttsMini_||stage_!=Stage::Idle)return;
                QMenu menu(card);auto* clear=menu.addAction("Sem este audio");
                if(menu.exec(card->mapToGlobal(pos))==clear){
                    audio_[i].clear();audioDuration_[i]=0;audioProbe_[i]->setSource(QUrl());
                    saveProfile();refreshAudioNames();
                }
            });
        }
        root->addLayout(audioRow);
        auto* voiceRow=new QHBoxLayout;
        autoVoice_=new QCheckBox("Locucao gravada (encerra automaticamente)",this);
        voiceFile_=new QPushButton("ESCOLHER VOZ WAV / MP3",this);
        voiceRow->addWidget(autoVoice_);voiceRow->addWidget(voiceFile_,1);
        root->addLayout(voiceRow);autoVoice_->hide();voiceFile_->hide();
        connect(autoVoice_,&QCheckBox::toggled,this,[this](bool enabled){
            voiceFile_->setEnabled(enabled&&stage_==Stage::Idle);saveProfile();
        });
        connect(voiceFile_,&QPushButton::clicked,this,[this]{
            if(stage_!=Stage::Idle||!ttsMini_)return;
            const auto file=QFileDialog::getOpenFileName(this,"Escolher a voz correspondente ao texto",voicePath_,"Audio (*.wav *.mp3 *.flac *.ogg *.m4a *.aac)");
            if(file.isEmpty())return;
            voicePath_=file;refreshVoiceName();saveProfile();
        });
        refreshAudioNames();
        auto* volRow=new QHBoxLayout;
        volRow->addWidget(new QLabel("VOLUME DA TRILHA (não altera vinhetas):",this));
        volume_=new QSlider(Qt::Horizontal,this);volume_->setRange(0,100);volume_->setValue(100);
        volLabel_=new QLabel("100%",this);volRow->addWidget(volume_,1);volRow->addWidget(volLabel_);
        root->addLayout(volRow);
        auto* editRow=new QHBoxLayout;
        auto* edit=new QPushButton("EDITAR NESTA JANELA",this);
        save_=new QPushButton("SALVAR TXT",this);
        save_->setEnabled(false);
        auto* notepad=new QPushButton("ABRIR NO BLOCO DE NOTAS",this);
        auto* smaller=new QPushButton("A-",this);
        auto* larger=new QPushButton("A+",this);
        editRow->addWidget(edit);editRow->addWidget(save_);editRow->addWidget(notepad);
        editRow->addStretch();editRow->addWidget(smaller);editRow->addWidget(larger);
        root->addLayout(editRow);
        text_=new QPlainTextEdit(this);text_->setReadOnly(true);
        text_->setPlaceholderText("Crie boletins e noticias na pasta LEITURA/TXT. Selecione um TXT e escolha sua mini playlist.");
        // NAO fixar font-size no CSS: isso anulava visualmente os botoes A-/A+.
        text_->setStyleSheet("QPlainTextEdit{background:#162534;color:#f0f6ff;border:1px solid #36516a;border-radius:9px;padding:10px;}");
        QFont readingFont=text_->font();
        readingFont.setPointSize(std::clamp(settings_.value("leitura/tamanhoFonte",15).toInt(),10,32));
        text_->setFont(readingFont);
        root->addWidget(text_,1);
        status_=new QLabel("TXT PRONTO PARA CONFIGURAR",this);
        status_->setStyleSheet("color:#b6d5e8;padding:2px 0;");root->addWidget(status_);
        auto* actions=new QHBoxLayout;
        stopBed_=new QPushButton("■ PARAR TRILHA",this);
        stopBed_->setEnabled(false);
        stopBed_->setToolTip("Durante a leitura, interrompe somente a trilha de fundo; nao avanca a GRADE.");
        done_=new QPushButton("✓ LIDO / ENCERRAR",this);
        done_->setEnabled(false);
        done_->setMinimumSize(188,44);
        done_->setStyleSheet("QPushButton{background:#a93437;color:white;border:1px solid #eb6867;"
                             "border-radius:8px;font-size:14px;font-weight:700;padding:8px 13px;}"
                             "QPushButton:hover{background:#c74142;}"
                             "QPushButton:disabled{background:#503337;color:#afa8ad;border-color:#685057;}");
        actions->addWidget(stopBed_);
        actions->addStretch();
        actions->addWidget(done_);
        root->addLayout(actions);

        cueOutput_=new QAudioOutput(this);bedOutput_=new QAudioOutput(this);voiceOutput_=new QAudioOutput(this);
        cueOutput_->setVolume(previewVolume_);
        bedOutput_->setVolume(previewVolume_);
        cuePlayer_=new QMediaPlayer(this);cuePlayer_->setAudioOutput(cueOutput_);
        bedPlayer_=new QMediaPlayer(this);bedPlayer_->setAudioOutput(bedOutput_);
        voicePlayer_=new QMediaPlayer(this);voicePlayer_->setAudioOutput(voiceOutput_);
        connect(voicePlayer_,&QMediaPlayer::mediaStatusChanged,this,[this](QMediaPlayer::MediaStatus st){
            if(st==QMediaPlayer::EndOfMedia&&stage_==Stage::Reading&&ttsMini_&&autoVoice_->isChecked())endReading();
        });
        connect(voicePlayer_,&QMediaPlayer::errorOccurred,this,[this](QMediaPlayer::Error e,const QString& why){
            if(e!=QMediaPlayer::NoError&&stage_==Stage::Reading)fail("Falha na voz: "+why);
        });
        bedPlayer_->setLoops(QMediaPlayer::Infinite);
        connect(cuePlayer_,&QMediaPlayer::mediaStatusChanged,this,[this](QMediaPlayer::MediaStatus st){
            if(st!=QMediaPlayer::EndOfMedia)return;
            if(stage_==Stage::Opening)beginReading();
            else if(stage_==Stage::Closing)finish();
        });
        connect(cuePlayer_,&QMediaPlayer::errorOccurred,this,[this](QMediaPlayer::Error e,const QString& why){
            if(e==QMediaPlayer::NoError||stage_==Stage::Idle)return;
            fail("Falha na vinheta: "+why);
        });
        connect(bedPlayer_,&QMediaPlayer::errorOccurred,this,[this](QMediaPlayer::Error e,const QString& why){
            if(e==QMediaPlayer::NoError||stage_!=Stage::Reading)return;
            fail("Falha na trilha: "+why);
        });
        connect(openTxt,&QPushButton::clicked,this,[this]{
            if(stage_!=Stage::Idle)return;
            const QString file=QFileDialog::getOpenFileName(this,"Abrir TXT de leitura",leituraTxtFolder(),"Textos (*.txt)");
            if(!file.isEmpty())selectTxt(file);
        });
        connect(folder,&QPushButton::clicked,this,[this]{
            QDir().mkpath(leituraTxtFolder());
            QDesktopServices::openUrl(QUrl::fromLocalFile(leituraTxtFolder()));
        });
        connect(edit,&QPushButton::clicked,this,[this,edit]{
            if(txtPath_.isEmpty()||stage_!=Stage::Idle)return;
            const bool enabled=text_->isReadOnly();
            if(!enabled && text_->document()->isModified()) {
                QMessageBox::information(this,"Salvar TXT","Salve o texto antes de sair da edição.");return;
            }
            text_->setReadOnly(!enabled);
            edit->setText(enabled?"CONCLUIR EDIÇÃO":"EDITAR NESTA JANELA");
            save_->setEnabled(enabled);
        });
        connect(save_,&QPushButton::clicked,this,[this]{saveTxt();});
        connect(notepad,&QPushButton::clicked,this,[this]{
            if(txtPath_.isEmpty()||stage_!=Stage::Idle)return;
            if(text_->document()->isModified()){
                QMessageBox::information(this,"TXT alterado","Salve as edições antes de abrir no Bloco de Notas.");return;
            }
#ifdef Q_OS_WIN
            if(!QProcess::startDetached("notepad.exe",{txtPath_}))
                QMessageBox::warning(this,"Bloco de Notas","Não foi possível abrir o editor externo.");
#else
            QDesktopServices::openUrl(QUrl::fromLocalFile(txtPath_));
#endif
        });
        connect(smaller,&QPushButton::clicked,this,[this]{setFontSize(-1);});
        connect(larger,&QPushButton::clicked,this,[this]{setFontSize(1);});
        connect(volume_,&QSlider::valueChanged,this,[this](int pct){
            volLabel_->setText(QString::number(pct)+"%");
            bedOutput_->setVolume(masterVolume_*pct/100.0);
            saveProfile();
        });
        connect(done_,&QPushButton::clicked,this,[this]{endReading();});
        connect(stopBed_,&QPushButton::clicked,this,[this]{
            if(stage_!=Stage::Reading||audio_[1].isEmpty())return;
            if(bedPlayer_->playbackState()==QMediaPlayer::PlayingState){
                bedPlayer_->stop();
                stopBed_->setText("▶ RETOMAR TRILHA");
                status_->setText("TRILHA INTERROMPIDA PELO OPERADOR • leitura permanece no AR");
            }else{
                bedPlayer_->play();
                stopBed_->setText("■ PARAR TRILHA");
                status_->setText("LEITURA AO VIVO • TRILHA RETOMADA EM LOOP");
            }
        });
        QDir().mkpath(leituraTxtFolder());
        auto* externalText=new QTimer(this);externalText->setInterval(1500);
        connect(externalText,&QTimer::timeout,this,[this]{
            if(txtPath_.isEmpty()||!text_->isReadOnly()||text_->document()->isModified())return;
            QString issue;const auto content=readTxt(txtPath_,issue);
            if(!issue.isEmpty()||content==text_->toPlainText())return;
            const int oldScroll=text_->verticalScrollBar()->value();
            const int oldPosition=text_->textCursor().position();
            text_->setPlainText(content);text_->document()->setModified(false);
            auto cursor=text_->textCursor();
            cursor.setPosition(std::min(oldPosition,text_->document()->characterCount()-1));
            text_->setTextCursor(cursor);text_->verticalScrollBar()->setValue(oldScroll);
        });
        externalText->start();
    }

    ~LeituraWindow() override {stage_=Stage::Idle;cuePlayer_->stop();bedPlayer_->stop();voicePlayer_->stop();}

    bool selectTxt(const QString& path){
        if(stage_!=Stage::Idle)return false;
        if(!txtPath_.isEmpty()&&text_->document()->isModified()){
            QMessageBox::warning(this,"TXT não salvo","Salve o texto antes de selecionar outro TXT.");return false;
        }
        QString err;const QString content=readTxt(path,err);
        if(!err.isEmpty()){status_->setText(err);return false;}
        txtPath_=canonicalTxt(path);
        fileLabel_->setText(QFileInfo(txtPath_).fileName());fileLabel_->setToolTip(txtPath_);
        text_->setPlainText(content);text_->document()->setModified(false);
        text_->setReadOnly(true);save_->setEnabled(false);
        settings_.sync();
        const auto key=txtSettingsKey(txtPath_);
        ttsMini_=settings_.value(key+"/ttsMiniRev610",false).toBool();
        voicePath_=settings_.value(key+"/voicePath").toString();
        {const QSignalBlocker guard(autoVoice_);autoVoice_->setChecked(ttsMini_&&settings_.value(key+"/autoVoice",false).toBool());}
        autoVoice_->setVisible(ttsMini_);voiceFile_->setVisible(ttsMini_);
        voiceFile_->setEnabled(autoVoice_->isChecked());refreshVoiceName();
        for(int i=0;i<3;++i){
            audio_[i]=settings_.value(key+"/audio"+QString::number(i)).toString();
            audioDuration_[i]=0;
            audioProbe_[i]->setSource(audio_[i].isEmpty()?QUrl():QUrl::fromLocalFile(audio_[i]));
        }
        {const QSignalBlocker guard(volume_);volume_->setValue(settings_.value(key+"/trilhaVolumeR21Q",100).toInt());}
        volLabel_->setText(QString::number(volume_->value())+"%");
        refreshAudioNames();
        status_->setText(ttsMini_?"MINI PLAYLIST TTS: vinhetas e trilha opcionais; botao direito para remover. Confira a voz antes de agendar.":
            "TXT PRONTO. Salve alterações e confira os três áudios antes de agendar na GRADE.");
        return true;
    }

    bool armOnAir(const QString& txt,const QAudioDevice& dev,double vol,
                  std::function<void()> done,std::function<void()> stopped,QString& error){
        if(stage_!=Stage::Idle){error="Já existe uma leitura ou teste em andamento.";return false;}
        if(text_->document()->isModified()){
            error="TXT editado mas não salvo. Salve antes de entrar no AR.";return false;
        }
        if(!selectTxt(txt)){
            error="TXT indisponível para leitura. Corrija o arquivo no painel LEITURA.";return false;
        }
        if(!checkReady(error))return false;
        if(dev.isNull()){error="Saída AR não configurada.";return false;}
        onAir_=true;onDone_=std::move(done);onStopped_=std::move(stopped);
        masterVolume_=std::clamp(vol,0.0,1.0);
        cueOutput_->setDevice(dev);bedOutput_->setDevice(dev);voiceOutput_->setDevice(dev);
        cueOutput_->setVolume(masterVolume_);voiceOutput_->setVolume(masterVolume_);
        bedOutput_->setVolume(masterVolume_*volume_->value()/100.0);
        begin();return true;
    }
    void cancelFromMain(){
        if(!onAir_)return;
        onDone_={};onStopped_={};onAir_=false;reset();
        hide();
    }
    bool onAirActive()const{return onAir_&&stage_!=Stage::Idle;}
    void setAirMaster(double master){
        if(!onAir_)return;
        masterVolume_=std::clamp(master,0.0,1.0);
        cueOutput_->setVolume(masterVolume_);voiceOutput_->setVolume(masterVolume_);
        bedOutput_->setVolume(masterVolume_*volume_->value()/100.0);
    }
protected:
    void resizeEvent(QResizeEvent* event) override {
        QDialog::resizeEvent(event);
        // Ao maximizar, os tres cartoes aproveitam a nova largura para o nome.
        refreshAudioNames();
    }
    void closeEvent(QCloseEvent* event) override {
        if(onAirActive()){
            if(QMessageBox::question(this,"LEITURA NO AR","Interromper a leitura? Isso parará o AR; não avançará automaticamente.")!=QMessageBox::Yes){event->ignore();return;}
            abortOnAir();
        }
        if(text_->document()->isModified()){
            QMessageBox::information(this,"TXT não salvo","Salve a edição do TXT antes de fechar.");
            event->ignore();return;
        }
        QDialog::closeEvent(event);
    }
private:
    enum class Stage{Idle,Opening,Reading,Closing};
    QSettings settings_;
    QString txtPath_;
    QString audio_[3];
    QLabel* fileLabel_=nullptr;
    QPushButton* audioCards_[3]={};
    QMediaPlayer* audioProbe_[3]={};
    qint64 audioDuration_[3]={};
    QLabel* status_=nullptr;
    QLabel* volLabel_=nullptr;
    QSlider* volume_=nullptr;
    QPlainTextEdit* text_=nullptr;
    QPushButton* save_=nullptr;
    QPushButton* stopBed_=nullptr;
    QPushButton* done_=nullptr;
    QCheckBox* autoVoice_=nullptr;
    QPushButton* voiceFile_=nullptr;
    QString voicePath_;
    bool ttsMini_=false;
    QMediaPlayer* voicePlayer_=nullptr;
    QAudioOutput* voiceOutput_=nullptr;
    QMediaPlayer* cuePlayer_=nullptr;
    QMediaPlayer* bedPlayer_=nullptr;
    QAudioOutput* cueOutput_=nullptr;
    QAudioOutput* bedOutput_=nullptr;
    QAudioDevice previewDevice_;
    bool previewIsolated_=false;
    bool onAir_=false;
    double previewVolume_=0.85,masterVolume_=0.85;
    Stage stage_=Stage::Idle;
    std::function<void()> onDone_,onStopped_;

    void setFontSize(int delta){
        if(!text_)return;
        QFont font=text_->font();
        const int current=font.pointSize()>0?font.pointSize():15;
        const int next=std::clamp(current+delta,10,32);
        font.setPointSize(next);
        text_->setFont(font);
        settings_.setValue("leitura/tamanhoFonte",next);
        // Reposiciona o cursor e redesenha sem mudar o TXT em disco.
        text_->viewport()->update();
    }
    void refreshAudioNames(){
        const QString names[]={"01   ENTRADA  ▶","02   TRILHA EM LOOP  ♫","03   SAÍDA  ↪"};
        for(int i=0;i<3;++i){
            if(!audioCards_[i])continue;
            const QString filename=audio_[i].isEmpty()?"Clique para escolher o áudio":QFileInfo(audio_[i]).fileName();
            // Respeitar a largura REAL de cada cartao, inclusive com janela
            // maximizada. Evita truncar nomes desnecessariamente em 235 px.
            const int available=std::max(110,audioCards_[i]->width()-38);
            const QString visible=audio_[i].isEmpty()?filename:
                QFontMetrics(audioCards_[i]->font()).elidedText(filename,Qt::ElideMiddle,available);
            QString duration;
            if(audioDuration_[i]>0){
                const qint64 seconds=(audioDuration_[i]+999)/1000;
                duration=QString("    •    %1:%2").arg(seconds/60,2,10,QChar('0'))
                    .arg(seconds%60,2,10,QChar('0'));
            }
            audioCards_[i]->setText(names[i]+"\n"+visible+duration);
            audioCards_[i]->setToolTip(audio_[i].isEmpty()?"Clique para selecionar um áudio":
               audio_[i]+"\nClique para substituir o arquivo");
        }
    }
    void refreshVoiceName(){
        voiceFile_->setText(voicePath_.isEmpty()?QStringLiteral("ESCOLHER VOZ WAV / MP3"):QFileInfo(voicePath_).fileName());
        voiceFile_->setToolTip(voicePath_);
    }
    void saveProfile(){
        if(txtPath_.isEmpty()||stage_!=Stage::Idle)return;
        const auto key=txtSettingsKey(txtPath_);
        for(int i=0;i<3;++i)settings_.setValue(key+"/audio"+QString::number(i),audio_[i]);
        settings_.setValue(key+"/trilhaVolumeR21Q",volume_->value());
        if(ttsMini_){settings_.setValue(key+"/autoVoice",autoVoice_->isChecked());settings_.setValue(key+"/voicePath",voicePath_);}
        settings_.sync();
    }
    void chooseAudio(int i){
        if(txtPath_.isEmpty()||stage_!=Stage::Idle)return;
        const QString filename=QFileDialog::getOpenFileName(this,"Selecionar áudio da mini playlist",QFileInfo(audio_[i]).absolutePath(),
             "Áudios (*.mp3 *.wav *.flac *.ogg *.aac *.m4a *.wma)");
        if(filename.isEmpty())return;
        audio_[i]=QFileInfo(filename).absoluteFilePath();
        audioDuration_[i]=0;audioProbe_[i]->setSource(QUrl::fromLocalFile(audio_[i]));
        saveProfile();refreshAudioNames();
    }
    bool saveTxt(){
        if(txtPath_.isEmpty()||stage_!=Stage::Idle)return false;
        QSaveFile file(txtPath_);
        const QByteArray content=text_->toPlainText().toUtf8();
        if(!file.open(QIODevice::WriteOnly) || file.write(content)!=content.size() || !file.commit()){
            file.cancelWriting();
            QMessageBox::warning(this,"Salvar TXT","Não foi possível gravar o arquivo. Original preservado.");return false;
        }
        if(ttsMini_&&text_->document()->isModified()&&!voicePath_.isEmpty()){
            voicePath_.clear();autoVoice_->setChecked(false);refreshVoiceName();saveProfile();
            status_->setText("TXT SALVO. O texto mudou: associe a nova voz antes de executar em modo gravado.");
        }else status_->setText("TXT SALVO: "+QFileInfo(txtPath_).fileName());
        text_->document()->setModified(false);
        return true;
    }
    bool checkReady(QString& error)const{
        if(txtPath_.isEmpty()) {error="Selecione um TXT.";return false;}
        QString txtError;
        readTxt(txtPath_,txtError);
        if(!txtError.isEmpty()){error=txtError;return false;}
        if(ttsMini_&&autoVoice_->isChecked()&&(!QFileInfo(voicePath_).isFile()||!QFileInfo(voicePath_).isReadable())){
            error="Escolha uma voz gravada valida para a mini playlist TTS.";return false;
        }
        for(int i=0;i<3;++i){
            if(ttsMini_&&audio_[i].isEmpty())continue;
            if(audio_[i].isEmpty()||!QFileInfo(audio_[i]).isReadable()||!QFileInfo(audio_[i]).isFile()){
                error=QString("Áudio %1 não configurado ou ausente. Configure a entrada, a trilha e a saída do TXT.").arg(i+1);
                return false;
            }
        }
        return true;
    }
    void begin(){
        stage_=Stage::Opening;stopBed_->setEnabled(false);done_->setEnabled(false);
        text_->setReadOnly(true);autoVoice_->setEnabled(false);voiceFile_->setEnabled(false);
        if(ttsMini_&&audio_[0].isEmpty()){beginReading();return;}
        status_->setText(onAir_?"NO AR: VINHETA DE ENTRADA":"PRÉ: VINHETA DE ENTRADA");
        cuePlayer_->setSource(QUrl::fromLocalFile(audio_[0]));if(stage_==Stage::Opening)cuePlayer_->play();
    }
    void beginReading(){
        stage_=Stage::Reading;
        const bool recorded=ttsMini_&&autoVoice_->isChecked();
        done_->setEnabled(true);stopBed_->setEnabled(!audio_[1].isEmpty());
        done_->setText(recorded?"ENCERRAR VOZ / SAIDA":"✓ LIDO / ENCERRAR");
        stopBed_->setText("■ PARAR TRILHA");
        status_->setText(recorded?"NO AR: VOZ GRAVADA • encerramento automatico":"NO AR: LEITURA AO VIVO");
        if(!audio_[1].isEmpty()){
            bedPlayer_->setSource(QUrl::fromLocalFile(audio_[1]));if(stage_!=Stage::Reading)return;bedPlayer_->play();
        }
        if(recorded&&stage_==Stage::Reading){voicePlayer_->setSource(QUrl::fromLocalFile(voicePath_));if(stage_==Stage::Reading)voicePlayer_->play();}
    }
    void endReading(){
        if(stage_!=Stage::Reading)return;
        stage_=Stage::Closing;
        done_->setEnabled(false);stopBed_->setEnabled(false);voicePlayer_->stop();bedPlayer_->stop();
        if(ttsMini_&&audio_[2].isEmpty()){finish();return;}
        status_->setText(onAir_?"NO AR: VINHETA DE SAÍDA":"PRÉ: VINHETA DE SAÍDA");
        cuePlayer_->setSource(QUrl::fromLocalFile(audio_[2]));if(stage_==Stage::Closing)cuePlayer_->play();
    }
    void finish(){
        const bool wasAir=onAir_;
        auto callback=std::move(onDone_);onStopped_={};onAir_=false;
        reset();status_->setText("LEITURA CONCLUÍDA • aguardando próximo TXT");
        if(wasAir){
            hide(); // Concluiu o boletim: liberar visualmente o estúdio para o próximo item.
            // Avançar a GRADE somente APÓS o decoder sinalizar fim da vinheta de saída.
            QPointer<QWidget> guard(parentWidget());
            if(guard)QTimer::singleShot(0,guard.data(),[guard,callback=std::move(callback)]{
                if(guard && callback)callback();
            });
        }
    }
    void reset(){
        stage_=Stage::Idle;
        cuePlayer_->stop();bedPlayer_->stop();voicePlayer_->stop();
        autoVoice_->setEnabled(true);voiceFile_->setEnabled(autoVoice_->isChecked());
        done_->setText("✓ LIDO / ENCERRAR");stopBed_->setEnabled(false);
        stopBed_->setText("■ PARAR TRILHA");done_->setEnabled(false);
    }
    void fail(const QString& message){
        status_->setText(message);
        if(onAir_)abortOnAir();
        else reset();
    }
    void abortOnAir(){
        auto callback=std::move(onStopped_);onDone_={};onAir_=false;
        reset();
        QPointer<QWidget> guard(parentWidget());
        if(guard)QTimer::singleShot(0,guard.data(),[guard,callback=std::move(callback)]{
            if(guard && callback)callback();
        });
    }
};
} // namespace

QString leituraTxtFolder(){
    QSettings settings;
    QString folder=settings.value("leitura/pasta").toString();
    if(folder.isEmpty())folder=QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)).filePath("CATARINA FM/LEITURA/TXT");
    return folder;
}

void showLeituraMiniPlaylist(QWidget* parent,const QAudioDevice& previewDevice,
                             double previewMasterVolume,bool previewIsolated,
                             const QString& selectedTxt){
    if(!activeWindow){
        auto* window=new LeituraWindow(parent,previewDevice,previewMasterVolume,previewIsolated);
        activeWindow=window;
    }
    if(!selectedTxt.isEmpty())activeWindow->selectTxt(selectedTxt);
    activeWindow->show();activeWindow->raise();activeWindow->activateWindow();
}

bool beginProgrammedLeitura(QWidget* parent,const QString& txt,
                            const QAudioDevice& arDevice,double arMasterVolume,
                            std::function<void()> onDone,std::function<void()> onStopped,
                            QString& error){
    if(!activeWindow)activeWindow=new LeituraWindow(parent,QAudioDevice{},0.0,false);
    if(!activeWindow->armOnAir(txt,arDevice,arMasterVolume,
          std::move(onDone),std::move(onStopped),error)){
        activeWindow->show();activeWindow->raise();return false;
    }
    activeWindow->show();activeWindow->raise();activeWindow->activateWindow();
    return true;
}

void cancelProgrammedLeitura(){if(activeWindow)activeWindow->cancelFromMain();}
bool programmedLeituraActive(){return activeWindow && activeWindow->onAirActive();}
void updateProgrammedLeituraVolume(double master){if(activeWindow)activeWindow->setAirMaster(master);}

QString createTtsMiniPlaylist(const QString& title,const QString& text,QString& error){
    const auto body=text.trimmed().toUtf8();
    if(body.isEmpty()||body.size()>1024*1024){error="Texto vazio ou superior a 1 MB.";return {};}
    QDir dir(leituraTxtFolder());
    if(!QDir().mkpath(dir.absolutePath())){error="Nao foi possivel criar a pasta LEITURA/TXT.";return {};}
    QString name=title.trimmed();name.replace(QRegularExpression(QStringLiteral("[^\\p{L}\\p{N} _-]")),"_");
    name=name.left(65).trimmed();if(name.isEmpty())name="Locucao";
    const QString path=dir.absoluteFilePath("TTS - "+name+" - "+QUuid::createUuid().toString(QUuid::WithoutBraces).left(12)+".txt");
    if(QFileInfo::exists(path)){error="Nome de arquivo ja existe; tente novamente.";return {};}
    QSettings settings;const auto key=txtSettingsKey(path);
    settings.setValue(key+"/ttsMiniRev610",true);settings.setValue(key+"/autoVoice",false);
    settings.sync();
    if(settings.status()!=QSettings::NoError){error="Falha ao salvar perfil da mini playlist.";return {};}
    QSaveFile file(path);
    if(!file.open(QIODevice::WriteOnly)||file.write(body)!=body.size()||!file.commit()){
        settings.remove(key);settings.sync();error="Falha ao salvar TXT: "+file.errorString();return {};
    }
    return path;
}
