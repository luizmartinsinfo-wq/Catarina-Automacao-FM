#pragma once
// Isolated FFmpeg decoder + Qt PCM output. No offline cache; no changes to other decks.
#include "live_stream_fx.hpp"
#include "audio_processing.hpp"
#include "stream_sources.hpp"
#include <QAudioSink>
#include <QAudioDevice>
#include <QAudioFormat>
#include <QElapsedTimer>
#include <QIODevice>
#include <QProcess>
#include <QSettings>
#include <QTimer>
#include <QUrl>
#include <QByteArray>
#include <cstring>
#include <array>
#include <utility>
#include <QJsonObject>
#include <cmath>
namespace catarina::livestream {
inline QString key(const QString& url){return streamsources::key(url);}
inline livefx::Profile load(const QString& url,const QSettings& s){const auto k=key(url);livefx::Profile p;p.enabled=s.value(k+"enabled",false).toBool();p.automatic=s.value(k+"automatic",true).toBool();p.compress=s.value(k+"compress",true).toBool();p.target=s.value(k+"target",-9).toInt();p.style=s.value(k+"style",2).toInt();p.gain=s.value(k+"gain",0).toDouble();p.retries=s.value(k+"retries",1).toInt();p.silenceSeconds=s.value(k+"silence",30).toInt();return livefx::sanitize(p);}
inline void save(const QString& url,QSettings& s,livefx::Profile p){p=livefx::sanitize(p);const auto k=key(url);s.setValue(k+"enabled",p.enabled);s.setValue(k+"automatic",p.automatic);s.setValue(k+"compress",p.compress);s.setValue(k+"target",p.target);s.setValue(k+"style",p.style);s.setValue(k+"gain",p.gain);s.setValue(k+"retries",p.retries);s.setValue(k+"silence",p.silenceSeconds);}
class Session final : public QObject {
    livefx::Profile profile_;livefx::Processor fx_;QProcess* proc_;QAudioSink* sink_=nullptr;QIODevice* output_=nullptr;QTimer timer_;QElapsedTimer clock_;qint64 lastData_=0,lastWrite_=0;QByteArray raw_,pcm_;QString fault_;QByteArray decoderErrors_;bool stopped_=false,started_=false;double master_=1.;
    double vuRms_[2]={0,0},vuPeak_[2]={0,0};qint64 vuAt_=-100000;
    void measureWritten(const char* bytes,qint64 size){
        const auto frames=size/4;if(frames<=0)return;
        double sums[2]={0,0},peaks[2]={0,0};qint64 count=0;
        const auto step=std::max<qint64>(1,frames/1600);
        for(qint64 i=0;i<frames;i+=step){
            for(int c=0;c<2;++c){
                std::int16_t sample=0;std::memcpy(&sample,bytes+i*4+c*2,2);
                const double value=sample/32768.;sums[c]+=value*value;peaks[c]=std::max(peaks[c],std::abs(value));
            }
            ++count;
        }
        for(int c=0;c<2;++c){vuRms_[c]=std::sqrt(sums[c]/count);vuPeak_[c]=peaks[c];}
        vuAt_=clock_.elapsed();
    }
    static constexpr int blockBytes=4800*4, capacity=48000*4*12;
    void fail(const QString& why){if(fault_.isEmpty())fault_=why;stop();}
    void ingest(){if(stopped_){proc_->readAllStandardOutput();return;}auto bytes=proc_->readAllStandardOutput();if(bytes.isEmpty())return;lastData_=clock_.elapsed();raw_+=bytes;if(raw_.size()+pcm_.size()>capacity){fail("buffer de streaming excedido");return;}}
    void pump(){if(stopped_)return;if(clock_.elapsed()-lastData_>15000){fail("sem dados de áudio por 15 s");return;}
        // Bound DSP work per tick and wait for real device capacity before writing.
        for(int count=0;count<3&&raw_.size()>=blockBytes&&pcm_.size()<blockBytes*4;++count){std::array<std::int16_t,9600> samples{};std::memcpy(samples.data(),raw_.constData(),blockBytes);raw_.remove(0,blockBytes);fx_.process(samples.data(),4800);pcm_.append(reinterpret_cast<const char*>(samples.data()),blockBytes);if(profile_.silenceSeconds&&fx_.silence()>=profile_.silenceSeconds){fail("silêncio prolongado na fonte");return;}}
        if(!output_)return;if(!started_&&pcm_.size()<blockBytes*2)return;
        const auto n=std::min<qint64>(pcm_.size(),sink_->bytesFree());const auto aligned=n-n%4;if(aligned>0){const auto written=output_->write(pcm_.constData(),aligned);if(written<0){fail("falha na saída PCM");return;}if(written>0){measureWritten(pcm_.constData(),written);pcm_.remove(0,written);lastWrite_=clock_.elapsed();started_=true;}}
        if(started_&&clock_.elapsed()-lastWrite_>15000)fail("saída PCM sem progresso");
    }
public:
    Session(livefx::Profile p,QObject* parent):QObject(parent),profile_(livefx::sanitize(p)),fx_(profile_),proc_(new QProcess(this)){
        connect(proc_,&QProcess::readyReadStandardOutput,this,[this]{ingest();});connect(proc_,&QProcess::readyReadStandardError,this,[this]{decoderErrors_+=proc_->readAllStandardError();if(decoderErrors_.size()>8192)decoderErrors_=decoderErrors_.right(8192);});
        connect(proc_,&QProcess::errorOccurred,this,[this](QProcess::ProcessError){if(!stopped_)fail("falha no decodificador FFmpeg");});
        connect(proc_,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),this,[this](int,QProcess::ExitStatus){if(!stopped_){decoderErrors_+=proc_->readAllStandardError();const auto lower=decoderErrors_.toLower();QString reason=QStringLiteral("fluxo FFmpeg encerrado");if(lower.contains("403"))reason+=QStringLiteral(" (HTTP 403)");else if(lower.contains("404"))reason+=QStringLiteral(" (HTTP 404)");else if(lower.contains("401"))reason+=QStringLiteral(" (HTTP 401)");else if(lower.contains("timed out"))reason+=QStringLiteral(" (tempo limite)");else if(lower.contains("invalid data"))reason+=QStringLiteral(" (formato inválido)");fail(reason);}});
        timer_.setInterval(20);connect(&timer_,&QTimer::timeout,this,[this]{pump();});
    }
    ~Session() override {stop();}
    void start(const QUrl& url,const QAudioDevice& device,double master){if(stopped_)return;const auto exe=processing::executable();if(exe.isEmpty()){fail("FFmpeg não encontrado");return;}
        QAudioFormat format;format.setSampleRate(48000);format.setChannelCount(2);format.setSampleFormat(QAudioFormat::Int16);
        if(device.isNull()||!device.isFormatSupported(format)){fail("saída selecionada não suporta PCM estéreo 48 kHz/16 bits");return;}
        sink_=new QAudioSink(device,format,this);sink_->setBufferSize(48000*4/5);setMaster(master);output_=sink_->start();if(!output_){fail("não foi possível abrir saída PCM");return;}
        connect(sink_,&QAudioSink::stateChanged,this,[this](decltype(std::declval<QAudioSink>().state()) state){if(!stopped_&&state==decltype(state)::StoppedState&&sink_->error()!=decltype(sink_->error())::NoError)fail("erro na placa de áudio");},Qt::QueuedConnection);
        clock_.start();lastData_=lastWrite_=0;timer_.start();proc_->setProgram(exe);proc_->setArguments({"-hide_banner","-loglevel","error","-nostdin","-rw_timeout","10000000","-re","-i",url.toString(QUrl::FullyEncoded),"-map","0:a:0","-vn","-sn","-dn","-ac","2","-ar","48000","-c:a","pcm_s16le","-f","s16le","pipe:1"});proc_->start();
    }
    void setMaster(double v){master_=std::clamp(v,0.,1.);if(sink_)sink_->setVolume(master_);}
    void stop(){if(stopped_)return;stopped_=true;timer_.stop();if(sink_)sink_->reset();output_=nullptr;if(proc_->state()!=QProcess::NotRunning)proc_->kill();raw_.clear();pcm_.clear();}
    // Kill without waiting on the AR/UI thread; destroy after child exit.
    void retire(){stop();if(proc_->state()==QProcess::NotRunning)deleteLater();else connect(proc_,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),this,[this]{deleteLater();});}
    bool playing()const{return !stopped_&&started_&&clock_.elapsed()-lastWrite_<3000;}
    QString error()const{return fault_;}
    QJsonObject vuReadings()const{
        if(!playing()||clock_.elapsed()-vuAt_>350||master_<=0.00001)return {};
        return {{"signal",true},{"l",vuRms_[0]*master_},{"r",vuRms_[1]*master_},
            {"pl",vuPeak_[0]*master_},{"pr",vuPeak_[1]*master_}};
    }
    QString meters()const{return QString("FX AO VIVO | Entrada %1 | Saída %2 LUFS-ST aprox. | AGC %3 dB").arg(fx_.input(),0,'f',1).arg(fx_.output(),0,'f',1).arg(fx_.gain(),0,'f',1);}
};
}
