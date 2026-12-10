#include "studiowaveform.hpp"
#include "studiovisual.hpp"
#include <QAudioBuffer>
#include <QAudioDecoder>
#include <QAudioFormat>
#include <QFileInfo>
#include <QPainter>
#include <QJsonObject>
#include <QPaintEvent>
#include <QPainterPath>
#include <QFontMetrics>
#include <QPen>
#include <QUrl>
#include <QDateTime>
#include <QMetaObject>
#include <functional>
#include <QLinearGradient>
#include <algorithm>
#include <cmath>
#include <utility>

namespace {
float audioPeak(const QAudioBuffer& buffer,qsizetype frame,int channel){
    const QAudioFormat fmt=buffer.format();
    const int channels=fmt.channelCount();
    if(channels<=0||frame<0||frame>=buffer.frameCount())return 0;
    const auto offset=frame*channels+std::min(channel,channels-1);
    float value=0;
    switch(fmt.sampleFormat()){
        case QAudioFormat::UInt8: value=std::abs((float(buffer.constData<quint8>()[offset])-128.f)/128.f);break;
        case QAudioFormat::Int16: value=std::abs(float(buffer.constData<qint16>()[offset])/32768.f);break;
        case QAudioFormat::Int32: value=std::abs(float(double(buffer.constData<qint32>()[offset])/2147483648.));break;
        case QAudioFormat::Float: value=std::abs(buffer.constData<float>()[offset]);break;
        default:break;
    }
    return std::clamp(value,0.f,1.f);
}
QString fmtTime(qint64 ms){
    ms=std::max<qint64>(0,ms);
    return QString("%1:%2").arg(ms/60000,2,10,QChar('0'))
                             .arg(ms/1000%60,2,10,QChar('0'));
}
}
// Um unico worker atende o NO AR e, quando livre, prepara o PROXIMO.
// O decoder pertence a sua thread, nunca aos widgets ou ao player AR.
class StudioWaveDecodeWorker final : public QObject {
public:
    using Result=std::function<void(QVector<float>,QVector<float>,qint64,bool)>;
    void begin(const QString& path,Result result,Result progress){
        cancel();result_=std::move(result);progress_=std::move(progress);paintClock_.start();
        decoder_=new QAudioDecoder(this);
        auto* const d=decoder_;
        connect(d,&QAudioDecoder::durationChanged,this,[this,d](qint64 ms){if(decoder_==d&&ms>0)duration_=ms;});
        connect(d,&QAudioDecoder::bufferReady,this,[this,d]{
            if(decoder_!=d)return;
            const auto b=d->read();
            if(!b.isValid()||b.format().sampleRate()<=0)return;
            const int rate=b.format().sampleRate();
            const qsizetype stride=std::max<qsizetype>(1,rate/400);
            const qint64 base=b.startTime()>=0?b.startTime()/1000:decodedMs_;
            decodedMs_=std::max(decodedMs_,base+qint64(b.frameCount())*1000/rate);
            for(qsizetype f=0;f<b.frameCount();f+=stride){
                const qint64 bin=(base+qint64(f)*1000/rate)/90;
                if(bin<0||bin>=160000)continue;
                if(bin>=left_.size()){left_.resize(int(bin+1));right_.resize(int(bin+1));}
                left_[int(bin)]=std::max(left_[int(bin)],audioPeak(b,f,0));
                right_[int(bin)]=std::max(right_[int(bin)],audioPeak(b,f,1));
            }
            if(progress_&&paintClock_.elapsed()>=500){
                paintClock_.restart();progress_(left_,right_,duration_,true);
            }
        });
        connect(d,&QAudioDecoder::finished,this,[this,d]{if(decoder_==d)finish(true);});
        connect(d,static_cast<void(QAudioDecoder::*)(QAudioDecoder::Error)>(&QAudioDecoder::error),this,[this,d](QAudioDecoder::Error){if(decoder_==d)finish(false);});
        d->setSource(QUrl::fromLocalFile(path));d->start();
    }
    void cancel(){
        if(decoder_){auto* d=decoder_;decoder_=nullptr;d->disconnect(this);d->stop();d->deleteLater();}
        result_={};progress_={};left_.clear();right_.clear();duration_=0;decodedMs_=0;
    }
private:
    void finish(bool ok){
        auto callback=std::move(result_);progress_={};
        auto l=std::move(left_),r=std::move(right_);
        const auto duration=std::max(duration_,decodedMs_);
        auto* d=decoder_;decoder_=nullptr;d->disconnect(this);d->deleteLater();
        if(callback)callback(std::move(l),std::move(r),duration,ok);
    }
    QAudioDecoder* decoder_=nullptr;
    QVector<float> left_,right_;
    qint64 duration_=0,decodedMs_=0;
    Result result_,progress_;
    QElapsedTimer paintClock_;
};
StudioWaveform::StudioWaveform(QWidget* parent):QWidget(parent){
    setObjectName("studioWaveformR21N");
    setMinimumHeight(120);
    setPanelHeight(180);
    setToolTip("Forma de onda do áudio no ar. Linhas: início útil, MIX e final útil. Clique direito para editar os marcadores.");
    worker_=new StudioWaveDecodeWorker;
    worker_->moveToThread(&decodeThread_);
    connect(&decodeThread_,&QThread::finished,worker_,&QObject::deleteLater);
    decodeThread_.start(QThread::LowPriority);
    cursorTimer_.setInterval(33);
    cursorTimer_.setTimerType(Qt::PreciseTimer);
    connect(&cursorTimer_,&QTimer::timeout,this,[this]{updateAnimatedCursor();});
}
void StudioWaveform::setPanelHeight(int height){setFixedHeight(std::clamp(height,120,360));}
void StudioWaveform::setTrackTitle(const QString& title){
    if(trackTitle_==title)return;
    trackTitle_=title;update();
}
StudioWaveform::~StudioWaveform(){
    if(decodeThread_.isRunning()){
        QMetaObject::invokeMethod(worker_,[worker=worker_]{worker->cancel();},Qt::BlockingQueuedConnection);
        decodeThread_.quit();decodeThread_.wait();
    }
}
QString StudioWaveform::cacheKey(const QString& path){
    if(path.isEmpty())return {};
    const QFileInfo info(path);
    if(!info.isFile())return {};
    return info.absoluteFilePath()+QChar(0x1f)+QString::number(info.size())+QChar(0x1f)+QString::number(info.lastModified().toMSecsSinceEpoch());
}
void StudioWaveform::useCached(const CachedWave& wave){
    peaksL_=wave.left;peaksR_=wave.right;
    if(wave.duration>0)durationMs_=wave.duration;
    state_=peaksL_.isEmpty()?QStringLiteral("ONDA INDISPONÍVEL • REPRODUÇÃO NORMAL"):QStringLiteral("ANÁLISE CONCLUÍDA");
    geometryDirty_=true;update();
}
void StudioWaveform::queueDecode(const QString& path,const QString& key){
    const auto serial=++decodeSerial_;
    decodeKey_=key;decoding_=true;
    QMetaObject::invokeMethod(worker_,[this,path,key,serial,worker=worker_]{
        worker->begin(path,[this,key,serial](QVector<float> left,QVector<float> right,qint64 duration,bool ok){
            QMetaObject::invokeMethod(this,[this,key,serial,left=std::move(left),right=std::move(right),duration,ok]() mutable {
                if(serial!=decodeSerial_)return;
                decoding_=false;decodeKey_.clear();
                CachedWave wave;
                if(ok&&!left.isEmpty())wave={std::move(left),std::move(right),duration};
                waveCache_.insert(key,wave);cacheOrder_.removeAll(key);cacheOrder_.append(key);
                while(cacheOrder_.size()>8)waveCache_.remove(cacheOrder_.takeFirst());
                if(currentKey_==key)useCached(wave);
                startPendingDecode();
            },Qt::QueuedConnection);
        },[this,key,serial](QVector<float> left,QVector<float> right,qint64 duration,bool){
            QMetaObject::invokeMethod(this,[this,key,serial,left=std::move(left),right=std::move(right),duration]() mutable {
                if(serial!=decodeSerial_||currentKey_!=key||!decoding_)return;
                if(durationMs_<=0&&duration<=0)return;
                if(duration>0)durationMs_=duration;
                peaksL_=std::move(left);peaksR_=std::move(right);geometryDirty_=true;update();
            },Qt::QueuedConnection);
        });
    },Qt::QueuedConnection);
}
void StudioWaveform::startPendingDecode(){
    if(!currentKey_.isEmpty()&&!waveCache_.contains(currentKey_)){
        if(!decoding_||decodeKey_!=currentKey_)queueDecode(file_,currentKey_);
        return;
    }
    if(decoding_)return;
    if(!nextKey_.isEmpty()&&nextKey_!=currentKey_&&!waveCache_.contains(nextKey_))queueDecode(nextPath_,nextKey_);
}
void StudioWaveform::prepareNext(const QString& path){
    if(path==nextPath_&&(!nextKey_.isEmpty()||path.isEmpty()))return;
    nextPath_=path;nextKey_=cacheKey(path);
    startPendingDecode();
}
void StudioWaveform::resetPeaks(){
    peaksL_.clear();peaksR_.clear();geometryDirty_=true;
    cachedWaveform_=QPainterPath{};cachedCenterLine_=QPainterPath{};
    sourcePositionMs_=0;drawnPositionMs_=0;cursorPlaying_=false;
    sourceClock_.invalidate();cursorTimer_.stop();
    usefulStartMs_=0;usefulEndMs_.reset();mixOutMs_.reset();introEndMs_.reset();
}
void StudioWaveform::showFile(const QString& path,qint64 durationMs){
    if(path==file_){
        if(durationMs_<=0&&durationMs>0){durationMs_=durationMs;update();}
        return;
    }
    resetPeaks();file_=path;durationMs_=std::max<qint64>(0,durationMs);
    currentKey_=cacheKey(path);
    if(path.isEmpty()){state_="AGUARDANDO ÁUDIO";update();return;}
    if(currentKey_.isEmpty()){state_="ONDA INDISPONÍVEL • REPRODUÇÃO NORMAL";update();return;}
    if(waveCache_.contains(currentKey_))useCached(waveCache_.value(currentKey_));
    else {state_="PREPARANDO ONDA...";update();}
    startPendingDecode();
}
void StudioWaveform::showCursor(qint64 positionMs,qint64 durationMs,bool playing){
    const qint64 newPosition=std::max<qint64>(0,positionMs);
    if(durationMs_<=0&&durationMs>0)durationMs_=durationMs;
    const bool jumped=std::abs(newPosition-sourcePositionMs_)>2400 ||
       (newPosition+150<sourcePositionMs_) || !sourceClock_.isValid();
    sourcePositionMs_=newPosition;
    cursorPlaying_=playing;
    sourceClock_.restart();
    // Apenas seeks, troca de faixa ou volta de loop devem reposicionar abruptamente.
    if(jumped||!playing)drawnPositionMs_=double(newPosition);
    if(playing){if(!cursorTimer_.isActive())cursorTimer_.start();}
    else cursorTimer_.stop();
    if(isVisible())update();
}
void StudioWaveform::updateAnimatedCursor(){
    if(!cursorPlaying_ || !sourceClock_.isValid() || !isVisible())return;
    // Extrapolacao visual limitada: nunca comanda QMediaPlayer, nunca altera cue.
    // Telemetria nova (1/s) reancora o cursor e elimina acúmulo de desvio.
    const qint64 delta=std::min<qint64>(1200,sourceClock_.elapsed());
    const double goal=double(sourcePositionMs_+delta);
    if(goal<drawnPositionMs_-250.0)drawnPositionMs_=goal;
    else if(goal>drawnPositionMs_)drawnPositionMs_+=std::min(70.0,goal-drawnPositionMs_);
    if(durationMs_>0)drawnPositionMs_=std::min(drawnPositionMs_,double(durationMs_));
    update();
}
void StudioWaveform::showMarkers(qint64 usefulStart,std::optional<qint64> usefulEnd,
                                 std::optional<qint64> mixOut,std::optional<qint64> introEnd){
    usefulStart=std::max<qint64>(0,usefulStart);
    if(usefulStartMs_==usefulStart&&usefulEndMs_==usefulEnd&&mixOutMs_==mixOut&&introEndMs_==introEnd)return;
    usefulStartMs_=usefulStart;
    usefulEndMs_=usefulEnd;mixOutMs_=mixOut;introEndMs_=introEnd;
    update();
}
void StudioWaveform::applyAppearance(){
    const QSettings s;const auto t=catarina::visual::base(s);
    waveColor_=QColor(s.value("visual/onda_cor",QString()).toString());
    cursorColor_=QColor(s.value("visual/onda_cursor",QString()).toString());
    panelColor_=QColor(catarina::visual::themeId(s)=="original"&&!s.contains("visual/painel")?QString():catarina::visual::color(s,"visual/painel",t.panel));
    textColor_=QColor(catarina::visual::themeId(s)=="original"&&!s.contains("visual/texto")?QString():catarina::visual::color(s,"visual/texto",t.text));update();
}
void StudioWaveform::paintEvent(QPaintEvent*){
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing,true);
    p.setRenderHint(QPainter::TextAntialiasing,true);
    const QRect canvas=rect().adjusted(1,1,-1,-1);
    const auto tint=[this](QColor fallback){if(!waveColor_.isValid())return fallback;auto c=waveColor_;c.setAlpha(fallback.alpha());return c;};
    QLinearGradient bg(canvas.topLeft(),canvas.bottomRight());
    bg.setColorAt(0,QColor("#182b42"));bg.setColorAt(.62,QColor("#102339"));
    bg.setColorAt(1,QColor("#141f31"));
    if(panelColor_.isValid()){bg.setColorAt(0,panelColor_);bg.setColorAt(.62,panelColor_);bg.setColorAt(1,panelColor_);}
    p.setPen(QPen(QColor("#365473"),1));p.setBrush(bg);
    p.drawRoundedRect(canvas,14,14);
    const QRect area=canvas.adjusted(18,54,-18,-24);
    if(area.width()<=0||area.height()<=0)return;
    const qint64 length=std::max<qint64>(1,durationMs_);
    const auto positionToX=[&](qint64 ms){
        return area.left()+int(std::clamp(double(ms)/length,0.,1.)*double(area.width()));
    };
    const QString name=trackTitle_.isEmpty()?QStringLiteral("AGUARDANDO REPRODUÇÃO"):trackTitle_;
    QFont small=p.font();small.setBold(true);small.setPixelSize(11);p.setFont(small);
    p.setPen(QColor("#ffbd7b"));
    p.drawText(QRect(area.left(),8,area.width(),17),Qt::AlignLeft,"●  AGORA");
    QFont big=p.font();big.setBold(true);big.setPixelSize(height()>=180?22:18);p.setFont(big);
    const QFontMetrics fm(big);
    p.setPen((textColor_.isValid()?textColor_:QColor("#f7f8ff")));
    p.drawText(QRect(area.left()+12,22,area.width()-104,30),Qt::AlignHCenter|Qt::AlignVCenter,
               fm.elidedText(name,Qt::ElideRight,std::max(120,area.width()-120)));
    p.setFont(small);p.setPen((textColor_.isValid()?textColor_:QColor("#c7d3e3")));
    p.drawText(QRect(area.right()-82,7,82,19),Qt::AlignRight,fmtTime(durationMs_));
    // Linhas horizontais discretas, waveform alaranjada de alta resolucao.
    p.setPen(QPen(QColor(100,133,164,37),1));
    for(int n=1;n<=3;++n){const int y=area.top()+area.height()*n/4;
        p.drawLine(area.left(),y,area.right(),y);}
    if(!peaksL_.isEmpty()){
        if(geometryDirty_||cachedArea_!=area||cachedLength_!=length){
        QPainterPath waveform;
        const int columns=std::max(8,area.width()/2);
        QVector<QPointF> top,bot;
        top.reserve(columns+1);bot.reserve(columns+1);
        const int count=static_cast<int>(peaksL_.size());
        // Nao repetir o ultimo pico sobre o restante ainda nao analisado.
        const int lastColumn=int(std::clamp(std::ceil(double(count)*90.0/length*columns),1.0,double(columns)));
        double prev=0;
        for(int i=0;i<=lastColumn;++i){
            const double t=double(i)/columns;
            const int lo=std::clamp(int(t*length/90),0,count-1);
            const int hi=std::clamp(int((t+1.0/columns)*length/90)+1,lo+1,count);
            float raw=0;
            for(int j=lo;j<hi;++j)raw=std::max(raw,std::max(peaksL_[j],peaksR_[j]));
            const double smooth=(i==0)?double(raw):.64*double(raw)+.36*prev;
            prev=smooth;
            const qreal amplitude=qreal((.08+.82*smooth)*area.height()*.38);
            const qreal x=area.left()+t*area.width();
            top.append(QPointF(x,area.center().y()-amplitude));
            bot.append(QPointF(x,area.center().y()+amplitude));
        }
        waveform.moveTo(top.front());
        for(int i=1;i<top.size();++i)waveform.lineTo(top[i]);
        for(int i=bot.size()-1;i>=0;--i)waveform.lineTo(bot[i]);
        waveform.closeSubpath();
        QPainterPath centerLine;
        centerLine.moveTo(top.front().x(),(top.front().y()+bot.front().y())/2.0);
        for(int i=1;i<top.size();++i){
            centerLine.lineTo(top[i].x(),(top[i].y()+bot[i].y())/2.0);
        }
            cachedWaveform_=std::move(waveform);cachedCenterLine_=std::move(centerLine);
            cachedArea_=area;cachedLength_=length;geometryDirty_=false;
        }
        QLinearGradient orange(area.topLeft(),area.bottomLeft());
        orange.setColorAt(0,tint(QColor(255,168,82,10)));
        orange.setColorAt(.5,tint(QColor(255,160,64,72)));
        orange.setColorAt(1,tint(QColor(255,168,82,10)));
        p.setPen(QPen(tint(QColor(255,182,98,110)),1.1));
        p.setBrush(orange);
        p.drawPath(cachedWaveform_);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(tint(QColor(255,198,128,65)),1.0));
        p.drawPath(cachedCenterLine_);
        // Trecho já reproduzido: brilho laranja sutil, mantendo a onda translúcida.
        p.save();
        const int cursorX=positionToX(qint64(drawnPositionMs_));
        p.setClipRect(QRect(area.left(),area.top(),std::max(0,cursorX-area.left()),area.height()));
        QLinearGradient played(area.topLeft(),area.bottomLeft());
        played.setColorAt(0,tint(QColor(255,186,104,30)));
        played.setColorAt(.5,tint(QColor(255,166,70,120)));
        played.setColorAt(1,tint(QColor(255,186,104,30)));
        p.setBrush(played);
        p.setPen(QPen(tint(QColor(255,214,144,150)),1.25));
        p.drawPath(cachedWaveform_);
        p.restore();
    }else{
        p.setPen(QColor("#849ab0"));
        p.drawText(area,Qt::AlignCenter,state_);
    }
    // Highlight only the actual rendered playback snapshot, not unsaved/currently edited recipes.
    for(const auto& value:stampRegions_){const auto o=value.toObject();const auto start=o.value("start").toInteger(),end=o.value("end").toInteger();if(end<=start||start>=length)continue;
        const int x=positionToX(start),right=positionToX(end);const QRect span(x,area.top(),std::max(2,right-x),area.height());
        p.fillRect(span,QColor(173,107,236,52));p.setPen(QPen(QColor("#c69bf4"),1,Qt::DashLine));p.drawLine(x,area.top(),x,area.bottom());p.drawLine(right,area.top(),right,area.bottom());
        p.setFont(small);const int w=std::min(area.width(),std::max(64,span.width()));const QRect label(std::clamp(x,area.left(),std::max(area.left(),area.right()-w)),area.top()+3,w,16);p.fillRect(label,QColor(76,43,110,220));p.setPen(QColor("#f2ddff"));p.drawText(label,Qt::AlignCenter,QFontMetrics(small).elidedText("CARIMBO",Qt::ElideRight,w-4));
    }
    const auto marker=[&](std::optional<qint64> ms,QColor color,const QString& tag,bool upper){
        if(!ms||*ms<0||*ms>length)return;
        const int x=positionToX(*ms);
        p.setPen(QPen(color,1.6,Qt::DashLine));
        p.drawLine(x,area.top()-4,x,area.bottom()+4);
        QFont f=p.font();f.setPixelSize(10);f.setBold(true);p.setFont(f);
        const int w=std::min(100,QFontMetrics(f).horizontalAdvance(tag)+15);
        const int pillX=std::clamp(x-w/2,area.left(),std::max(area.left(),area.right()-w));
        const int y=upper?area.top()-13:area.bottom()-7;
        const QRect badge(pillX,y,w,16);
        p.setPen(QPen(color,1));p.setBrush(QColor(12,22,35,190));
        p.drawRoundedRect(badge,4,4);
        p.setPen(color);p.drawText(badge,Qt::AlignCenter,tag);
    };
    marker(usefulStartMs_,QColor("#ffdb91"),"INÍCIO",true);
    marker(mixOutMs_,QColor("#e7aaff"),"MIX",false);
    marker(usefulEndMs_.has_value()?usefulEndMs_:std::optional<qint64>(durationMs_),
           QColor("#ff8974"),"FINAL ÚTIL",true);
    marker(introEndMs_,QColor("#86e6a4"),"INTRO",false);
    const int cursorX=positionToX(qint64(drawnPositionMs_));
    p.setPen(QPen(QColor(255,255,255,28),7));p.drawLine(cursorX,area.top(),cursorX,area.bottom());
    p.setPen(QPen((cursorColor_.isValid()?cursorColor_:QColor("#fff9eb")),1.6));p.drawLine(cursorX,area.top()-4,cursorX,area.bottom()+4);
    p.setPen(Qt::NoPen);p.setBrush(QColor("#ffffff"));
    p.drawEllipse(QPointF(cursorX,area.center().y()),3.4,3.4);
    p.setPen((textColor_.isValid()?textColor_:QColor("#c6d4e6")));p.setFont(small);
    p.drawText(QRect(area.left(),height()-21,area.width(),16),Qt::AlignRight,
               fmtTime(qint64(drawnPositionMs_))+"   /   "+fmtTime(durationMs_));
}
