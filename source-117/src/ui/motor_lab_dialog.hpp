#pragma once
// Real playlist/audio test in the independent process. Deliberately restricted
// to a distinct PRE output while the operational AR is stopped. No live fallback.
#include "motor_client.hpp"
#include <QDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QProcess>
#include <QTemporaryDir>
#include <QCoreApplication>
#include <QFileInfo>
#include <QUuid>
#include <QProgressBar>
#include <QCloseEvent>
#include <QAudioDevice>
#include <QJsonObject>
#include <QTimer>
#include <QPointer>

class MotorLabDialog final : public QDialog {
    QTemporaryDir storage_;
    QString socket_;
    MotorClient* client_=nullptr;
    QProcess* worker_=nullptr;
    QJsonObject batch_;
    QLabel *state_=nullptr,*current_=nullptr;
    QProgressBar* progress_=nullptr;
    QPushButton *play_=nullptr,*pause_=nullptr,*stop_=nullptr,*next_=nullptr;
    QTimer* poll_=nullptr;
    bool ready_=false,active_=false,paused_=false,closing_=false,uncertain_=false;
    qint64 pid_=0;
    void controls(){
        const bool idle=ready_&&!uncertain_&&!closing_&&(!client_||!client_->busy());
        play_->setEnabled(idle&&!active_);
        pause_->setEnabled(idle&&active_);
        next_->setEnabled(idle&&active_&&!paused_);
        stop_->setEnabled(ready_&&!closing_);
        pause_->setText(paused_?"CONTINUAR":"PAUSAR");
    }
    void updateStatus(const QJsonObject& r){
        const auto p=r.value("pid").toInteger();
        if(p<=0 || (pid_ && pid_!=p)){
            uncertain_=true;ready_=false;state_->setText("Motor trocado ou resposta inválida. Feche o teste.");controls();return;
        }
        pid_=p;ready_=true;uncertain_=false;
        active_=r.value("active").toBool();paused_=r.value("paused").toBool();
        const auto id=r.value("current").toString();
        QString title=id;
        for(const auto& v:batch_.value("items").toArray()){
            const auto o=v.toObject();
            if(o.value("id").toString()==id){title=o.value("title").toString();break;}
        }
        const auto duration=r.value("duration").toInteger(),position=r.value("position").toInteger();
        current_->setText(id.isEmpty()?"Nenhum áudio":title);
        progress_->setValue(duration>0?int(qBound<qint64>(0,position*1000/duration,1000)):0);
        state_->setText(QString("Motor PID %1 — %2%3").arg(pid_)
            .arg(active_?(paused_?"PAUSADO":"EXECUTANDO"):"PARADO")
            .arg(r.value("error").toString().isEmpty()?QString():QString(" | ")+r.value("error").toString()));
        controls();
    }
    void request(QJsonObject r){
        if(closing_||!client_)return;
        play_->setEnabled(false);pause_->setEnabled(false);next_->setEnabled(false);stop_->setEnabled(false);
        if(!client_->send(r,[this](const QJsonObject& result,const QString& error){
            if(closing_)return;
            if(!error.isEmpty()){
                uncertain_=true;state_->setText("Sem confirmação: "+error+". Nenhum PLAY local será acionado.");controls();return;
            }
            if(!result.value("ok").toBool()){
                state_->setText(result.value("error").toString());controls();return;
            }
            updateStatus(result);
        })){
            state_->setText("Comando não enviado.");controls();
        }
    }
    void poll(){
        if(closing_||!client_||client_->busy()||worker_->state()!=QProcess::Running)return;
        client_->send({{"op","mix_status"}},[this](const QJsonObject& r,const QString& e){
            if(closing_)return;
            if(!e.isEmpty()||!r.value("ok").toBool()){
                if(ready_){uncertain_=true;state_->setText("Sem comunicação com o motor.");controls();}
                return;
            }
            updateStatus(r);
        });
    }
    void shutdown(){
        if(closing_)return;
        closing_=true;
        if(poll_)poll_->stop();
        // This child is exclusively a lab worker on PRE, never the AR service.
        // Kill/wait only on dialog shutdown so no test decoder survives closure.
        if(worker_&&worker_->state()!=QProcess::NotRunning){
            worker_->kill();worker_->waitForFinished(3000);
        }
    }
protected:
    void closeEvent(QCloseEvent* e) override{shutdown();QDialog::closeEvent(e);}
public:
    MotorLabDialog(QWidget* parent,QJsonObject batch,const QAudioDevice& route)
        :QDialog(parent),socket_("CatarinaMotorLab-"+QUuid::createUuid().toString(QUuid::WithoutBraces)),
         batch_(std::move(batch)){
        setWindowTitle("Catarina Motor — homologação fora do AR");
        setModal(true);resize(570,270);
        auto* layout=new QVBoxLayout(this);
        auto* explanation=new QLabel("Processo independente. Teste somente pela saída PRÉ: "+route.description()+
            "\nA programação oficial não será alterada.",this);
        explanation->setWordWrap(true);layout->addWidget(explanation);
        state_=new QLabel("Iniciando motor...",this);state_->setWordWrap(true);layout->addWidget(state_);
        current_=new QLabel("Nenhum áudio",this);current_->setWordWrap(true);layout->addWidget(current_);
        progress_=new QProgressBar(this);progress_->setRange(0,1000);progress_->setTextVisible(false);layout->addWidget(progress_);
        auto* bar=new QHBoxLayout;
        play_=new QPushButton("PLAY",this);pause_=new QPushButton("PAUSAR",this);
        next_=new QPushButton("PRÓXIMO COM FADE",this);stop_=new QPushButton("STOP",this);
        for(auto* b:{play_,pause_,next_,stop_})bar->addWidget(b);
        layout->addLayout(bar);
        auto* volume=new QSlider(Qt::Horizontal,this);volume->setRange(0,100);volume->setValue(35);
        layout->addWidget(new QLabel("Volume da homologação",this));layout->addWidget(volume);
        auto* close=new QPushButton("ENCERRAR TESTE",this);layout->addWidget(close);
        connect(close,&QPushButton::clicked,this,[this]{reject();});
        batch_.insert("route",QString::fromLatin1(route.id().toBase64()));batch_.insert("volume",0.35);
        client_=new MotorClient(socket_,this);
        worker_=new QProcess(this);worker_->setProcessChannelMode(QProcess::ForwardedChannels);
        poll_=new QTimer(this);poll_->setInterval(200);
        connect(poll_,&QTimer::timeout,this,[this]{poll();});
        connect(worker_,&QProcess::errorOccurred,this,[this](QProcess::ProcessError){
            ready_=false;state_->setText("Falha ao abrir CatarinaMotor.exe: "+worker_->errorString());controls();
        });
        connect(worker_,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),this,[this](int,QProcess::ExitStatus){
            if(closing_)return;ready_=false;active_=false;state_->setText("Processo de teste terminou. Nenhum fallback local.");controls();
        });
        connect(play_,&QPushButton::clicked,this,[this]{request(batch_);});
        connect(pause_,&QPushButton::clicked,this,[this]{request({{"op",paused_?"mix_resume":"mix_pause"}});});
        connect(next_,&QPushButton::clicked,this,[this]{request({{"op","mix_next"},{"fadeMs",1800}});});
        connect(stop_,&QPushButton::clicked,this,[this]{request({{"op","mix_stop"}});});
        // Send a volume change only at release, not each drag event.
        connect(volume,&QSlider::sliderReleased,this,[this,volume]{
            batch_.insert("volume",volume->value()/100.0);
            if(active_)request({{"op","mix_volume"},{"volume",volume->value()/100.0}});
        });
        controls();
        const QString exe=QCoreApplication::applicationDirPath()+"/CatarinaMotor.exe";
        if(!storage_.isValid()||!QFileInfo(exe).isFile()){
            state_->setText("CatarinaMotor.exe não encontrado junto da automação ou pasta de teste indisponível.");return;
        }
        worker_->setProgram(exe);worker_->setArguments({"--serve",socket_,storage_.path()});worker_->start();poll_->start();
    }
    ~MotorLabDialog() override{shutdown();}
    void done(int r) override{shutdown();QDialog::done(r);}
};
