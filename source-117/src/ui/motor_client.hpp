#pragma once
// Nonblocking local transport for the operational UI. A timeout is ambiguous:
// never retry a mutating command automatically or start a local fallback.
#include <QObject>
#include <QLocalSocket>
#include <QTimer>
#include <QJsonObject>
#include <QJsonDocument>
#include <QQueue>
#include <QPointer>
#include <functional>
#include <memory>
#include <utility>

class MotorClient final : public QObject {
public:
    using Reply=std::function<void(const QJsonObject&,const QString&)>;
    explicit MotorClient(QString name,QObject* parent=nullptr):QObject(parent),name_(std::move(name)){}
    bool busy() const{return active_||!queue_.isEmpty();}
    bool send(const QJsonObject& request,Reply callback){
        if(queue_.size()>=32)return false;
        const auto bytes=QJsonDocument(request).toJson(QJsonDocument::Compact)+"\n";
        if(bytes.size()>4*1024*1024-1)return false;
        queue_.enqueue({bytes,std::move(callback)});
        if(!active_)QTimer::singleShot(0,this,[this]{pump();});
        return true;
    }
private:
    struct Job {QByteArray bytes;Reply reply;};
    struct Exchange {QByteArray bytes;bool done=false;Job job;};
    QString name_;
    QQueue<Job> queue_;
    bool active_=false;
    void pump(){
        if(active_||queue_.isEmpty())return;
        active_=true;
        auto state=std::make_shared<Exchange>();state->job=queue_.dequeue();
        auto* socket=new QLocalSocket(this);
        const auto finish=[this,socket,state](QJsonObject reply,QString error){
            if(state->done)return;
            state->done=true;
            socket->abort();socket->deleteLater();
            // The callback may queue another command or delete the UI.
            active_=false;
            QPointer<MotorClient> guard(this);
            auto callback=std::move(state->job.reply);
            if(callback)callback(reply,error);
            if(guard)QTimer::singleShot(0,guard.data(),[guard]{if(guard)guard->pump();});
        };
        const auto consume=[socket,state,finish]{
            if(state->done)return;
            state->bytes+=socket->readAll();
            if(state->bytes.size()>4*1024*1024){finish({},"Resposta excede limite IPC");return;}
            const auto nl=state->bytes.indexOf('\n');
            if(nl<0)return;
            QJsonParseError parse;
            const auto doc=QJsonDocument::fromJson(state->bytes.left(nl),&parse);
            if(parse.error!=QJsonParseError::NoError||!doc.isObject()||!doc.object().value("ok").isBool()){
                finish({},"Resposta IPC inválida");return;
            }
            finish(doc.object(),{});
        };
        connect(socket,&QLocalSocket::connected,socket,[socket,state,finish]{
            if(socket->write(state->job.bytes)!=state->job.bytes.size())
                finish({},"Envio IPC incompleto; estado remoto incerto");
        });
        connect(socket,&QLocalSocket::readyRead,socket,consume);
        connect(socket,&QLocalSocket::disconnected,socket,[consume,finish]{
            consume();finish({},"Motor desconectou sem confirmação");
        });
        connect(socket,&QLocalSocket::errorOccurred,socket,[socket,consume,finish](QLocalSocket::LocalSocketError e){
            if(e==QLocalSocket::PeerClosedError){consume();finish({},"Motor fechou sem confirmação");return;}
            finish({},socket->errorString());
        });
        QTimer::singleShot(2500,socket,[finish]{finish({},"Motor sem resposta; estado remoto incerto");});
        socket->connectToServer(name_);
    }
};
