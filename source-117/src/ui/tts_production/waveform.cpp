#include "waveform.h"
#include <QtGui/QPainter>
#include <QtGui/QMouseEvent>
#include <QtCore/QFileInfo>
#include <cmath>
#include <cstring>
#include <algorithm>

namespace {
float sampleAt(const char* p, QAudioFormat::SampleFormat fmt) {
    switch (fmt) {
        case QAudioFormat::UInt8: return (quint8(*p)-128.f)/128.f;
        case QAudioFormat::Int16: { qint16 x; std::memcpy(&x,p,2); return float(x)/32768.f; }
        case QAudioFormat::Int32: { qint32 x; std::memcpy(&x,p,4); return float(double(x)/2147483648.0); }
        case QAudioFormat::Float: { float x; std::memcpy(&x,p,4); return std::isfinite(x)?std::clamp(x,-1.f,1.f):0.f; }
        default: return 0.f;
    }
}
}
WaveformView::WaveformView(QWidget* parent): QWidget(parent) {
    setMinimumHeight(74);setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
    setCursor(Qt::PointingHandCursor);
}
void WaveformView::setAudioFile(const QString& filename) {
    if(decoder_){decoder_->disconnect(this);decoder_->stop();decoder_->deleteLater();decoder_=nullptr;}
    file_=filename;peaks_.clear();durationMs_=0;playheadMs_=0;frameCount_=0;
    sampleRate_=0;currentBinFrames_=0;currentPeak_=0;
    if(file_.isEmpty() || !QFileInfo::exists(file_)) {state_="Selecione um audio";update();return;}
    state_="Lendo onda...";update();
    decoder_=new QAudioDecoder(this);
    if(!decoder_->isSupported()) {state_="Decodificador de audio indisponivel";decoder_->deleteLater();decoder_=nullptr;update();return;}
    decoder_->setSource(QUrl::fromLocalFile(file_));
    connect(decoder_,&QAudioDecoder::bufferReady,this,[this]{acceptBuffer();});
    connect(decoder_,&QAudioDecoder::finished,this,[this]{finish();});
    connect(decoder_,qOverload<QAudioDecoder::Error>(&QAudioDecoder::error),this,[this](QAudioDecoder::Error){
        state_="Nao foi possivel ler a onda";
        if(decoder_){decoder_->disconnect(this);decoder_->deleteLater();decoder_=nullptr;}
        update();
    });
    decoder_->start();
}
void WaveformView::acceptBuffer() {
    if(!decoder_)return;
    QAudioBuffer buf=decoder_->read();if(!buf.isValid() || buf.frameCount()<=0)return;
    const auto format=buf.format();
    const int channels=format.channelCount(),rate=format.sampleRate(),bps=format.bytesPerSample();
    if(channels<1 || rate<8000 || bps<1 || format.sampleFormat()==QAudioFormat::Unknown)return;
    if(sampleRate_==0){sampleRate_=rate;binFrames_=qMax(1,rate/60);}
    if(sampleRate_!=rate)return;
    const char* p=buf.constData<char>();
    for(int i=0;i<buf.frameCount();++i){
        const char* row=p+size_t(i)*size_t(channels)*size_t(bps);
        float mx=0;
        for(int ch=0;ch<channels;++ch)mx=std::max(mx,std::abs(sampleAt(row+ch*bps,format.sampleFormat())));
        currentPeak_=std::max(currentPeak_,mx);++currentBinFrames_;++frameCount_;
        if(currentBinFrames_>=binFrames_){peaks_.append(currentPeak_);currentPeak_=0;currentBinFrames_=0;}
    }
    // Limite operacional de 30 min para evitar ocupar RAM com arquivos enormes.
    if(frameCount_>qint64(sampleRate_)*1800){
        state_="Onda limitada aos primeiros 30 minutos";
        if(currentBinFrames_)peaks_.append(currentPeak_);
        decoder_->disconnect(this);decoder_->stop();decoder_->deleteLater();decoder_=nullptr;
        durationMs_=frameCount_*1000/sampleRate_;update();
    } else if(peaks_.size()%40==0)update();
}
void WaveformView::finish() {
    if(currentBinFrames_)peaks_.append(currentPeak_);
    if(sampleRate_)durationMs_=frameCount_*1000/sampleRate_;
    if(decoder_){decoder_->deleteLater();decoder_=nullptr;}
    state_=peaks_.isEmpty()?"Sem dados de onda":"";update();
}
void WaveformView::setPlayhead(qint64 ms) {if(playheadMs_==ms)return;playheadMs_=ms;update();}
void WaveformView::paintEvent(QPaintEvent*) {
    QPainter p(this);p.setRenderHint(QPainter::Antialiasing,false);
    p.fillRect(rect(),QColor("#192637"));
    p.setPen(QColor("#395066"));p.drawLine(0,height()/2,width(),height()/2);
    if(peaks_.isEmpty()) {p.setPen(QColor("#91a9bd"));p.drawText(rect(),Qt::AlignCenter,state_);return;}
    const int h=height()/2-5;
    p.setPen(QPen(QColor("#52c9bd"),1));
    for(int x=0;x<width();++x){
        int begin=int(double(x)*peaks_.size()/qMax(1,width()));
        int end=int(double(x+1)*peaks_.size()/qMax(1,width()));
        end=qMax(begin+1,end);float pk=0;
        for(int k=begin;k<qMin(end,peaks_.size());++k)pk=qMax(pk,peaks_[k]);
        const int range=int(pk*h);
        p.drawLine(x,height()/2-range,x,height()/2+range);
    }
    if(durationMs_>0){
        const int x=qBound(0,int(double(playheadMs_)/durationMs_*width()),width()-1);
        p.setPen(QPen(QColor("#ffbd62"),2));p.drawLine(x,0,x,height());
    }
    if(!state_.isEmpty()) {p.setPen(Qt::white);p.drawText(5,12,state_);}
}
void WaveformView::mousePressEvent(QMouseEvent* event) {
    if(!peaks_.isEmpty() && durationMs_>0 && seek_) {
        const qint64 pos=qBound<qint64>(0,qint64(event->position().x()*durationMs_/qMax(1,width())),durationMs_);
        seek_(pos);setPlayhead(pos);
    }
    QWidget::mousePressEvent(event);
}
