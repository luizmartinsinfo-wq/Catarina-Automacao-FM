#pragma once

// R21Z18C — medicao sem geracao artificial de barras.
// QAudioBufferOutput (Qt >= 6.8) recebe os PCM decodificados dos players
// do canal AR, inclusive decks de mixagem/Hora Certa e BG. A amplitude e
// ponderada pelo volume/mute REAL de cada QAudioOutput. A soma de energias
// entre varios dispositivos QAudioOutput e uma estimativa do mix, nao um
// loopback sample-exato da placa: a conferencia final e feita no Windows.

#include <QAudioBuffer>
#include <QAudioFormat>
#include <QAudioOutput>
#include <QElapsedTimer>
#include <QMediaPlayer>
#include <QObject>
#include <QPainter>
#include <QLinearGradient>
#include <QPointer>
#include <QTimer>
#include <QWidget>
#include <QSettings>
#include <QFontMetrics>
#include <QtGlobal>
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#include <functional>
#include <QJsonObject>
#if QT_VERSION >= QT_VERSION_CHECK(6,8,0)
#include <QAudioBufferOutput>
#endif

class StudioVuMeter final : public QWidget {
public:
    enum Model { Led=0, Digital=1, Analog=2 };
    explicit StudioVuMeter(QWidget* parent=nullptr):QWidget(parent){
        setMinimumWidth(150);setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Fixed);
        setToolTip("VU L/R — medicao de PCM dos players do canal AR. Nao inclui PRE nem botoes.");
    }
    void setModel(int model){model_=std::clamp(model,0,2);update();}
    void setReadings(double l,double r,double pl,double pr){
        levels_={std::clamp(l,0.,1.),std::clamp(r,0.,1.)};
        peaks_={std::clamp(pl,0.,1.),std::clamp(pr,0.,1.)};update();
    }
    void setSignalAvailable(bool available){available_=available;update();}
    QSize sizeHint()const override{return {210,94};}
protected:
    void paintEvent(QPaintEvent*)override{
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        const QRectF frame=QRectF(rect()).adjusted(1,1,-1,-1);
        p.setPen(QPen(QColor("#416078"),1));p.setBrush(QColor("#101f2e"));
        p.drawRoundedRect(frame,9,9);
        p.setPen(QColor("#a8c6d7"));
        QFont small=font();small.setPixelSize(9);small.setBold(true);p.setFont(small);
        p.drawText(QRectF(10,2,width()-20,15),Qt::AlignLeft|Qt::AlignVCenter,
                   model_==Led?"VU  •  BROADCAST":model_==Digital?"VU  •  DIGITAL":"VU  •  CLÁSSICO");
#if QT_VERSION < QT_VERSION_CHECK(6,8,0)
        p.setPen(QColor("#e6ba7e"));p.drawText(QRectF(8,25,width()-16,height()-32),Qt::AlignCenter,
            "VU exige Qt 6.8+ para medir áudio real");
        return;
#endif
        if(model_==Analog)drawAnalog(p);
        else if(model_==Digital)drawDigital(p);
        else drawLed(p);
        if(!available_){
            p.setPen(QColor("#88a4b6"));p.setFont(small);
            p.drawText(QRectF(7,height()-17,width()-14,14),Qt::AlignCenter,"SEM SINAL / AR PARADO");
        }
    }
private:
    static double normalized(double amplitude){
        if(amplitude<0.00005)return 0.0;
        const double db=20.0*std::log10(amplitude);
        return std::clamp((db+54.0)/54.0,0.0,1.0);
    }
    static QColor region(double progress){
        if(progress>0.88)return QColor("#ff5b57");
        if(progress>0.72)return QColor("#ffd66e");
        return QColor("#42db9f");
    }
    void drawLed(QPainter& p){
        const double left=27, right=width()-11;
        const double availableWidth=std::max(10.0,right-left);
        const int segments=std::clamp(int(availableWidth/5.7),16,42);
        const double gap=1.8, cell=(availableWidth-(segments-1)*gap)/segments;
        for(int channel=0;channel<2;++channel){
            const double y=22+channel*30;
            p.setPen(QColor("#a8c6d7"));p.drawText(QRectF(6,y,18,18),Qt::AlignCenter,channel==0?"L":"R");
            const int active=int(normalized(levels_[channel])*segments+0.4);
            for(int i=0;i<segments;++i){
                const QRectF seg(left+i*(cell+gap),y+3,cell,14);
                QColor c=region(double(i+1)/segments);
                if(i>=active)c=QColor("#263d49");
                p.setPen(Qt::NoPen);p.setBrush(c);p.drawRoundedRect(seg,1.0,1.0);
            }
            const double px=left+normalized(peaks_[channel])*availableWidth;
            p.setBrush(QColor("#ffedd2"));p.drawRect(QRectF(px-1,y+1,2,18));
        }
    }
    void drawDigital(QPainter& p){
        const double left=25, right=width()-45;
        const double usable=std::max(15.0,right-left);
        for(int channel=0;channel<2;++channel){
            const double y=24+channel*29;
            p.setPen(QColor("#a8c6d7"));p.drawText(QRectF(5,y,17,16),Qt::AlignCenter,channel==0?"L":"R");
            p.setPen(Qt::NoPen);p.setBrush(QColor("#284050"));p.drawRoundedRect(QRectF(left,y,usable,15),3,3);
            const double bar=usable*normalized(levels_[channel]);
            if(bar>0.5){
                QLinearGradient gradient(left,y,right,y);
                gradient.setColorAt(0,QColor("#41bdf2"));
                gradient.setColorAt(.68,QColor("#4ae6ae"));
                gradient.setColorAt(.9,QColor("#ffcf64"));
                gradient.setColorAt(1,QColor("#ff5e64"));
                p.setBrush(gradient);p.drawRoundedRect(QRectF(left,y,bar,15),2,2);
            }
            p.setPen(QPen(QColor("#ffebcf"),2));
            const double peak=left+usable*normalized(peaks_[channel]);
            p.drawLine(QPointF(peak,y-1),QPointF(peak,y+17));
            const double db=levels_[channel]<0.00001?-99.0:20.0*std::log10(levels_[channel]);
            p.setFont(QFont("Arial",9,QFont::Bold));p.setPen(QColor("#c4e8f2"));
            p.drawText(QRectF(right+3,y-1,40,18),Qt::AlignCenter,db<=-90?"−∞":QString::number(qRound(db)));
        }
        p.setPen(QColor("#637f92"));
        p.drawText(QRectF(25,height()-17,width()-50,12),Qt::AlignCenter,"dBFS");
    }
    void drawAnalog(QPainter& p){
        const double half=width()/2.0;
        const double widthGauge=std::max(30.0,half-12.0);
        const double cy=height()-15.0;
        for(int ch=0;ch<2;++ch){
            const double cx=half*(ch+.5);
            QRectF face(cx-widthGauge/2,20,widthGauge,64);
            p.setPen(QPen(QColor("#6e817d"),1));p.setBrush(QColor("#d5cca5"));p.drawRoundedRect(face,5,5);
            const double radius=std::min(43.0,widthGauge*.43);
            p.setPen(QPen(QColor("#60583d"),1));
            for(int i=0;i<=8;i++){
                const double rad=(-155.0+i*13.75)*3.141592653589793/180.0;
                const QPointF a(cx+radius*std::cos(rad),cy+radius*std::sin(rad));
                const QPointF b(cx+(radius-5)*std::cos(rad),cy+(radius-5)*std::sin(rad));
                p.drawLine(a,b);
            }
            const double rad=(-155.0+normalized(levels_[ch])*110.0)*3.141592653589793/180.0;
            p.setPen(QPen(QColor("#a83232"),1.9,Qt::SolidLine,Qt::RoundCap));
            p.drawLine(QPointF(cx,cy),QPointF(cx+(radius-8)*std::cos(rad),cy+(radius-8)*std::sin(rad)));
            p.setPen(Qt::NoPen);p.setBrush(QColor("#544b3c"));p.drawEllipse(QPointF(cx,cy),2.5,2.5);
            p.setFont(QFont("Arial",9,QFont::Bold));p.setPen(QColor("#514531"));
            p.drawText(QRectF(cx-15,21,30,13),Qt::AlignCenter,ch==0?"L":"R");
        }
    }
    std::array<double,2> levels_{{0,0}},peaks_{{0,0}};
    int model_=0;bool available_=false;
};

class AirVuAnalyzer final:public QObject{
public:
    explicit AirVuAnalyzer(StudioVuMeter* widget,QObject* parent=nullptr):QObject(parent),widget_(widget){
        clock_.start();timer_.setParent(this);timer_.setInterval(33);timer_.setTimerType(Qt::PreciseTimer);
        connect(&timer_,&QTimer::timeout,this,[this]{refresh();});timer_.start();
    }
    std::function<QJsonObject()> remoteReadings;
    QJsonObject snapshot()const{return reading_;}
    void attach(QMediaPlayer* player,QAudioOutput* output){
        if(!player||!output)return;
#if QT_VERSION >= QT_VERSION_CHECK(6,8,0)
        for(const auto& s:sources_)if(s.player==player)return;
        auto* tap=new QAudioBufferOutput(player);
        player->setAudioBufferOutput(tap); // nao substitui QAudioOutput
        Source source;source.player=player;source.output=output;sources_.push_back(source);
        connect(tap,&QAudioBufferOutput::audioBufferReceived,this,[this,player](const QAudioBuffer& buffer){
            for(auto& source:sources_){
                if(source.player!=player)continue;
                analyze(source,buffer);break;
            }
        });
        connect(player,&QObject::destroyed,this,[this,player]{
            sources_.erase(std::remove_if(sources_.begin(),sources_.end(),[player](const Source& s){
                return s.player.isNull()||s.player.data()==player;
            }),sources_.end());
        });
#else
        Q_UNUSED(player);Q_UNUSED(output);
#endif
    }
private:
    struct Source {
        QPointer<QMediaPlayer> player;
        QPointer<QAudioOutput> output;
        double rmsL=0,rmsR=0,peakL=0,peakR=0;
        qint64 lastAt=-100000;
    };
    static double sample(const QAudioBuffer& buffer,qsizetype index,QAudioFormat::SampleFormat fmt){
        switch(fmt){
        case QAudioFormat::UInt8:return (double(buffer.constData<quint8>()[index])-128.0)/128.0;
        case QAudioFormat::Int16:return double(buffer.constData<qint16>()[index])/32768.0;
        case QAudioFormat::Int32:return double(buffer.constData<qint32>()[index])/2147483648.0;
        case QAudioFormat::Float:return double(buffer.constData<float>()[index]);
        default:return 0.;
        }
    }
    void analyze(Source& source,const QAudioBuffer& buffer){
        if(!buffer.isValid()||buffer.frameCount()<=0||buffer.format().channelCount()<1)return;
        const auto format=buffer.format();
        if(format.sampleFormat()==QAudioFormat::Unknown)return;
        const qsizetype frames=buffer.frameCount();const qsizetype channels=format.channelCount();
        const qsizetype step=std::max<qsizetype>(1,frames/1600);
        double sums[2]={0,0},peaks[2]={0,0};qsizetype count=0;
        for(qsizetype i=0;i<frames;i+=step){
            const double left=sample(buffer,i*channels,format.sampleFormat());
            const double right=sample(buffer,i*channels+(channels>1?1:0),format.sampleFormat());
            if(!std::isfinite(left)||!std::isfinite(right))continue;
            sums[0]+=left*left;sums[1]+=right*right;
            peaks[0]=std::max(peaks[0],std::abs(left));
            peaks[1]=std::max(peaks[1],std::abs(right));++count;
        }
        if(count==0)return;
        source.rmsL=std::sqrt(sums[0]/count);source.rmsR=std::sqrt(sums[1]/count);
        source.peakL=peaks[0];source.peakR=peaks[1];source.lastAt=clock_.elapsed();
    }
    void refresh(){
        // The same analyzer also runs headless in CatarinaMotor.
        // QMediaPlayer notifica PCM no mesmo pipeline do QAudioOutput, mas a
        // placa pode aplicar buffering. Nunca inventar movimento sem PCM.
        const qint64 now=clock_.elapsed();
        double powers[2]={0,0},peak[2]={0,0};bool hasSignal=false;
        for(const auto& s:sources_){
            if(s.player.isNull()||s.output.isNull()||s.output->isMuted() ||
               s.player->playbackState()!=QMediaPlayer::PlayingState ||
               now-s.lastAt>230)continue;
            const double gain=std::clamp(double(s.output->volume()),0.0,1.0);
            if(gain<0.00001)continue;
            const double a[2]={s.rmsL*gain,s.rmsR*gain},b[2]={s.peakL*gain,s.peakR*gain};
            for(int c=0;c<2;++c){powers[c]+=a[c]*a[c];peak[c]=std::max(peak[c],b[c]);}
            hasSignal=true;
        }
        if(remoteReadings){
            const auto r=remoteReadings();
            if(r.value("signal").toBool()){
                const double a[]={std::clamp(r.value("l").toDouble(),0.,1.),std::clamp(r.value("r").toDouble(),0.,1.)};
                const double b[]={std::clamp(r.value("pl").toDouble(),0.,1.),std::clamp(r.value("pr").toDouble(),0.,1.)};
                for(int c=0;c<2;++c){powers[c]+=a[c]*a[c];peak[c]=std::max(peak[c],b[c]);}
                hasSignal=true;
            }
        }
        reading_={{"signal",hasSignal},{"l",std::clamp(std::sqrt(powers[0]),0.,1.)},
            {"r",std::clamp(std::sqrt(powers[1]),0.,1.)},{"pl",peak[0]},{"pr",peak[1]}};
        if(!widget_)return;
        for(int c=0;c<2;++c){
            const double input=std::clamp(std::sqrt(powers[c]),0.0,1.0);
            // 33ms ataque rapido, 190ms queda. Os dois canais sao independentes.
            const double alpha=input>smooth_[c]?0.82:0.16;
            smooth_[c]+=alpha*(input-smooth_[c]);
            if(peak[c]>=held_[c]){held_[c]=peak[c];heldUntil_[c]=now+550;}
            else if(now>heldUntil_[c])held_[c]=std::max(peak[c],held_[c]*.88);
            if(!hasSignal&&smooth_[c]<.0002)smooth_[c]=0;
        }
        widget_->setSignalAvailable(hasSignal);
        widget_->setReadings(smooth_[0],smooth_[1],held_[0],held_[1]);
    }
    QJsonObject reading_;
    QPointer<StudioVuMeter> widget_;
    QElapsedTimer clock_;QTimer timer_;
    std::vector<Source> sources_;
    double smooth_[2]={0,0},held_[2]={0,0};qint64 heldUntil_[2]={0,0};
};
