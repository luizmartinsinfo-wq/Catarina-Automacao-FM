#pragma once
// Operational AR adapter, replacing AirMixSession in MainWindow when explicitly
// selected. The old GUI is still the scheduler; no autonomous FIXO/stream claim.
#include "airmixsession.hpp"
#include "motor_client.hpp"
#include "operational_window.hpp"
#include "recovery_policy.hpp"
#include "radio_programs.hpp"
#include <QProcess>
#include <QStandardPaths>
#include <QCoreApplication>
#include <QFileInfo>
#include <QDir>
#include <QTimer>
#include <QCryptographicHash>
#include <QElapsedTimer>
#include <QPointer>
#include <QLockFile>
#include <QUrl>
#include <QDate>
#include <QJsonArray>
#include <algorithm>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

// Detached child with an exact process handle: closing the UI must not kill
// the AR worker through QProcess's destructor. Explicit STOP/failure still
// use the verified handle, never a recycled PID.
class MotorOwnedProcess {
    QTimer watcher_;
    qint64 pid_=0;
#ifdef Q_OS_WIN
    HANDLE handle_=nullptr;
#else
    QProcess fallback_;
#endif
    QString error_;
    void release(){
        watcher_.stop();
#ifdef Q_OS_WIN
        if(handle_){CloseHandle(handle_);handle_=nullptr;}
#endif
        pid_=0;
    }
public:
    std::function<void()> onExited;
    MotorOwnedProcess(){
        watcher_.setInterval(100);
        QObject::connect(&watcher_,&QTimer::timeout,&watcher_,[this]{
            if(pid_>0&&state()==QProcess::NotRunning){
                release();if(onExited)onExited();
            }
        });
    }
    ~MotorOwnedProcess(){release();}
    QProcess::ProcessState state()const{
#ifdef Q_OS_WIN
        return handle_&&WaitForSingleObject(handle_,0)!=WAIT_OBJECT_0?QProcess::Running:QProcess::NotRunning;
#else
        return fallback_.state();
#endif
    }
    qint64 processId()const{return pid_;}
    QString errorString()const{return error_;}
    bool start(const QString& exe,const QStringList& args){
        if(state()!=QProcess::NotRunning)return false;
        release();
#ifdef Q_OS_WIN
        qint64 pid=0;
        if(!QProcess::startDetached(exe,args,QFileInfo(exe).absolutePath(),&pid)){
            error_="Nao foi possivel iniciar o motor independente";return false;
        }
        handle_=OpenProcess(SYNCHRONIZE|PROCESS_TERMINATE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,DWORD(pid));
        if(!handle_){error_="Nao foi possivel confirmar o processo do motor";return false;}
        pid_=pid;
#else
        fallback_.setProgram(exe);fallback_.setArguments(args);fallback_.start();
        if(!fallback_.waitForStarted(700)){error_=fallback_.errorString();return false;}
        pid_=fallback_.processId();
#endif
        watcher_.start();return true;
    }
    void kill(){
#ifdef Q_OS_WIN
        if(handle_)TerminateProcess(handle_,1);
#else
        fallback_.kill();
#endif
    }
    bool waitForFinished(int ms){
#ifdef Q_OS_WIN
        if(handle_&&WaitForSingleObject(handle_,DWORD(ms))!=WAIT_OBJECT_0)return false;
#else
        if(fallback_.state()!=QProcess::NotRunning&&!fallback_.waitForFinished(ms))return false;
#endif
        release();return true;
    }
};

class RemoteAirMixSession final : public AirMixSession {
    MotorOwnedProcess worker_;
    bool preserveOnExit_=false;
    QPointer<AirMixSession> auxiliary_;
    AirMixSession* target(){return auxiliary_?auxiliary_.data():this;}
    MotorClient* client_;
    QTimer poll_;
    QString socket_,folder_,exe_;
    bool active_=false,paused_=false,uncertain_=false,stopping_=false;
    bool workerOwned_=false,adopted_=false;
    QString sessionId_;
    QJsonObject rigidGuard_,flexGuard_,streamNextRequest_,clockRequest_;
    bool clockMode_=false;
    bool streamMode_=false,streamConnected_=false,waitingFixed_=false;
    QString streamMeters_;
    QJsonObject arVu_;
    bool volumeTurn_=true;
    qint64 seq_=0,pid_=0,position_=0,duration_=0;
    quint64 epoch_=0;
    QString file_,tail_,current_,lastAudibleId_;
    QElapsedTimer statusAge_,workerHealthClock_;
    catarina::recovery::WorkerHealth workerHealth_;
    bool killRequested_=false;
    bool tailLoop_=false,looping_=false;
    std::optional<qint64> next_;
    std::vector<catarina::Item> items_;
    std::vector<std::string> blocks_;
    std::optional<double> volume_;
    QAudioDevice route_;
    QString error_;
    // Critical commands are confirmed before the old local audio path may
    // advance. No nested event loop or automatic retry of uncertain mutations.
    QJsonObject command(QJsonObject r,QString& why){
        ++epoch_;
        const auto op=r.value("op").toString();
        if(workerOwned_&&!sessionId_.isEmpty()&&op!="mix_status"&&op!="mix_attach")
            r.insert("expectedSession",sessionId_);
        // Use a direct named-pipe exchange rather than launching another
        // Qt/FFmpeg executable for every command. Bound waits, no nested
        // GUI event loop, and never retry an ambiguous mutation.
        QLocalSocket rpc;
        QElapsedTimer deadline;deadline.start();
        rpc.connectToServer(socket_);
        if(rpc.state()!=QLocalSocket::ConnectedState&&!rpc.waitForConnected(400)){
            why="Motor indisponível: "+rpc.errorString();return {};
        }
        const QByteArray payload=QJsonDocument(r).toJson(QJsonDocument::Compact)+"\n";
        if(payload.size()>4*1024*1024-1||rpc.write(payload)!=payload.size()){
            why="Envio IPC incompleto; estado remoto incerto";return {};
        }
        rpc.flush();
        while(rpc.bytesToWrite()>0){
            const auto remaining=1500-deadline.elapsed();
            if(remaining<=0||!rpc.waitForBytesWritten(int(remaining))){
                why="Motor não confirmou envio; estado remoto incerto";return {};
            }
        }
        QByteArray reply;
        while(true){
            reply+=rpc.readAll();
            if(reply.size()>4*1024*1024){why="Resposta IPC excede limite";return {};}
            if(reply.contains('\n'))break;
            const auto remaining=1500-deadline.elapsed();
            if(remaining<=0||rpc.state()==QLocalSocket::UnconnectedState||!rpc.waitForReadyRead(int(remaining))){
                reply+=rpc.readAll();
                if(reply.contains('\n'))break;
                why="Motor não confirmou comando; estado remoto incerto";return {};
            }
        }
        QJsonParseError parse;
        const auto d=QJsonDocument::fromJson(reply.left(reply.indexOf('\n')),&parse);
        if(parse.error!=QJsonParseError::NoError||!d.isObject()||!d.object().value("ok").isBool()){
            why="Motor não retornou resposta válida";return {};
        }
        auto result=d.object();
        if(!result.value("ok").toBool())why=result.value("error").toString("Comando recusado");
        return result;
    }
    bool ensure(QString& why){
        if(uncertain_){why="Estado do motor incerto; confirme STOP antes de continuar";return false;}
        if(adopted_&&workerOwned_){
            if(active_)return true;
            const auto status=command({{"op","mix_status"}},why);
            if(confirmed(status,why)&&!status.value("active").toBool())return true;
            QLockFile lock(folder_+"/motor.lock");lock.setStaleLockTime(0);
            if(!lock.tryLock(0)){why="Motor anterior ainda controla a saída AR";return false;}
            lock.unlock();adopted_=false;workerOwned_=false;pid_=0;
        }
        if(worker_.state()==QProcess::Running&&workerOwned_)return true;
        if(worker_.state()!=QProcess::NotRunning){why="Processo anterior ainda está ativo";return false;}
        if(!QFileInfo(exe_).isFile()||!QDir().mkpath(folder_)){
            why="CatarinaMotor.exe ou pasta de controle indisponível";return false;
        }
        // A previous GUI may have exited after STOP, leaving an idle motor.
        // Only release the PID actually holding our folder lock, with its
        // exact session token. An active or uncertain motor is never displaced.
        {
            QLockFile lock(folder_+"/motor.lock");lock.setStaleLockTime(0);
            if(!lock.tryLock(0)){
                qint64 lockPid=0;QString host,app;
                QString issue;
                const auto prior=command({{"op","mix_status"}},issue);
                const auto token=prior.value("session").toString();
                if(!lock.getLockInfo(&lockPid,&host,&app)||lockPid<=0||
                   !prior.value("ok").toBool()||prior.value("pid").toInteger()!=lockPid||
                   !prior.value("active").isBool()||prior.value("active").toBool()||token.isEmpty()){
                    why="Motor anterior ativo ou nao confirmado; AR protegido. "+issue;return false;
                }
                const auto released=command({{"op","mix_release_idle"},{"expectedSession",token}},issue);
                if(!released.value("ok").toBool()||released.value("pid").toInteger()!=lockPid||
                   !lock.tryLock(1000)){
                    why="Motor anterior parado, mas liberacao nao confirmada: "+issue;return false;
                }
            }
            lock.unlock();
        }
        if(!worker_.start(exe_,{"--serve",socket_,folder_})){why=worker_.errorString();return false;}
        // Process has its own exclusive lock; a preexisting process is never
        // adopted or silently displaced. Check PID against the child we own.
        QElapsedTimer t;t.start();
        QString lastStartupIssue;
        while(t.elapsed()<3500&&worker_.state()==QProcess::Running){
            QString issue;
            const auto r=command({{"op","mix_status"}},issue);
            if(r.value("ok").toBool()&&r.value("pid").toInteger()==worker_.processId()&&!r.value("active").toBool()){
                workerOwned_=true;pid_=worker_.processId();seq_=r.value("seq").toInteger();
                workerHealthClock_.start();workerHealth_.healthy();killRequested_=false;sessionId_=r.value("session").toString();
                poll_.start();return true;
            }
            lastStartupIssue=issue;
            if(worker_.state()!=QProcess::Running)break;
        }
        worker_.kill();worker_.waitForFinished(2000);
        why="Motor novo nao confirmou inicializacao: "+lastStartupIssue;return false;
    }
    void terminateOwned(){
        if(adopted_){uncertain_=true;active_=true;return;}
        if(worker_.state()!=QProcess::NotRunning){
            worker_.kill();worker_.waitForFinished(3000);
        }
        const bool alive=worker_.state()!=QProcess::NotRunning;
        workerOwned_=alive;poll_.stop();active_=alive;paused_=false;uncertain_=alive;
        if(!alive)pid_=0;
    }
    bool confirmed(const QJsonObject& r,QString& why){
        if(!r.value("ok").toBool())return false;
        if(r.value("pid").toInteger()!=pid_){
            why="PID remoto mudou";return false;
        }
        return true;
    }
    void failRemote(QString why){
        if(stopping_)return;
        QPointer<AirMixSession> receiver=target();
        stop();
        if(receiver&&receiver->onFailure)receiver->onFailure(why);
    }
    void statusFields(const QJsonObject& r){
        paused_=r.value("paused").toBool();waitingFixed_=r.value("waitingFixed").toBool();
        statusAge_.restart();
        streamConnected_=r.value("streamConnected").toBool();streamMeters_=r.value("streamMeters").toString();
        arVu_=r.value("arVu").toObject();
        sessionId_=r.value("session").toString();
        position_=r.value("position").toInteger();duration_=r.value("duration").toInteger();
        file_=r.value("file").toString();tail_=r.value("tail").toString();current_=r.value("current").toString();
        tailLoop_=r.value("tailLoop").toBool();looping_=r.value("looping").toBool();
        next_=r.value("nextCueMs").isDouble()?std::optional<qint64>(r.value("nextCueMs").toInteger()):std::nullopt;
    }
    void consume(const QJsonObject& r){
        QString why;
        if(!confirmed(r,why)){if(active_)failRemote(why);return;}
        if(r.value("eventsLost").toBool()){failRemote("Histórico de eventos do motor perdido");return;}
        const auto generation=epoch_;
        statusFields(r);
        for(const auto& v:r.value("events").toArray()){
            const auto e=v.toObject();const auto n=e.value("seq").toInteger();
            if(n<=seq_)continue;
            if(n!=seq_+1){failRemote("Eventos de áudio fora de ordem");return;}
            seq_=n;
            const auto type=e.value("type").toString();
            const auto id=e.value("id").toString().toStdString();
            auto* receiver=target();
            if(type=="cue"){
                if(receiver->onCue&&!receiver->onCue(id)){failRemote("Ocorrência remota diverge da GRADE/MAPA");return;}
            }else if(type=="audio_started"){
                lastAudibleId_=QString::fromStdString(id);
                const auto i=std::find_if(items_.begin(),items_.end(),[&](const auto& item){return item.id==id;});
                if(i!=items_.end()&&receiver->onAudioStarted)receiver->onAudioStarted(*i);
            }else if(type=="need_more"){
                // Status describes the current motor tail, not the old batch.
                // A request queued before FIXO must not extend the new batch.
                if(QString::fromStdString(id)==tail_&&receiver->onNeedMore)
                    receiver->onNeedMore(id);
            }else if(type=="voice_intro"){
                if(receiver->onVoiceIntro)receiver->onVoiceIntro(id);
            }else if(type=="voice_finished"){
                if(receiver->onVoiceFinished)receiver->onVoiceFinished(id);
            }else if(type=="prefetch_warning"){
                if(receiver->onPrefetchWarning)receiver->onPrefetchWarning(e.value("detail").toString());
            }else if(type=="stream_connected"){
                if(onStreamConnected)onStreamConnected();
            }else if(type=="stream_failed"){
                if(onStreamFailed)onStreamFailed(e.value("detail").toString());
            }else if(type=="fixed_flex_limit"){
                clockMode_=false;clockRequest_={};active_=false;paused_=false;auxiliary_.clear();rigidGuard_={};flexGuard_={};
                if(onFlexLimit)onFlexLimit(id,e.value("detail").toString());
                else if(onFailure)onFailure("Limite flexível sem controlador operacional");
                return;
            }else if(type=="fixed_flex_wait"){
                if(onPrefetchWarning)onPrefetchWarning("FIXO FLEXIVEL: aguardando fim do audio no motor");
            }else if(type=="fixed_stream_wait"){
                if(onFixedStreamWaiting)onFixedStreamWaiting();
            }else if(type=="fixed_stream_started"){
                active_=true;paused_=false;clockMode_=false;clockRequest_={};streamMode_=true;auxiliary_.clear();
                rigidGuard_={};flexGuard_={};items_.clear();blocks_.clear();
                streamNextRequest_={};
                if(onFixedStreamStarted)onFixedStreamStarted(id,e.value("detail").toString(),e.value("streamId").toString());
                else failRemote("FIXO streaming sem controlador operacional");
                return;
            }else if(type=="clock_started"){
                clockMode_=true;clockRequest_={};streamMode_=false;
                items_.clear();blocks_.clear();
                if(!onClockStarted||!onClockStarted(id,e.value("detail").toString())){
                    failRemote("Hora Certa do motor diverge da programacao");return;
                }
            }else if(type=="clock_skipped"){
                if(onPrefetchWarning)onPrefetchWarning("HORA CERTA: "+e.value("detail").toString());
            }else if(type=="stream_resumed"||type=="clock_resumed"||type=="fixed_audio_started"){
                const bool fixed=type=="fixed_audio_started";
                const bool clock=type=="clock_resumed";
                std::vector<catarina::Item> resumed;std::vector<std::string> blocks;
                const auto live=e.value("live").toArray();
                if(live.isEmpty()||live.size()>8){failRemote("Reserva de retorno do streaming inválida");return;}
                for(const auto& value:live){
                    const auto x=value.toObject();
                    resumed.push_back({x.value("id").toString().toStdString(),x.value("code").toString().toStdString(),
                        x.value("title").toString().toStdString(),x.value("path").toString().toStdString(),
                        static_cast<catarina::ItemType>(x.value("type").toInt(-1)),0});
                    blocks.push_back(x.value("block").toString().toStdString());
                }
                clockMode_=false;clockRequest_={};streamMode_=false;streamConnected_=false;streamNextRequest_={};streamMeters_.clear();
                if(fixed){
                    active_=true;paused_=false;
                    rigidGuard_={};flexGuard_={};auxiliary_.clear();waitingFixed_=false;
                    if(!onFixedAudioStarted||!onFixedAudioStarted(id,e.value("detail").toString(),resumed,blocks,e.value("audioFinished").toBool())){
                        failRemote("FIXO de audio nao corresponde a programacao");return;
                    }
                }else if(!onStreamResumed||!onStreamResumed(QString::fromStdString(id),resumed,blocks,clock)){
                    failRemote("Retorno do streaming não corresponde à programação");return;
                }
                items_=std::move(resumed);blocks_=std::move(blocks);
            }else if(type=="fixed_stream_rejected"){
                rigidGuard_={};
                flexGuard_={};
                if(onPrefetchWarning)onPrefetchWarning("FIXO: "+e.value("detail").toString());
            }else if(type=="fixed_due"){
                clockMode_=false;clockRequest_={};active_=false;paused_=false;auxiliary_.clear();rigidGuard_={};flexGuard_={};
                if(onRigidDue)onRigidDue(id,e.value("detail").toString());
                else if(onFailure)onFailure("FIXO chegou sem controlador operacional");
                return;
            }else if(type=="complete"){
                clockMode_=false;clockRequest_={};active_=false;paused_=false;auxiliary_.clear();rigidGuard_={};flexGuard_={};
                if(receiver->onComplete)receiver->onComplete();
                return;
            }else if(type=="stop"){
                failRemote("Sessão de áudio encerrada externamente");return;
            }else if(type=="failure"){
                failRemote(e.value("detail").toString());return;
            }
            // A callback may issue a new command (e.g. append). Do not apply
            // older telemetry over a newer session; consume remaining events
            // on the next poll instead.
            if(generation!=epoch_)return;
        }
        if(!r.value("active").toBool()&&active_)failRemote("Motor parou sem evento de conclusão");
    }
    void poll(){
        if(!workerOwned_||stopping_)return;
        if(!active_&&!uncertain_)return;
        // Never infer worker failure from the time the GUI spent frozen.
        // Send a fresh probe first; only consecutive failed probes qualify.
        if(killRequested_||client_->busy())return;
        const auto generation=epoch_;
        if(volume_&&!uncertain_&&volumeTurn_){
            volumeTurn_=false;
            const double v=*volume_;volume_.reset();
            client_->send({{"op","mix_volume"},{"volume",v},{"expectedSession",sessionId_}},[this,generation](const auto&,const auto& e){
                if(generation==epoch_&&!e.isEmpty())uncertain_=true;
            });
            return;
        }
        volumeTurn_=true;
        client_->send({{"op","mix_status"},{"after",seq_}},[this,generation](const QJsonObject& r,const QString& e){
            if(generation!=epoch_||stopping_)return;
            if(!e.isEmpty()){
                uncertain_=true;
                if(!workerHealthClock_.isValid())workerHealthClock_.start();
                const bool unresponsive=workerHealth_.failed(workerHealthClock_.elapsed());
                if(unresponsive&&!adopted_&&worker_.state()==QProcess::Running&&worker_.processId()==pid_){
                    // Exact owned process, not a reused PID. Exit callback
                    // is still the only authority to restart playback.
                    if(!killRequested_){killRequested_=true;worker_.kill();}
                    return;
                }
                if(adopted_&&unresponsive){
                    QLockFile lock(folder_+"/motor.lock");lock.setStaleLockTime(0);
                    if(lock.tryLock(0)){
                        lock.unlock();
                        const auto id=current_.toStdString();
                        adopted_=false;workerOwned_=false;active_=false;uncertain_=false;pid_=0;sessionId_.clear();
                        poll_.stop();++epoch_;
                        QPointer<AirMixSession> receiver=auxiliary_;auxiliary_.clear();
                        if(receiver){if(receiver->onFailure)receiver->onFailure("Processo do motor AR terminou");}
                        else if(onWorkerExited)onWorkerExited(id);
                    }
                }
                return;
            }
            if(r.value("ok").toBool()&&r.value("pid").toInteger()==pid_)workerHealth_.healthy();
            uncertain_=false;consume(r);
        });
    }
    QJsonObject batch(const QString& op,const std::vector<catarina::Item>& items,
        const std::vector<catarina::mix::Profile>& rules,
        const std::vector<std::optional<catarina::AudioMarkers>>& marks,
        const std::vector<std::string>& blocks){
        auto r=motorMixBatch(op,items,rules,marks,blocks);
        if(r.isEmpty())return {};
        auto a=r.value("items").toArray();
        for(qsizetype i=0;i<a.size();++i){
            auto o=a[i].toObject();
            const auto& id=items[std::size_t(i)].id;
            const int intro=target()->onVoiceIntroMs?target()->onVoiceIntroMs(id):-1;
            o.insert("introMs",intro);
            if(!auxiliary_&&intro>=0&&backgroundProfile){
                if(const auto p=backgroundProfile(id))
                    o.insert("background",QJsonObject{{"folder",QString::fromStdString(p->bgFolder)},
                        {"db",p->bgDb},{"duck",p->duckDb},{"intro",p->introMs},{"outro",p->outroMs},
                        {"attack",p->attackMs},{"release",p->releaseMs},{"pause",p->pauseMs},
                        {"ducking",p->ducking},{"loop",p->bgLoop}});
            }
            a[i]=o;
        }
        r.insert("items",a);return r;
    }
    bool control(QJsonObject r,QString& why){
        if(!workerOwned_||!active_){why="Motor sem sessão ativa";return false;}
        const auto result=command(r,why);
        if(!confirmed(result,why)){
            if(result.isEmpty())uncertain_=true;
            return false;
        }
        // Leave the event cursor untouched; the next poll delivers events.
        workerHealth_.healthy();statusFields(result);return true;
    }
    void trimToTail(){
        const auto i=std::find_if(items_.begin(),items_.end(),[&](const auto& item){return item.id==tail_.toStdString();});
        if(i==items_.end())return;
        const auto n=std::size_t(i-items_.begin()+1);items_.resize(n);blocks_.resize(n);
    }
public:
    // Only a positively observed worker exit permits automatic recovery.
    // An IPC timeout by itself never authorizes another audio process.
    std::function<void(const std::string&)> onWorkerExited;
    std::function<void(const std::string&,const QString&)> onRigidDue;
    std::function<void(const std::string&,const QString&,const QString&)> onFixedStreamStarted;
    std::function<bool(const std::string&,const QString&,std::vector<catarina::Item>&,const std::vector<std::string>&,bool)> onFixedAudioStarted;
    bool ownsPreparedFlex(const QString& slot)const{
        return !slot.isEmpty()&&flexGuard_.value("slot").toString()==slot&&
            flexGuard_.value("preparedAudio").isObject();
    }
    bool ownsPreparedRigidStream(const QString& slot)const{
        return !slot.isEmpty()&&rigidGuard_.value("slot").toString()==slot&&
            rigidGuard_.value("preparedStream").isObject();
    }
    bool rigidHandoffDue(qint64 now)const{
        return (active_||uncertain_)&&rigidGuard_.value("preparedStream").isObject()&&
            rigidGuard_.value("deadline").toInteger()>0&&now>=rigidGuard_.value("deadline").toInteger();
    }
    bool fixedStateUncertain()const{return uncertain_;}
    explicit RemoteAirMixSession(QObject* parent=nullptr):AirMixSession(parent){
        folder_=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)+"/MotorAR";
        socket_="CatarinaMotorAR-"+QString::fromLatin1(QCryptographicHash::hash(folder_.toUtf8(),QCryptographicHash::Sha256).toHex().left(24));
        exe_=QCoreApplication::applicationDirPath()+"/CatarinaMotor.exe";
        client_=new MotorClient(socket_,this);
        poll_.setInterval(75);
        connect(&poll_,&QTimer::timeout,this,[this]{poll();});
        worker_.onExited=[this]{
            const bool was=active_||uncertain_;
            const auto last=current_.toStdString();
            const bool deliberate=stopping_;
            QPointer<AirMixSession> receiver=auxiliary_;auxiliary_.clear();
            workerOwned_=false;active_=false;paused_=false;uncertain_=false;pid_=0;poll_.stop();
            workerHealthClock_.invalidate();workerHealth_.healthy();killRequested_=false;
            ++epoch_;volume_.reset();
            if(was&&!deliberate){
                // Avoid re-entering PLAY from QProcess::finished while a
                // command or explicit stop is still unwinding.
                const auto generation=epoch_;
                QTimer::singleShot(0,this,[this,last,generation,receiver]{
                    if(epoch_!=generation||stopping_||active_)return;
                    if(receiver){if(receiver->onFailure)receiver->onFailure("Processo do motor AR terminou");}
                    else if(onWorkerExited)onWorkerExited(last);
                    else if(onFailure)onFailure("Processo do motor AR terminou");
                });
            }
        };
    }
    ~RemoteAirMixSession() override{
        onWorkerExited={};onFailure={};worker_.onExited={};poll_.stop();
        if(preserveOnExit_)return;
        stop();stopping_=true;
        if(adopted_){
            if(!active_&&!uncertain_){QString why;command({{"op","mix_release_idle"}},why);}
        }else terminateOwned();
    }
    bool canPreserveForRestart(const std::string& expectedId,QJsonObject& snapshot,QString& why){
#ifndef Q_OS_WIN
        why="Reinício independente disponível no Windows";return false;
#endif
        why.clear();
        if(!workerOwned_||!active_||sessionId_.isEmpty()){
            why="Motor independente sem sessão de reprodução ativa.";return false;
        }
        if(uncertain_||paused_||auxiliary_||stopping_){
            why="Motor pausado, ocupado ou com comunicação incerta.";return false;
        }
        if(expectedId.empty()||route_.isNull()){
            why="Ocorrência ou saída de áudio não confirmada.";return false;
        }
        // Polling may be delayed by the UI. Ask the worker now, using the
        // logical cursor that will actually be recorded in the checkpoint.
        auto r=command({{"op","mix_attach"},{"session",sessionId_},{"current",QString::fromStdString(expectedId)},
                        {"route",QString::fromLatin1(route_.id().toBase64())}},why);
        if(!confirmed(r,why)||!r.value("active").toBool()||r.value("live").toArray().isEmpty()){
            if(why.isEmpty())why="Motor não confirmou uma sessão recuperável.";
            return false;
        }
        if(r.value("current").toString()!=QString::fromStdString(expectedId)){
            why="A faixa mudou durante a verificação; aguarde a sincronização.";return false;
        }
        const bool waiting=r.value("waitingFixed").toBool(),stream=r.value("stream").toBool();
        const auto next=r.value("nextCueMs").isDouble()?std::optional<std::int64_t>(r.value("nextCueMs").toInteger()):std::nullopt;
        if(!waiting&&!catarina::recovery::interfaceRestartWindow(stream?r.value("streamConnected").toBool():r.value("audible").toBool(),
                r.value("position").toInteger(),r.value("duration").toInteger(),stream?std::nullopt:next)){
            why="A reprodução ainda não está confirmada ou restam menos de 45 segundos seguros.";return false;
        }
        snapshot=r;statusFields(r);workerHealth_.healthy();return true;
    }
    QJsonObject restartOperatorGrant(const QString& name,QString& why){
        if(!workerOwned_||!active_||uncertain_||name.isEmpty())return {};
        const auto r=command({{"op","mix_restart_grant"},{"operator",name}},why);
        return confirmed(r,why)?r:QJsonObject{};
    }
    QString consumeRestartOperator(const QString& session,const QString& grant){
        if(session.isEmpty()||grant.isEmpty())return {};
        QString why;
        const auto r=command({{"op","mix_restart_consume"},{"session",session},{"grant",grant}},why);
        return r.value("ok").toBool()?r.value("operator").toString():QString{};
    }
    QJsonObject freshArVu()const{
        return active_&&!uncertain_&&statusAge_.isValid()&&statusAge_.elapsed()<=350?arVu_:QJsonObject{};
    }
    void preserveForInterfaceRestart(){preserveOnExit_=true;poll_.stop();stopping_=true;}
    bool readyForPlayback(QString& why){
        if(auxiliary_&&(active_||uncertain_)){why="Hora Certa ainda controla a saída AR";return false;}
        return ensure(why);
    }
    std::function<std::optional<catarina::radio::Program>(const std::string&)> backgroundProfile;
    bool auxiliaryActive(const AirMixSession* p)const{return auxiliary_==p&&(active_||uncertain_);}
    bool startAuxiliary(AirMixSession* p,const std::vector<catarina::Item>& items,
        const std::vector<catarina::mix::Profile>& rules,const QAudioDevice& route,double volume,
        const std::vector<std::optional<catarina::AudioMarkers>>& marks,
        const std::vector<std::string>& blocks,QString& why){
        if(!p||auxiliary_||active_||uncertain_){why="Motor AR ocupado";return false;}
        auxiliary_=p;
        const bool ok=start(items,rules,route,volume,marks,blocks,why);
        if(!ok&&!uncertain_)auxiliary_.clear();
        return ok;
    }
    void stopAuxiliary(AirMixSession* p){if(auxiliary_==p)stop();}
    bool engineActive()const{return active_||uncertain_;}

    std::function<bool(const QString&,std::vector<catarina::Item>&,const std::vector<std::string>&,bool)> onStreamResumed;
    std::function<bool(const std::string&,const QString&)> onClockStarted;
    bool clockMode()const{return clockMode_;}
    std::string preparedLastId()const{return items_.empty()?current_.toStdString():items_.back().id;}
    bool syncClockPlan(const QJsonObject& plan,QString& why){
        if(!active_||uncertain_||auxiliary_||streamMode_||waitingFixed_||clockMode_)return false;
        const QJsonObject r{{"op","mix_clock_plan"},{"plan",plan}};
        if(r==clockRequest_)return true;
        if(!control(r,why))return false;
        clockRequest_=r;return true;
    }
    bool syncClockNext(const QString& id,const QJsonObject& next,QString& why){
        if(!active_||uncertain_||!clockMode_)return false;
        const QJsonObject r{{"op","mix_clock_next"},{"id",id},{"next",next}};
        if(r==clockRequest_)return true;
        if(!control(r,why))return false;
        clockRequest_=r;return true;
    }
    std::function<void()> onFixedStreamWaiting;
    std::function<void()> onStreamConnected;
    std::function<void(const QString&)> onStreamFailed;
    bool streamMode()const{return streamMode_;}
    bool waitingForFixed()const{return waitingFixed_;}
    bool ownsFixedFade()const{return !rigidGuard_.value("slot").toString().isEmpty()||!flexGuard_.value("slot").toString().isEmpty();}
    bool streamConnected()const{return streamConnected_;}
    QString streamMeters()const{return streamMeters_;}
    bool syncStreamNext(const QString& id,const QJsonObject& plan,QString& why){
        if(!active_||!streamMode_||uncertain_||id.isEmpty())return false;
        const QJsonObject r{{"op","mix_stream_next"},{"id",id},{"next",plan}};
        if(r==streamNextRequest_)return true;
        if(!control(r,why))return false;
        streamNextRequest_=r;return true;
    }
    bool startStream(const std::string& id,const QUrl& url,const QAudioDevice& route,qint64 start,qint64 end,double volume,QString& why,
                     const QJsonObject& plan={}){
        if(active_||uncertain_||!ensure(why))return false;
        route_=route;items_.clear();blocks_.clear();lastAudibleId_.clear();statusAge_.invalidate();rigidGuard_={};flexGuard_={};
        const auto result=command({{"op","mix_stream_start"},{"id",QString::fromStdString(id)},{"url",url.toString(QUrl::FullyEncoded)},
            {"date",QDate::currentDate().toString(Qt::ISODate)},{"route",QString::fromLatin1(route.id().toBase64())},
            {"start",start},{"end",end},{"volume",std::clamp(volume,0.,1.)},{"next",plan}},why);
        if(!confirmed(result,why)){terminateOwned();return false;}
        streamNextRequest_={};streamMode_=true;active_=true;paused_=false;uncertain_=false;workerHealth_.healthy();statusFields(result);poll_.start();return true;
    }
    std::function<void(const std::string&,const QString&)> onFlexLimit;
    bool syncFlexGuard(const QString& slot,const QString& block,qint64 nominal,int wait,double base,QString& why,
                       const QJsonObject& preparedAudio={}){
        if(!active_||uncertain_)return false;
        QJsonObject r{{"op","mix_flex_guard"}};
        if(slot.isEmpty()||preparedAudio.isEmpty()||auxiliary_)r.insert("clear",true);
        else {r.insert("slot",slot);r.insert("block",block);r.insert("nominal",nominal);
            r.insert("waitSeconds",wait);r.insert("baseVolume",std::clamp(base,0.,1.));
            if(!auxiliary_&&!preparedAudio.isEmpty())r.insert("preparedAudio",preparedAudio);}
        if(r==flexGuard_)return true;
        if(!control(r,why))return false;
        flexGuard_=r;return true;
    }
    bool syncRigidGuard(const QString& slot,const QString& block,qint64 deadline,double base,QString& why,
                        const QJsonObject& preparedStream={}){
        if(!active_||uncertain_)return false;
        QJsonObject r{{"op","mix_rigid_guard"}};
        if(slot.isEmpty()||preparedStream.isEmpty()||auxiliary_)r.insert("clear",true);
        else {r.insert("slot",slot);r.insert("block",block);
            r.insert("deadline",deadline);r.insert("baseVolume",std::clamp(base,0.,1.));
            if(!auxiliary_&&!preparedStream.isEmpty())r.insert("preparedStream",preparedStream);}
        if(r==rigidGuard_)return true;
        if(!control(r,why))return false;
        rigidGuard_=r;return true;
    }
    QString recoverySession() const{return active_&&!uncertain_?sessionId_:QString();}
    QJsonObject inspectSurvivingSession(const QString& token,const QString& expectedCurrent,
                                        const QByteArray& route,QString& why){
        if(active_||workerOwned_||token.isEmpty()||route.isEmpty())return {};
        return command({{"op","mix_attach"},{"session",token},{"current",expectedCurrent},
                        {"route",QString::fromLatin1(route.toBase64())}},why);
    }
    bool attachSurvivingSession(const QJsonObject& snapshot,const QAudioDevice& route,
          const std::vector<catarina::Item>& items,const std::vector<std::string>& blocks,QString& why){
        if(active_||workerOwned_||route.isNull()||items.empty()||items.size()!=blocks.size()||
           !snapshot.value("ok").toBool()||!snapshot.value("active").toBool()||
           snapshot.value("paused").toBool()||snapshot.value("pid").toInteger()<=0||
           snapshot.value("session").toString().isEmpty()){
            why="Sessão de AR não reconciliada";return false;
        }
        adopted_=true;workerOwned_=true;active_=true;uncertain_=false;
        pid_=snapshot.value("pid").toInteger();seq_=snapshot.value("seq").toInteger();
        route_=route;items_=items;blocks_=blocks;statusFields(snapshot);
        streamMode_=snapshot.value("stream").toBool();streamNextRequest_={};
        clockMode_=snapshot.value("clock").toBool();clockRequest_={};
        lastAudibleId_=(streamMode_||waitingFixed_||clockMode_)?QString():current_;workerHealthClock_.start();workerHealth_.healthy();poll_.start();
        return true;
    }
    bool hasFreshAudiblePoint(const std::string& id)const{
        return statusAge_.isValid()&&statusAge_.elapsed()<=3000&&
            current_==QString::fromStdString(id)&&lastAudibleId_==current_;
    }
    bool start(const std::vector<catarina::Item>& items,
        const std::vector<catarina::mix::Profile>& rules,const QAudioDevice& route,double volume,
        const std::vector<std::optional<catarina::AudioMarkers>>& marks,
        const std::vector<std::string>& blocks,QString& why,
        qint64 recoveryOffsetMs=0,qint64 expectedUsefulDurationMs=0) override{
        why.clear();
        if(active_||uncertain_||route.isNull()){why="Motor ocupado, incerto ou sem saída AR";return false;}
        if(!ensure(why))return false;
        auto r=batch("mix_start",items,rules,marks,blocks);
        if(r.isEmpty()){why="Lote operacional inválido";return false;}
        r.insert("route",QString::fromLatin1(route.id().toBase64()));r.insert("volume",volume);
        r.insert("reserve",!auxiliary_);
        if(recoveryOffsetMs>0){
            r.insert("recoveryOffsetMs",recoveryOffsetMs);
            r.insert("recoveryDurationMs",expectedUsefulDurationMs);
        }
        clockMode_=false;clockRequest_={};streamMode_=false;streamConnected_=false;streamMeters_.clear();
        route_=route;items_=items;blocks_=blocks;lastAudibleId_.clear();statusAge_.invalidate();rigidGuard_={};flexGuard_={};
        const auto result=command(r,why);
        if(!confirmed(result,why)){
            // A timed-out start may already be audible. Kill the owned child,
            // never fall back to a second local decoder.
            terminateOwned();return false;
        }
        active_=true;paused_=false;uncertain_=false;workerHealth_.healthy();statusFields(result);
        // Host may have started the first cue during the RPC. Deliver events
        // via poll, after startMixOnPlay has finished its cursor protection.
        poll_.start();return true;
    }
    bool append(const std::vector<catarina::Item>& items,const std::vector<catarina::mix::Profile>& rules,
        const std::vector<std::optional<catarina::AudioMarkers>>& marks,const std::vector<std::string>& blocks,
        QString& why,bool manual=false) override{
        if(uncertain_){why="Estado remoto incerto";return false;}
        auto r=batch("mix_append",items,rules,marks,blocks);
        if(r.isEmpty()){why="Lote inválido";return false;}
        r.insert("tail",tail_);r.insert("manualAfterLoop",manual);
        trimToTail(); // explicit append replaces any still-unopened reserve
        std::vector<std::string> ids;
        const auto current=std::find_if(items_.begin(),items_.end(),[&](const auto& i){return i.id==current_.toStdString();});
        if(current==items_.end()){why="Cursor remoto não confirmado";return false;}
        for(auto i=current;i!=items_.end();++i)ids.push_back(i->id);
        for(const auto& i:items)ids.push_back(i.id);
        if(onQueueExtended&&!onQueueExtended(ids)){why="Ordem futura alterada";return false;}
        if(!control(r,why))return false;
        items_.insert(items_.end(),items.begin(),items.end());blocks_.insert(blocks_.end(),blocks.begin(),blocks.end());return true;
    }
    bool manualNext(int fade,QString& why) override{return control({{"op","mix_next"},{"fadeMs",fade}},why);}
    bool manualFadeToBarrier(int fade,QString& why) override{return control({{"op","mix_fade"},{"fadeMs",fade}},why);}
    bool refreshFuture(QString& why) override{
        if(clockMode_){clockRequest_={};return syncClockNext(current_,{},why);}
        if(streamMode_||waitingFixed_)return true; // no prepared file decks
        clockRequest_={};
        if(!control({{"op","mix_refresh"}},why))return false;
        trimToTail();return true;
    }
    bool checkProcessedFuture() override{
        if(!active_||streamMode_||waitingFixed_||clockMode_)return true;
        if(!workerOwned_||uncertain_)return false;
        QString why;
        const auto r=command({{"op","mix_check_processed"}},why);
        if(!confirmed(r,why))return false;
        statusFields(r);
        if(r.value("reserveTail").toString().isEmpty())trimToTail();
        return r.value("processed").toBool();
    }
    bool preparedFutureMatches(const catarina::Timeline& timeline)const override{
        if(streamMode_||clockMode_)return true;
        const auto i=std::find_if(items_.begin(),items_.end(),[&](const auto& v){return v.id==current_.toStdString();});
        if(i==items_.end())return false;
        const auto offset=std::size_t(i-items_.begin());
        return catarina::mix::preparedFutureMatches(timeline,
            std::vector<catarina::Item>(i,items_.end()),
            std::vector<std::string>(blocks_.begin()+offset,blocks_.end()));
    }
    void stop() override{
        if(stopping_)return;
        stopping_=true;++epoch_;volume_.reset();rigidGuard_={};flexGuard_={};streamNextRequest_={};clockRequest_={};clockMode_=false;
        if(workerOwned_&&(adopted_||worker_.state()==QProcess::Running)){
            QString why;const auto r=command({{"op","mix_stop"}},why);
            if(!confirmed(r,why)||r.value("active").toBool())terminateOwned();
            else {seq_=r.value("seq").toInteger();uncertain_=false;active_=false;}
        }
        if(uncertain_&&(adopted_||worker_.state()!=QProcess::NotRunning)){stopping_=false;return;}
        auxiliary_.clear();active_=false;paused_=false;uncertain_=false;streamMode_=false;streamConnected_=false;waitingFixed_=false;streamMeters_.clear();items_.clear();blocks_.clear();
        current_.clear();tail_.clear();file_.clear();lastAudibleId_.clear();statusAge_.invalidate();position_=0;duration_=0;next_.reset();stopping_=false;
    }
    void pause() override{QString why;if(!control({{"op","mix_pause"}},why))failRemote(why);}
    void resume() override{QString why;if(!control({{"op","mix_resume"}},why))failRemote(why);}
    void setMasterVolume(double v) override{if(active_)volume_=std::clamp(v,0.,1.);}
    void setOutputDevice(const QAudioDevice& d) override{
        if(active_&&(d.isNull()||d.id()!=route_.id()))failRemote("Saída AR alterada durante execução remota");
    }
    bool active()const override{return !auxiliary_&&(active_||uncertain_);}
    bool paused()const override{return paused_;}
    bool lastQueuedIsLoopTrack()const override{return tailLoop_;}
    bool loopingTrack()const override{return looping_;}
    std::string lastQueuedId()const override{return tail_.toStdString();}
    std::string currentCueItemId()const override{return current_.toStdString();}
    QString currentPlaybackFile()const override{return file_;}
    qint64 currentPosition()const override{return position_;}
    qint64 currentDuration()const override{return duration_;}
    qint64 currentRemaining()const override{return std::max<qint64>(0,duration_-position_);}
    std::optional<qint64> millisecondsToNextCue()const override{return next_;}
    bool seekCurrentMusic(const std::string& id,int permille,QString& why) override{
        return control({{"op","mix_seek"},{"id",QString::fromStdString(id)},{"permille",permille}},why);
    }
};

 // A logical Hour-Certa controller over the SAME AR worker, never another
 // decoder process or socket. Its callbacks and synthetic clip IDs remain
 // separate from the ordinary playlist cursor.
class RemoteHourMixSession final : public AirMixSession {
    QPointer<RemoteAirMixSession> owner_;
public:
    RemoteHourMixSession(RemoteAirMixSession* owner,QObject* parent):AirMixSession(parent),owner_(owner){}
    bool start(const std::vector<catarina::Item>& i,const std::vector<catarina::mix::Profile>& p,
        const QAudioDevice& d,double v,const std::vector<std::optional<catarina::AudioMarkers>>& m,
        const std::vector<std::string>& b,QString& why,qint64=0,qint64=0)override{
        if(!owner_){why="Motor AR indisponível";return false;}
        return owner_->startAuxiliary(this,i,p,d,v,m,b,why);
    }
    bool active()const override{return owner_&&owner_->auxiliaryActive(this);}
    bool paused()const override{return active()&&owner_->paused();}
    void stop()override{if(owner_)owner_->stopAuxiliary(this);}
    void pause()override{if(active())owner_->pause();}
    void resume()override{if(active())owner_->resume();}
    void setMasterVolume(double v)override{if(active())owner_->setMasterVolume(v);}
    void setOutputDevice(const QAudioDevice& d)override{if(active())owner_->setOutputDevice(d);}
    std::string currentCueItemId()const override{return active()?owner_->currentCueItemId():std::string{};}
    QString currentPlaybackFile()const override{return active()?owner_->currentPlaybackFile():QString();}
    qint64 currentPosition()const override{return active()?owner_->currentPosition():0;}
    qint64 currentDuration()const override{return active()?owner_->currentDuration():0;}
    qint64 currentRemaining()const override{return active()?owner_->currentRemaining():0;}
    std::optional<qint64> millisecondsToNextCue()const override{return active()?owner_->millisecondsToNextCue():std::nullopt;}
};
