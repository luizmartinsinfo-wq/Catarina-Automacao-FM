#include "tts_worker.hpp"
#include <QFileInfo>
#include <QProcess>
#include <QTimer>
#include <QPointer>
#include <memory>

bool TtsWorker::start(const QString& exe,const QString& jobPath,const QString& id,
                      std::function<void(bool,QString)> onDone){
    if(active_.contains(id))return false;
    if(!QFileInfo(exe).isFile()||!QFileInfo(jobPath).isFile()){
        if(onDone)onDone(false,"O executavel da Automacao ou o arquivo do pedido TTS nao foi encontrado.");return false;
    }
    active_.insert(id);
    auto* proc=new QProcess(this);
    proc->setProgram(exe);proc->setArguments({"--catarina-job",jobPath});
    proc->setProcessChannelMode(QProcess::MergedChannels);
    proc->setWorkingDirectory(QFileInfo(exe).absolutePath());
    auto finished=std::make_shared<bool>(false);
    connect(proc,&QProcess::finished,this,[this,proc,id,onDone,finished](int code,QProcess::ExitStatus state){
        if(*finished)return;*finished=true;active_.remove(id);
        const QString message=QString::fromLocal8Bit(proc->readAll()).trimmed().left(500);
        if(onDone)onDone(code==0&&state==QProcess::NormalExit,
            code==0?"Áudio gerado: "+message:"Falha TTS: "+message);
        proc->deleteLater();
    });
    connect(proc,&QProcess::errorOccurred,this,[this,proc,id,onDone,finished](QProcess::ProcessError e){
        if(e!=QProcess::FailedToStart||*finished)return;
        *finished=true;active_.remove(id);
        if(onDone)onDone(false,"Não foi possível iniciar o gerador TTS: "+proc->errorString());
        proc->deleteLater();
    });
    // nunca deixar processo indefinidamente travado (texto + voz + margem).
    QTimer::singleShot(365000,proc,[proc]{if(proc->state()!=QProcess::NotRunning)proc->kill();});
    proc->start();return true;
}
