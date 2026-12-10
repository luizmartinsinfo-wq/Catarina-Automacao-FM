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
#include <QJsonArray>
#include <QDate>
#include <QAudioDevice>
#include <vector>
#include <optional>
#include <cstdint>
#include "mix_policy.hpp"
#include "audio_markers.hpp"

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
            // A failed exchange may already have changed remote audio.
            // Discard commands queued behind it; callers must reconcile status.
            QQueue<Job> cancelled;
            if(!error.isEmpty())cancelled.swap(queue_);
            if(callback)callback(reply,error);
            while(guard&&!cancelled.isEmpty()){
                auto cancelledJob=cancelled.dequeue();
                if(cancelledJob.reply)cancelledJob.reply({},"Comando cancelado: reconciliar estado do motor");
            }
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


// Translate the actual operational window, not filenames or estimated order.
inline QJsonObject motorMixBatch(const QString& op,
    const std::vector<catarina::Item>& items,
    const std::vector<catarina::mix::Profile>& profiles,
    const std::vector<std::optional<catarina::AudioMarkers>>& markers,
    const std::vector<std::string>& blocks){
    const bool extended=items.size()>8&&(op=="mix_start"||op=="mix_append");
    const std::size_t limit=extended?32:8;
    if(items.empty()||items.size()>limit||profiles.size()!=items.size()||
       markers.size()!=items.size()||blocks.size()!=items.size())return {};
    QJsonArray batch;
    for(std::size_t i=0;i<items.size();++i){
        const auto& item=items[i];const auto& p=profiles[i];
        QJsonObject o{{"id",QString::fromStdString(item.id)},{"code",QString::fromStdString(item.code)},
            {"title",QString::fromStdString(item.title)},{"path",QString::fromStdString(item.path)},
            {"block",QString::fromStdString(blocks[i])},{"type",static_cast<int>(item.type)},
            {"profile",QJsonObject{{"style",static_cast<int>(p.style)},{"overlapMs",qint64(p.overlapMs)},
                {"duckDb",p.duckDb},{"fadeInMs",qint64(p.fadeInMs)},{"fadeOutMs",qint64(p.fadeOutMs)},
                {"protectSpeech",p.protectSpeech}}}};
        if(markers[i]){
            const auto& m=*markers[i];
            QJsonObject j{{"recordId",QString::fromStdString(m.recordId)},{"usefulStartMs",qint64(m.usefulStartMs)}};
            const auto put=[&](const char* key,const std::optional<std::int64_t>& v){
                if(v)j.insert(QLatin1String(key),QJsonValue(qint64(*v)));
            };
            put("usefulEndMs",m.usefulEndMs);put("mixPointMs",m.mixPointMs);
            put("mixInDurationMs",m.mixInDurationMs);put("introEndMs",m.introEndMs);
            o.insert("markers",j);
        }
        batch.append(o);
    }
    QJsonObject result{{"op",op},{"date",QDate::currentDate().toString(Qt::ISODate)},{"items",batch}};
    if(extended)result.insert("extendedReserve",true);
    return result;
}
