#pragma once
#include "refrain_suggestion.hpp"
#include "refrain_fade.hpp"
#include "marker_wave_clock.hpp"
#include <QAudioDecoder>
#include <QAudioBuffer>
#include <QAudioFormat>
#include <QCryptographicHash>
#include <QDataStream>
#include <QDateTime>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>
#include <QVector>
#include <atomic>
#include <memory>
#include <cmath>
#include <algorithm>
namespace catarina::refrain {
inline QString key(const QString& path){return "biblioteca/refrains/"+QString::fromLatin1(QCryptographicHash::hash(QUrl::fromLocalFile(path).toLocalFile().toUtf8(),QCryptographicHash::Sha1).toHex());}
inline QString stamp(const QString& path){const QFileInfo f(path);if(!f.isFile())return {};return QString::fromLatin1(QCryptographicHash::hash((f.absoluteFilePath()+"\n"+QString::number(f.size())+"\n"+QString::number(f.lastModified().toMSecsSinceEpoch())).toUtf8(),QCryptographicHash::Sha256).toHex());}
inline QString waveFile(const QString& signature){return QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)).filePath("CacheOndaRefrao/"+signature+".bin");}
struct Wave {qint64 duration=0;QVector<float> left,right;};
inline Wave readWave(const QString& signature){
    Wave w;if(signature.isEmpty())return w;QFile f(waveFile(signature));if(!f.open(QIODevice::ReadOnly)||f.size()<16||f.size()>600016)return w;
    QDataStream s(&f);quint32 magic=0,n=0;s>>magic>>w.duration>>n;
    if(magic!=0x43575231||n==0||n>288000||f.size()!=16+2*qint64(n)||w.duration<=0||w.duration>7200000)return {};
    const auto raw=f.read(2*qint64(n));if(raw.size()!=2*qint64(n))return {};
    w.left.resize(n);w.right.resize(n);for(qsizetype i=0;i<n;++i){w.left[i]=quint8(raw[2*i])/255.f;w.right[i]=quint8(raw[2*i+1])/255.f;}return w;
}
inline void writeWave(const QString& signature,const Wave& w){
    if(signature.isEmpty()||w.left.isEmpty()||w.left.size()!=w.right.size()||w.left.size()>288000)return;
    const auto path=waveFile(signature);if(!QDir().mkpath(QFileInfo(path).absolutePath()))return;
    QSaveFile f(path);if(!f.open(QIODevice::WriteOnly))return;
    QDataStream s(&f);s<<quint32(0x43575231)<<w.duration<<quint32(w.left.size());
    QByteArray raw;raw.resize(w.left.size()*2);for(qsizetype i=0;i<w.left.size();++i){raw[2*i]=char(std::clamp(w.left[i],0.f,1.f)*255);raw[2*i+1]=char(std::clamp(w.right[i],0.f,1.f)*255);}
    if(s.status()==QDataStream::Ok&&f.write(raw)==raw.size())f.commit();
}
inline std::optional<RefrainRange> saved(const QString& path){
    QSettings s;const auto k=key(path);const auto a=s.value(k,-1).toLongLong();
    if(a>=0){const auto b=s.value(k+"_end",-1).toLongLong();return RefrainRange{a,b>a?b:a+1000LL*std::clamp(s.value("biblioteca/refrainDurationSeconds",15).toInt(),5,60)};}
    if(s.value(k+"_disabled",false).toBool())return std::nullopt;
    const auto sig=stamp(path);if(sig.isEmpty()||s.value(k+"_auto_stamp").toString()!=sig)return std::nullopt;
    const auto start=s.value(k+"_auto_in",-1).toLongLong(),end=s.value(k+"_auto_out",-1).toLongLong();
    if(start<0||end<=start)return std::nullopt;return RefrainRange{start,end};
}
inline float sample(const QAudioBuffer& b,const QAudioFormat& fmt,qsizetype frame,int channel){
    const auto off=frame*fmt.channelCount()+std::min(channel,fmt.channelCount()-1);float v=0;
    switch(fmt.sampleFormat()){
    case QAudioFormat::UInt8:v=(float(b.constData<quint8>()[off])-128.f)/128.f;break;
    case QAudioFormat::Int16:v=float(b.constData<qint16>()[off])/32768.f;break;
    case QAudioFormat::Int32:v=float(double(b.constData<qint32>()[off])/2147483648.);break;
    case QAudioFormat::Float:v=b.constData<float>()[off];break;
    default:break;}
    return std::isfinite(v)?std::clamp(v,-1.f,1.f):0.f;
}
struct Result {QString signature,error,clip; qint64 duration=0,clipMs=0;std::optional<RefrainRange> range;bool complete=false;};
inline QString clipPath(const QString& path,const QString& signature,const RefrainRange& range,const QString& folder){
    QString name=QFileInfo(path).completeBaseName().left(90);
    for(const QChar ch:QString("<>:\\|?*/\""))name.replace(ch,QChar('_'));
    return QDir(folder).filePath("REFRAO - "+name+" - "+signature.left(12)+"-"+QString::number(qint64(range.startMs))+"-"+QString::number(qint64(range.endMs))+"-F1.wav");
}
// Only reuse WAVs produced by this module, and only if their fixed PCM header is valid.
inline qint64 cachedClipMs(const QString& path){
    QFile f(path);if(!f.open(QIODevice::ReadOnly)||f.size()<44)return 0;
    QDataStream s(&f);s.setByteOrder(QDataStream::LittleEndian);char magic[4];
    auto tag=[&](const char* t){return s.readRawData(magic,4)==4&&QByteArray(magic,4)==QByteArray(t,4);};
    quint32 total=0,fmtSize=0,rate=0,bytesPerSec=0,data=0;quint16 fmt=0,channels=0,align=0,bits=0;
    if(!tag("RIFF"))return 0;s>>total;if(!tag("WAVE")||!tag("fmt "))return 0;
    s>>fmtSize>>fmt>>channels>>rate>>bytesPerSec>>align>>bits;if(!tag("data"))return 0;s>>data;
    if(s.status()!=QDataStream::Ok||fmtSize!=16||fmt!=1||channels!=2||rate==0||rate>192000||bytesPerSec!=rate*4||align!=4||bits!=16||data%4||f.size()!=44+qint64(data)||total!=36+data)return 0;
    return qint64(data/4)*1000/rate;
}

inline std::optional<Result> cachedResult(const QString& path,const RefrainRange& range,const QString& folder){
    if(range.startMs<0||range.endMs<=range.startMs||range.endMs-range.startMs>60000)return std::nullopt;
    Result r;r.signature=stamp(path);if(r.signature.isEmpty())return std::nullopt;
    r.clip=clipPath(path,r.signature,range,folder);r.clipMs=cachedClipMs(r.clip);
    if(r.clipMs<=0||std::abs(r.clipMs-(range.endMs-range.startMs))>100)return std::nullopt;
    r.complete=true;return r;
}
// Executada em thread de baixa prioridade, sem QAudioOutput ou player AR.
inline Result decode(const QString& path,int seconds,std::optional<RefrainRange> clipRange,const QString& clipDir,const std::shared_ptr<std::atomic_bool>& cancel,const QString& requestedSignature){
    Result result;result.signature=stamp(path);if(result.signature.isEmpty()||result.signature!=requestedSignature){result.error="Arquivo ausente ou alterado.";return result;}
    if(clipRange&&(clipRange->startMs<0||clipRange->endMs<=clipRange->startMs||clipRange->endMs-clipRange->startMs>60000)){result.error="O trecho deve ter até 60 segundos.";return result;}
    if(clipRange){
        const auto target=clipPath(path,result.signature,*clipRange,clipDir);
        const auto duration=cachedClipMs(target);
        if(duration>0&&std::abs(duration-(clipRange->endMs-clipRange->startMs))<=100){result.clip=target;result.clipMs=duration;result.complete=true;return result;}
    }
    QAudioDecoder decoder;QEventLoop loop;QTimer deadline,poll;deadline.setSingleShot(true);poll.setInterval(100);
    MarkerWaveClock clock;Wave wave;std::vector<RefrainFeature> features;std::vector<int> counts;std::vector<double> squares;
    float previous=0;double envelope=0;QByteArray pcm;int pcmRate=0;bool finished=false,limit=false;qint64 expected=0;
    QObject::connect(&decoder,&QAudioDecoder::durationChanged,&loop,[&](qint64 duration){if(duration>0)expected=duration;});
    QObject::connect(&deadline,&QTimer::timeout,&loop,[&]{result.error="Tempo limite do decodificador.";loop.quit();});
    QObject::connect(&poll,&QTimer::timeout,&loop,[&]{if(cancel->load()){result.error="Cancelado.";loop.quit();}});
    QObject::connect(&decoder,&QAudioDecoder::finished,&loop,[&]{finished=true;loop.quit();});
    QObject::connect(&decoder,static_cast<void(QAudioDecoder::*)(QAudioDecoder::Error)>(&QAudioDecoder::error),&loop,[&](QAudioDecoder::Error){result.error=decoder.errorString();if(result.error.isEmpty())result.error="Falha na decodificação.";loop.quit();});
    QObject::connect(&decoder,&QAudioDecoder::bufferReady,&loop,[&]{
        if(cancel->load()){result.error="Cancelado.";loop.quit();return;}
        const auto b=decoder.read();const auto fmt=b.format();const int rate=fmt.sampleRate();if(!b.isValid()||rate<=0||fmt.channelCount()<=0)return;
        if(rate>192000||fmt.sampleFormat()==QAudioFormat::Unknown){result.error="Formato PCM não suportado.";loop.quit();return;}
        const auto base=clock.append(b.frameCount(),rate);const auto count=b.frameCount();
        if(clipRange){
            if(pcmRate&&pcmRate!=rate){result.error="Taxa de amostragem variável.";loop.quit();return;}pcmRate=rate;
            // Skip whole buffers and samples outside the requested clip. Decode
            // sequentially (QAudioDecoder has no seek), but copy only the region.
            const auto first=catarina::refrain::frameAtOrAfter(clipRange->startMs,base,rate,count);
            const auto last=catarina::refrain::frameAtOrAfter(clipRange->endMs,base,rate,count);
            const auto old=pcm.size();pcm.resize(old+qsizetype(last-first)*4);
            auto* dst=pcm.data()+old;
            for(qint64 i=first;i<last;++i){
                for(int c=0;c<2;++c){const auto x=qint16(std::clamp(std::lround(sample(b,fmt,qsizetype(i),c)*32767.),-32768L,32767L));*dst++=char(quint16(x)&255);*dst++=char(quint16(x)>>8);}
            }
            if(last<count){limit=true;loop.quit();}
        }else{
            const auto stride=std::max<qsizetype>(1,rate/2000);
            for(qsizetype i=0;i<count;i+=stride){const auto ms=base/1000+qint64(i)*1000/rate;
                if(ms>=720000){result.error="Música acima do limite de 12 minutos da análise automática.";loop.quit();return;}
                const float l=sample(b,fmt,i,0),r=sample(b,fmt,i,1),x=(std::abs(l)+std::abs(r))*.5f;
                const auto bin=int(ms/25),sec=int(ms/1000);
                if(bin>=wave.left.size()){wave.left.resize(bin+1);wave.right.resize(bin+1);}
                wave.left[bin]=std::max(wave.left[bin],std::abs(l));wave.right[bin]=std::max(wave.right[bin],std::abs(r));
                if(sec>=int(features.size())){features.resize(sec+1);counts.resize(sec+1);squares.resize(sec+1);}
                auto& f=features[sec];++counts[sec];squares[sec]+=x*x;f.peak=std::max(f.peak,double(x));f.motion+=std::abs(x-previous);previous=x;
                const auto old=envelope;envelope=.98*envelope+.02*x;f.pulse+=std::abs(envelope-old)*50;
            }
        }
    });
    if(cancel->load()){result.error="Cancelado.";return result;}
    decoder.setSource(QUrl::fromLocalFile(path));deadline.start(90000);poll.start();decoder.start();if(!finished&&!limit&&result.error.isEmpty())loop.exec();if(decoder.duration()>0)expected=decoder.duration();decoder.stop();
    if(cancel->load()){result.error="Cancelado.";return result;}if(!result.error.isEmpty())return result;
    if(stamp(path)!=result.signature){result.error="Arquivo alterado durante análise.";return result;}
    result.duration=clock.elapsedUs()/1000;
    if(clipRange){
        if((!finished&&!limit)||pcmRate<=0||pcm.isEmpty()){result.error="Trecho indisponível.";return result;}
        result.clipMs=qint64(pcm.size()/4)*1000/pcmRate;
        if(result.clipMs+100<clipRange->endMs-clipRange->startMs&&(!finished||expected<=0||clipRange->startMs+result.clipMs+100<expected)){result.error="Trecho incompleto; revise os marcadores.";return result;}
        if(!QDir().mkpath(clipDir)){result.error="Pasta de refrões indisponível.";return result;}
        const auto target=clipPath(path,result.signature,*clipRange,clipDir);
        // Apply only to the new standalone clip. Never alter the source music or an already scheduled WAV.
        const qint64 frames=pcm.size()/4;
        const qint64 attack=std::min<qint64>(pcmRate*fadeInMs/1000,frames/4);
        const qint64 release=std::min<qint64>(pcmRate*fadeOutMs/1000,frames/2);
        for(qint64 i=0;i<frames;++i){
            if(i>attack&&i<frames-1-release)continue;
            for(int c=0;c<2;++c){const auto off=4*i+2*c;
                const quint16 raw=quint16(quint8(pcm.at(off)))|(quint16(quint8(pcm.at(off+1)))<<8);
                const auto signedValue=raw>=32768?int(raw)-65536:int(raw);
                const auto faded=quint16(fadeSample(qint16(signedValue),i,frames,pcmRate));
                pcm[off]=char(faded&255);pcm[off+1]=char(faded>>8);
            }
        }
        if(cancel->load()){result.error="Cancelado.";return result;}
        QSaveFile out(target);if(!out.open(QIODevice::WriteOnly)){result.error="Não foi possível gravar WAV.";return result;}
        QDataStream s(&out);s.setByteOrder(QDataStream::LittleEndian);s.writeRawData("RIFF",4);s<<quint32(36+pcm.size());s.writeRawData("WAVEfmt ",8);s<<quint32(16)<<quint16(1)<<quint16(2)<<quint32(pcmRate)<<quint32(pcmRate*4)<<quint16(4)<<quint16(16);s.writeRawData("data",4);s<<quint32(pcm.size());
        if(s.status()!=QDataStream::Ok||out.write(pcm)!=pcm.size()||!out.commit()){result.error="Falha ao salvar WAV.";return result;}
        result.clip=target;result.complete=true;return result;
    }
    if(!finished||wave.left.isEmpty()||result.duration<=0){result.error="Análise incompleta.";return result;}
    // Reject incomplete decoder output if it reported a longer duration.
    if(expected>0&&result.duration+1500<expected){result.error="Decodificação incompleta.";return result;}
    wave.duration=result.duration;writeWave(result.signature,wave);
    for(std::size_t i=0;i<features.size();++i){const auto n=std::max(1,counts[i]);features[i].rms=std::sqrt(squares[i]/n);features[i].motion/=n;features[i].pulse/=n;}
    if(!features.empty()&&result.duration%1000<500)features.pop_back();
    result.range=suggestRefrain(features,seconds);result.complete=true;return result;
}
}
