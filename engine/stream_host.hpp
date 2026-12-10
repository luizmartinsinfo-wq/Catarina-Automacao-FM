#pragma once
// The AR process owns both Qt native playback and the existing FFmpeg/PCM
// processor. The controller supplies a validated occurrence and absolute end.
#include "live_stream_session.hpp"
#include <QMediaPlayer>
#include <QAudioOutput>
#include <QDateTime>
#include <QUrl>
#include <QSettings>
#include <QPointer>
#include <utility>
#include <functional>

class MotorStreamHost final : public QObject {
    QMediaPlayer* player_=nullptr;
    QAudioOutput* output_=nullptr;
    catarina::livestream::Session* fx_=nullptr;
    QUrl url_;
    QAudioDevice device_;
    QString id_,error_;
    qint64 start_=0,end_=0,attemptUntil_=0;
    bool active_=false,connected_=false,fxEnabled_=false,fallback_=false;
    int retries_=0,limit_=1;
    double volume_=1.;
    void retire(){
        if(auto* fx=std::exchange(fx_,nullptr))fx->retire();
        auto* p=std::exchange(player_,nullptr);
        auto* o=std::exchange(output_,nullptr);
        if(p)QObject::disconnect(p,nullptr,this,nullptr);
        if(o)o->setVolume(0);
        if(p){p->stop();p->deleteLater();}
        if(o)o->deleteLater();
    }
    void attempt(){
        retire();connected_=false;error_.clear();
        attemptUntil_=QDateTime::currentMSecsSinceEpoch()+15000;
        if(fxEnabled_){
            const auto profile=catarina::livestream::load(url_.toString(QUrl::FullyEncoded),QSettings());
            fx_=new catarina::livestream::Session(profile,this);
            fx_->start(url_,device_,volume_);
        }else{
            output_=new QAudioOutput(this);output_->setDevice(device_);output_->setVolume(volume_);
            player_=new QMediaPlayer(this);player_->setAudioOutput(output_);
            if(onPlayerCreated)onPlayerCreated(player_,output_);
            const QPointer<QMediaPlayer> guard(player_);
            connect(player_,&QMediaPlayer::errorOccurred,this,[this,guard](QMediaPlayer::Error code,const QString& why){
                if(guard&&player_==guard.data()&&code!=QMediaPlayer::NoError)error_=why;
            },Qt::QueuedConnection);
            player_->setSource(url_);player_->play();
        }
    }
public:
    std::function<void(QMediaPlayer*,QAudioOutput*)> onPlayerCreated;
    ~MotorStreamHost() override{stop();}
    bool active()const{return active_;}
    bool connected()const{return active_&&connected_;}
    QString id()const{return id_;}
    QString url()const{return url_.toString(QUrl::FullyEncoded);}
    qint64 startTime()const{return active_?start_:0;}
    qint64 endTime()const{return active_?end_:0;}
    QString error()const{return error_;}
    QString meters()const{return fx_&&fx_->playing()?fx_->meters():QString();}
    QJsonObject vuReadings()const{return fx_&&fx_->playing()?fx_->vuReadings():QJsonObject{};}
    qint64 duration()const{return active_?end_-start_:0;}
    qint64 position()const{return active_?std::clamp<qint64>(QDateTime::currentMSecsSinceEpoch()-start_,0,end_-start_):0;}
    void setMaster(double v){volume_=std::clamp(v,0.,1.);if(output_)output_->setVolume(volume_);if(fx_)fx_->setMaster(volume_);}
    void stop(){active_=false;connected_=false;retire();id_.clear();}
    bool start(const QString& id,const QUrl& url,const QAudioDevice& dev,qint64 start,qint64 end,double volume){
        const auto now=QDateTime::currentMSecsSinceEpoch();
        if(active_||id.isEmpty()||id.size()>512||dev.isNull()||!url.isValid()||url.host().isEmpty()||
           !url.userInfo().isEmpty()||(url.scheme()!="http"&&url.scheme()!="https")||
           start>now+5000||end<=now||end<=start||end-start>86400000)return false;
        id_=id;url_=url;device_=dev;start_=start;end_=end;volume_=volume;
        const auto profile=catarina::livestream::load(url.toString(QUrl::FullyEncoded),QSettings());
        fxEnabled_=profile.enabled;limit_=profile.retries;fallback_=false;retries_=0;active_=true;attempt();return true;
    }
    // Return a terminal event only after output has stopped. Retry counts and
    // the FX fallback mirror the approved UI implementation.
    enum class Tick{None,Connected,Complete,Failed};
    Tick tick(){
        if(!active_)return Tick::None;
        const auto now=QDateTime::currentMSecsSinceEpoch();
        if(now>=end_){stop();return Tick::Complete;}
        if(fx_&&!fx_->error().isEmpty())error_=fx_->error();
        const bool playing=fxEnabled_?(fx_&&fx_->playing()):
            (player_&&player_->hasAudio()&&player_->playbackState()==QMediaPlayer::PlayingState&&
             (player_->mediaStatus()==QMediaPlayer::BufferedMedia||
              (player_->mediaStatus()==QMediaPlayer::BufferingMedia&&(player_->position()>0||player_->bufferProgress()>0.))));
        if(error_.isEmpty()&&playing){
            const bool first=!connected_;connected_=true;attemptUntil_=now+15000;
            return first?Tick::Connected:Tick::None;
        }
        if(error_.isEmpty()&&now<attemptUntil_)return Tick::None;
        if(error_.isEmpty())error_="conexão sem áudio ou tempo limite";
        if(fxEnabled_&&retries_>=limit_){
            fxEnabled_=false;fallback_=true;retries_=0;limit_=1;attempt();return Tick::None;
        }
        if(retries_>=limit_){stop();return Tick::Failed;}
        ++retries_;attempt();return Tick::None;
    }
};
