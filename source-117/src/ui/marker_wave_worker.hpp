#pragma once
#include "refrain_audio.hpp"
#include <QProcess>
#include <QCoreApplication>
#include <QThreadPool>
#include <QThread>
#include <QElapsedTimer>
#include <QtEndian>
#include <QByteArray>
#include <QStringList>
namespace catarina::markerwave {
struct Job { std::atomic_bool cancel{false}; std::atomic<qint64> ms{0}; };
struct Result { catarina::refrain::Wave wave; QString error; };
inline QThreadPool* pool(){static QThreadPool p;static const bool ready=[](QThreadPool& q){q.setMaxThreadCount(1);q.setThreadPriority(QThread::LowPriority);return true;}(p);(void)ready;return &p;}
inline void append(catarina::refrain::Wave& w,qint64 ms,float l,float r){
    const auto bin=ms/25;if(bin<0||bin>=288000)return;
    if(bin>=w.left.size()){w.left.resize(bin+1);w.right.resize(bin+1);}
    w.left[bin]=std::max(w.left[bin],std::abs(l));w.right[bin]=std::max(w.right[bin],std::abs(r));
}
inline QString ffmpeg(){
#ifdef Q_OS_WIN
    const auto local=QDir(QCoreApplication::applicationDirPath()).filePath("ffmpeg.exe");
#else
    const auto local=QDir(QCoreApplication::applicationDirPath()).filePath("ffmpeg");
#endif
    if(QFileInfo(local).isFile())return local;
    auto path=QStandardPaths::findExecutable("ffmpeg");
#ifdef Q_OS_WIN
    if(path.isEmpty())for(const QString& candidate:QStringList{"C:/ffmpeg/bin/ffmpeg.exe","C:/Program Files/ffmpeg/bin/ffmpeg.exe","C:/msys64/mingw64/bin/ffmpeg.exe"}){if(QFileInfo(candidate).isFile()){path=candidate;break;}}
#endif
    return path;
}
inline Result fast(const QString& path,const QString& exe,const std::shared_ptr<Job>& job){
    Result r;QProcess p;p.setStandardErrorFile(QProcess::nullDevice());
    p.start(exe,{"-nostdin","-v","error","-threads","1","-filter_threads","1","-i",path,"-map","0:a:0","-vn","-sn","-dn","-t","7201","-ac","2","-ar","24000","-f","s16le","pipe:1"});
    if(!p.waitForStarted(3000)){r.error="FFmpeg indisponível";return r;}
    QElapsedTimer timer;timer.start();QByteArray rest;qint64 frames=0;
    auto consume=[&]{rest+=p.readAllStandardOutput();const auto usable=rest.size()/4*4;
        const auto* bytes=reinterpret_cast<const uchar*>(rest.constData());
        for(qsizetype i=0;i<usable;i+=4,++frames){if(frames%4!=0)continue;
            append(r.wave,frames/24,float(qFromLittleEndian<qint16>(bytes+i))/32768.f,float(qFromLittleEndian<qint16>(bytes+i+2))/32768.f);}
        rest.remove(0,usable);job->ms.store(frames/24);};
    while(p.state()!=QProcess::NotRunning){
        if(job->cancel.load()||timer.elapsed()>120000){p.kill();p.waitForFinished(2000);r.error="Análise cancelada ou tempo limite";return r;}
        p.waitForReadyRead(100);consume();
    }
    consume();r.wave.duration=frames/24;
    if(p.exitStatus()!=QProcess::NormalExit||p.exitCode()!=0||r.wave.left.isEmpty()||r.wave.duration>7200000){r.error="FFmpeg: análise incompleta ou acima de 2 horas";r.wave={};}
    return r;
}
inline Result qtDecode(const QString& path,const std::shared_ptr<Job>& job){
    Result r;QAudioDecoder d;QEventLoop loop;QTimer poll,deadline;poll.setInterval(100);deadline.setSingleShot(true);
    catarina::MarkerWaveClock clock;bool finished=false;qint64 expected=0;
    QObject::connect(&d,&QAudioDecoder::durationChanged,&loop,[&](qint64 ms){if(ms>0)expected=ms;});
    QObject::connect(&d,&QAudioDecoder::bufferReady,&loop,[&]{
        if(job->cancel.load()){loop.quit();return;}
        const auto b=d.read();const auto fmt=b.format();const int rate=fmt.sampleRate();if(!b.isValid()||rate<=0||fmt.channelCount()<=0)return;
        if(fmt.sampleFormat()==QAudioFormat::Unknown||rate>192000){r.error="Formato PCM não suportado";loop.quit();return;}
        const auto base=clock.append(b.frameCount(),rate);const auto stride=std::max<qsizetype>(1,rate/400);
        for(qsizetype f=0;f<b.frameCount();f+=stride)append(r.wave,base/1000+qint64(f)*1000/rate,catarina::refrain::sample(b,fmt,f,0),catarina::refrain::sample(b,fmt,f,1));
        job->ms.store(clock.elapsedUs()/1000);if(clock.elapsedUs()/1000>7200000){r.error="Áudio acima de 2 horas";loop.quit();}
    });
    QObject::connect(&d,&QAudioDecoder::finished,&loop,[&]{finished=true;loop.quit();});
    QObject::connect(&d,static_cast<void(QAudioDecoder::*)(QAudioDecoder::Error)>(&QAudioDecoder::error),&loop,[&](QAudioDecoder::Error){r.error=d.errorString();if(r.error.isEmpty())r.error="Erro do decodificador";loop.quit();});
    QObject::connect(&poll,&QTimer::timeout,&loop,[&]{if(job->cancel.load())loop.quit();});
    QObject::connect(&deadline,&QTimer::timeout,&loop,[&]{r.error="Tempo limite da análise";loop.quit();});
    if(job->cancel.load())return r;
    d.setSource(QUrl::fromLocalFile(path));poll.start();deadline.start(600000);d.start();if(!finished&&r.error.isEmpty())loop.exec();d.stop();
    r.wave.duration=clock.elapsedUs()/1000;
    if(!finished||r.wave.left.isEmpty()||job->cancel.load()||(expected>0&&r.wave.duration+1000<expected)||!r.error.isEmpty()){if(r.error.isEmpty())r.error="Análise incompleta";r.wave={};}
    return r;
}
inline Result decode(const QString& path,const QString& signature,qint64 expected,const std::shared_ptr<Job>& job){
    if(job->cancel.load()||signature.isEmpty()||catarina::refrain::stamp(path)!=signature)return {{},"Arquivo alterado ou indisponível"};
    auto valid=[&](const Result& r){return r.error.isEmpty()&&!r.wave.left.isEmpty()&&r.wave.duration>0&&r.wave.duration<=7200000&&(expected<=0||r.wave.duration+1000>=expected);};
    if(expected>7200000)return {{},"Áudio acima de 2 horas"};
    Result r;const auto exe=ffmpeg();if(!exe.isEmpty())r=fast(path,exe,job);
    if(!valid(r)&&!job->cancel.load()){job->ms.store(0);r=qtDecode(path,job);}
    if(job->cancel.load()||catarina::refrain::stamp(path)!=signature)return {{},"Análise cancelada ou arquivo alterado"};
    if(!valid(r))return {{},r.error.isEmpty()?QStringLiteral("Análise incompleta"):r.error};
    catarina::refrain::writeWave(signature,r.wave);return r;
}
}
