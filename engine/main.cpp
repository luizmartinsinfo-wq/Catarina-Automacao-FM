// 1.0.17: independent experimental on-air process. Not yet wired to MainWindow.
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QDate>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLockFile>
#include <QSaveFile>
#include <QTimer>
#include <QProcess>
#include <QElapsedTimer>
#include <QSet>
#include <utility>
#include <memory>
#include <QUrl>
#include <QAudioDevice>
#include <QAudioOutput>
#include <QMediaDevices>
#include <QMediaPlayer>
#include <cstdio>
#include "mix_host.hpp"

class Motor final : public QObject {
    QLocalServer server;
    MotorMixHost mixHost;
    QTimer pulse;
    QString statePath, name;
    QJsonArray queue;
    int index=-1;
    qint64 savedPosition=0, pendingSeek=0;
    QString intent="stop", date, lastError;
    QByteArray route;
    QMediaPlayer* player=nullptr;
    QAudioOutput* output=nullptr;
    bool waitingForSeek=false, storageOk=true;
    int failedAtCurrent=0;
    quint64 generation=0;
    QJsonObject current() const {
        return index>=0 && index<queue.size()?queue.at(index).toObject():QJsonObject{};
    }
    static QString today(){return QDate::currentDate().toString(Qt::ISODate);}
    qint64 position() const {
        if(waitingForSeek)return pendingSeek;
        return player?player->position():savedPosition;
    }
    bool persist(){
        QSaveFile f(statePath);
        f.setDirectWriteFallback(false);
        const QJsonObject s{{"version",1},{"date",date},{"queue",queue},{"index",index},
            {"intent",intent},{"position",double(position())},{"route",QString::fromLatin1(route.toBase64())},
            {"recoveryAttempts",failedAtCurrent}};
        const auto data=QJsonDocument(s).toJson(QJsonDocument::Compact);
        storageOk=f.open(QIODevice::WriteOnly)&&f.write(data)==data.size()&&f.commit();
        if(!storageOk)lastError="checkpoint write failed";
        return storageOk;
    }
    void dispose(){
        ++generation;
        if(player){auto* p=player;player=nullptr;p->disconnect(this);p->stop();p->deleteLater();}
        if(output){output->deleteLater();output=nullptr;}
        waitingForSeek=false;
    }
    QAudioDevice device() const {
        for(const auto& d:QMediaDevices::audioOutputs())if(d.id()==route)return d;
        return {};
    }
    void finish(){
        dispose();
        intent="stop";savedPosition=0;persist();
    }
    void advance(){
        dispose();savedPosition=0;pendingSeek=0;failedAtCurrent=0;
        if(intent!="play" || ++index>=queue.size()){finish();return;}
        if(!persist()){finish();return;}
        start(0);
    }
    void failed(const QString& why){
        lastError=why;
        const auto g=generation;
        QTimer::singleShot(0,this,[this,g]{if(g==generation&&intent=="play")advance();});
    }
    void start(qint64 offset){
        dispose();
        savedPosition=qMax<qint64>(0,offset);pendingSeek=savedPosition;
        if(intent!="play"||current().isEmpty()||date!=today()){finish();return;}
        const auto dev=device();
        if(dev.isNull()){lastError="configured output unavailable";finish();return;}
        const auto url=QUrl::fromLocalFile(current().value("path").toString());
        if(!QFileInfo(url.toLocalFile()).isFile()){failed("audio missing");return;}
        output=new QAudioOutput(dev,this);
        player=new QMediaPlayer(this);
        auto* p=player;const auto g=generation;
        p->setAudioOutput(output);
        waitingForSeek=pendingSeek>0;
        connect(p,&QMediaPlayer::mediaStatusChanged,this,[this,p,g](QMediaPlayer::MediaStatus status){
            if(g!=generation||p!=player)return;
            if(status==QMediaPlayer::EndOfMedia){
                QTimer::singleShot(0,this,[this,g]{if(g==generation&&intent=="play")advance();});
            }else if(status==QMediaPlayer::InvalidMedia){failed(p->errorString());}
            else if(waitingForSeek&&(status==QMediaPlayer::LoadedMedia||status==QMediaPlayer::BufferedMedia)){
                if(!p->isSeekable()){failed("resume position unavailable");return;}
                p->setPosition(qMin(pendingSeek,qMax<qint64>(0,p->duration()-1)));
                waitingForSeek=false;
                if(intent=="play")p->play();
            }
        });
        connect(p,&QMediaPlayer::errorOccurred,this,[this,p,g](QMediaPlayer::Error e,const QString& why){
            if(g==generation&&p==player&&e!=QMediaPlayer::NoError)failed(why);
        });
        p->setSource(url);
        if(!waitingForSeek)p->play();
        // A decoder that never loads must not block the entire queue.
        QTimer::singleShot(12000,this,[this,p,g]{
            if(g==generation&&p==player&&intent=="play"&&
                p->playbackState()!=QMediaPlayer::PlayingState)failed("decoder start timeout");
        });
    }
    static bool validQueue(const QJsonArray& a){
        if(a.isEmpty()||a.size()>10000)return false;
        QSet<QString> ids;
        for(const auto& v:a){
            const auto o=v.toObject();const auto id=o.value("id").toString(),path=o.value("path").toString();
            if(id.isEmpty()||id.size()>512||ids.contains(id)||!QDir::isAbsolutePath(path)||path.size()>32768)return false;
            ids.insert(id);
        }
        return true;
    }
    QJsonObject status() const {
        return {{"ok",true},{"intent",intent},{"current",current().value("id")},
            {"position",double(position())},{"index",index},{"date",date},{"storageOk",storageOk},
            {"playing",player&&player->playbackState()==QMediaPlayer::PlayingState},
            {"pid",double(QCoreApplication::applicationPid())},{"error",lastError}};
    }
    static QJsonObject reject(const QString& why){return {{"ok",false},{"error",why}};}
    QJsonObject request(const QJsonObject& r){
        const auto op=r.value("op").toString();
        if(op.startsWith("mix_"))return mixHost.request(r,intent=="stop"&&!player);
        if(op=="status")return status();
        if(mixHost.active()&&op!="stop"&&op!="devices")return reject("operational mix owns audio; use mix commands");
        if(op=="devices"){
            QJsonArray a;for(const auto& d:QMediaDevices::audioOutputs())
                a.append(QJsonObject{{"id",QString::fromLatin1(d.id().toBase64())},{"name",d.description()}});
            return {{"ok",true},{"devices",a}};
        }
        if(op=="load"){
            if(intent!="stop")return reject("load requires stopped engine");
            const auto a=r.value("queue").toArray();
            const auto d=r.value("date").toString();
            const auto dev=QByteArray::fromBase64(r.value("route").toString().toLatin1());
            if(!validQueue(a)||d!=today()||dev.isEmpty())return reject("invalid date, queue or output");
            const auto oldRoute=route;route=dev;
            if(device().isNull()){route=oldRoute;return reject("output not available");}
            queue=a;date=d;index=0;savedPosition=0;failedAtCurrent=0;
            if(!persist())return reject(lastError);
        }else if(op=="replace_future"){
            if(index<0||current().value("id")!=r.value("current")||date!=today())return reject("stale current item");
            QJsonArray a;for(int i=0;i<=index&&i<queue.size();++i)a.append(queue.at(i));
            for(const auto& v:r.value("future").toArray())a.append(v);
            if(!validQueue(a))return reject("duplicate or invalid future item");
            const auto old=queue;queue=a;
            if(!persist()){queue=old;return reject(lastError);}
        }else if(op=="play"){
            if(intent=="play")return status();
            if(current().isEmpty()||date!=today()||device().isNull())return reject("no valid current item or output");
            const auto previous=intent;intent="play";
            if(!persist()){intent=previous;return reject(lastError);}
            if(player&&!waitingForSeek)player->play();else start(savedPosition);
        }else if(op=="pause"){
            savedPosition=position();intent="pause";
            if(!persist()){dispose();return reject(lastError);}
            if(player)player->pause();
        }else if(op=="stop"){
            // Persist deliberate stop before touching a possibly faulty backend.
            intent="stop";savedPosition=position();
            const bool ok=persist();mixHost.stop();dispose();savedPosition=0;
            if(!ok||!persist())return reject(lastError);
        }else if(op=="next"){
            if(intent!="play")return reject("not playing");
            advance();
        }else return reject("unknown op");
        return status();
    }
public:
    Motor(QString socketName,QString state,QObject* parent=nullptr):QObject(parent),statePath(std::move(state)),name(std::move(socketName)){
        QFile f(statePath);
        if(f.open(QIODevice::ReadOnly)&&f.size()<16*1024*1024){
            auto s=QJsonDocument::fromJson(f.readAll()).object();
            auto a=s.value("queue").toArray();
            if(s.value("version").toInt()==1&&s.value("date").toString()==today()&&validQueue(a)){
                queue=a;date=today();index=s.value("index").toInt(-1);
                if(index<0||index>=queue.size())index=-1;
                savedPosition=qMax<qint64>(0,qint64(s.value("position").toDouble()));
                route=QByteArray::fromBase64(s.value("route").toString().toLatin1());
                intent=s.value("intent").toString("stop");
                if(intent!="play"&&intent!="pause")intent="stop";
                failedAtCurrent=qMax(0,s.value("recoveryAttempts").toInt());
            }
        }
        pulse.setInterval(500);
        connect(&pulse,&QTimer::timeout,this,[this]{if(intent=="play")persist();});
    }
    bool listen(bool recover){
        server.setSocketOptions(QLocalServer::UserAccessOption);
        QLocalServer::removeServer(name); // caller holds the exclusive process lock
        if(!server.listen(name))return false;
        connect(&server,&QLocalServer::newConnection,this,[this]{
            while(auto* s=server.nextPendingConnection()){
                s->setReadBufferSize(4*1024*1024);
                const auto handle=[this,s]{
                    if(!s->canReadLine()){
                        if(s->bytesAvailable()>=4*1024*1024)s->abort();
                        return;
                    }
                    const auto r=QJsonDocument::fromJson(s->readLine()).object();
                    const auto a=QJsonDocument(request(r)).toJson(QJsonDocument::Compact)+"\n";
                    s->write(a);s->disconnectFromServer();
                };
                connect(s,&QLocalSocket::readyRead,this,handle);
                connect(s,&QLocalSocket::disconnected,s,&QObject::deleteLater);
                QTimer::singleShot(5000,s,[s]{if(s->state()!=QLocalSocket::UnconnectedState)s->abort();});
                handle();
            }
        });
        if(recover&&intent=="play"&&!current().isEmpty()){
            // One retry at the saved position; repeated failure skips that item.
            if(failedAtCurrent>=1){++index;savedPosition=0;failedAtCurrent=0;}
            else ++failedAtCurrent;
            if(current().isEmpty()||!persist())finish();
            else QTimer::singleShot(0,this,[this]{start(savedPosition);});
        }else if(intent=="play"){intent="stop";persist();}
        pulse.start();return true;
    }
};

// Independent supervisor: never owns audio, never edits the playback queue.
// A dead or unresponsive worker is replaced only after its process has exited.
static int superviseMotor(QCoreApplication& app,const QString& name,const QString& folder,bool recoverFirst){
    QLockFile lock(QDir(folder).filePath("motor-supervisor.lock"));
    lock.setStaleLockTime(0);
    if(!lock.tryLock(0))return 8;
    QProcess child;
    QTimer monitor;
    QElapsedTimer sinceHealthy, sinceLaunch, burst;
    int failures=0;
    bool first=true, ending=false;
    auto launch=[&]{
        if(ending||child.state()!=QProcess::NotRunning)return;
        QStringList args{"--serve",name,folder};
        if(!first||recoverFirst)args<<"--recover";
        first=false;
        sinceHealthy.start();sinceLaunch.start();
        child.setProgram(app.applicationFilePath());
        child.setArguments(args);
        child.setProcessChannelMode(QProcess::ForwardedChannels);
        child.start();
    };
    auto quitWith=[&](int code){
        ending=true;monitor.stop();app.exit(code);
    };
    QObject::connect(&child,&QProcess::errorOccurred,&app,[&](QProcess::ProcessError e){
        if(e==QProcess::FailedToStart){
            std::fprintf(stderr,"motor supervisor: child could not start\n");
            quitWith(10);
        }
    });
    QObject::connect(&child,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),&app,
        [&](int code,QProcess::ExitStatus status){
            if(ending)return;
            // A different process owns the motor lock or pipe. Do not fight it.
            if(status==QProcess::NormalExit&&(code==8||code==9)){quitWith(code);return;}
            if(!burst.isValid()||burst.elapsed()>60000){burst.start();failures=0;}
            if(++failures>5){
                std::fprintf(stderr,"motor supervisor: restart budget exhausted\n");
                quitWith(11);return;
            }
            std::fprintf(stderr,"motor supervisor: worker exited; restarting (%d)\n",failures);
            QTimer::singleShot(1000,&app,launch);
        });
    monitor.setInterval(1000);
    QObject::connect(&monitor,&QTimer::timeout,&app,[&]{
        if(ending||child.state()!=QProcess::Running)return;
        if(sinceLaunch.elapsed()>15000&&sinceHealthy.elapsed()>8000){
            std::fprintf(stderr,"motor supervisor: worker heartbeat lost\n");
            child.kill(); // restart only from finished(), never overlap audio processes
            return;
        }
        const auto pid=child.processId();
        auto* probe=new QLocalSocket(&monitor);
        auto reply=std::make_shared<QByteArray>();
        QObject::connect(probe,&QLocalSocket::connected,probe,[probe]{
            probe->write("{\"op\":\"status\"}\n");
        });
        QObject::connect(probe,&QLocalSocket::readyRead,probe,[&,probe,reply,pid]{
            *reply+=probe->readAll();
            if(reply->size()>65536){probe->abort();probe->deleteLater();return;}
            const auto nl=reply->indexOf('\n');
            if(nl<0)return;
            const auto r=QJsonDocument::fromJson(reply->left(nl)).object();
            if(child.state()==QProcess::Running&&child.processId()==pid&&r.value("ok").toBool()&&
               qint64(r.value("pid").toDouble())==pid)sinceHealthy.restart();
            probe->deleteLater();
        });
        QTimer::singleShot(900,probe,[probe]{probe->abort();probe->deleteLater();});
        probe->connectToServer(name);
    });
    QObject::connect(&app,&QCoreApplication::aboutToQuit,&app,[&]{
        ending=true;monitor.stop();
        if(child.state()!=QProcess::NotRunning){child.kill();child.waitForFinished(3000);}
    });
    QTimer::singleShot(0,&app,launch);monitor.start();
    return app.exec();
}

int main(int argc,char** argv){
    QCoreApplication app(argc,argv);
    const auto a=app.arguments();
    if(a.size()<3)return 2;
    const auto name=a.at(2);
    if(a.at(1)=="--request"&&a.size()==4){
        // Windows named-pipe I/O is asynchronous. Drive the event loop instead
        // of requiring waitForBytesWritten to succeed even when the peer has
        // already received the request and closed after sending its reply.
        QLocalSocket socket;
        QTimer deadline;
        deadline.setSingleShot(true);
        QByteArray reply;
        const QByteArray payload=a.at(3).toUtf8()+"\n";
        int result=5;
        bool completed=false;
        auto consume=[&]{
            if(completed)return;
            reply+=socket.readAll();
            if(reply.size()>4*1024*1024){
                result=5;app.quit();return;
            }
            const auto newline=reply.indexOf('\n');
            if(newline<0)return;
            completed=true;
            reply.truncate(newline+1);
            QJsonParseError parse;
            const auto doc=QJsonDocument::fromJson(reply,&parse);
            if(parse.error!=QJsonParseError::NoError||!doc.isObject()){
                result=5;app.quit();return;
            }
            std::fputs(reply.constData(),stdout);
            result=doc.object().value("ok").toBool()?0:6;
            app.quit();
        };
        QObject::connect(&socket,&QLocalSocket::connected,&app,[&]{
            if(socket.write(payload)!=payload.size()){
                result=4;app.quit();
            }
        });
        QObject::connect(&socket,&QLocalSocket::readyRead,&app,consume);
        QObject::connect(&socket,&QLocalSocket::disconnected,&app,[&]{
            consume();
            if(result==5)std::fprintf(stderr,"IPC disconnected without a complete reply\n");
            app.quit();
        });
        QObject::connect(&socket,&QLocalSocket::errorOccurred,&app,[&](QLocalSocket::LocalSocketError error){
            if(completed)return;
            if(error==QLocalSocket::PeerClosedError){consume();return;}
            std::fprintf(stderr,"IPC error: %s\n",socket.errorString().toUtf8().constData());
            result=3;app.quit();
        });
        QObject::connect(&deadline,&QTimer::timeout,&app,[&]{
            std::fprintf(stderr,"IPC request timed out\n");
            app.quit();
        });
        QTimer::singleShot(0,&app,[&]{deadline.start(8000);socket.connectToServer(name);});
        app.exec();
        return result;
    }
    if((a.at(1)!="--serve"&&a.at(1)!="--supervise")||a.size()<4)return 2;
    const auto folder=QDir(a.at(3)).absolutePath();
    if(!QDir().mkpath(folder))return 7;
    if(a.at(1)=="--supervise")return superviseMotor(app,name,folder,a.contains("--recover"));
    // Fixed folder and socket name are supplied by the future launcher.
    QLockFile lock(QDir(folder).filePath("motor.lock"));lock.setStaleLockTime(0);
    if(!lock.tryLock(0))return 8;
    // Read the same per-file mix and processing settings as the operational UI.
    QCoreApplication::setOrganizationName("Radio Catarina FM");
    QCoreApplication::setApplicationName("Catarina Automacao FM Qt R21Z18F TTS UNIFICADO");
    QCoreApplication::setApplicationVersion("1.0.17");
    Motor m(name,QDir(folder).filePath("motor.json"));
    if(!m.listen(a.contains("--recover")))return 9;
    return app.exec();
}
