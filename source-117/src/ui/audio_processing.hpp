#pragma once
// REV6.14.6D: offline processing; no DSP or external process on the AR thread.
#include "file_preferences.hpp"
#include "stamp_audio.hpp"
#include <QCoreApplication>
#include <QDateTime>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QMutex>
#include <QMutexLocker>
#include <QProcess>
#include <QStandardPaths>
#include <QThreadPool>
#include <QThread>
#include <QTemporaryDir>
#include <QStorageInfo>
#include <QHash>
#include <QSet>
#include <QRegularExpression>
#include <QSaveFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <atomic>
#include <algorithm>
#include <QFile>
#include <QCryptographicHash>
#include <cmath>
#include <utility>
#include <memory>
namespace catarina::processing {
struct Profile {bool normalize=false,compress=false;int target=-16,style=1;bool onlyBoost=false;double gain=0;QString origin="Padrão",gainOrigin="Padrão";bool folderWins=false,bypass=false;bool active()const{return !bypass&&(normalize||compress||std::abs(gain)>0.01);}};
inline QString clean(const QString& p){return QDir::cleanPath(QFileInfo(p).absoluteFilePath());}
inline QString folderKey(const QString& p){return fileprefs::key(p)+"folder_fx/";}
inline QString ttsFolder(const QSettings& s){return s.value("tts_bridge/pasta_audios",QDir(QStandardPaths::writableLocation(QStandardPaths::MusicLocation)).filePath("CATARINA_FM/TTS_GERADOS")).toString();}
inline Profile profile(const QString& path,const QSettings& s,bool ignoreIndividualOriginal=false){
    Profile p;const auto k=fileprefs::key(path);
    // Explicit original is an escape hatch even in a priority folder. Legacy off = direct gain.
    if(!ignoreIndividualOriginal&&s.value(k+"fx_mode","inherit").toString()=="bypass"){p.bypass=true;p.origin=p.gainOrigin="Original (individual)";return p;}
    QString dir=QFileInfo(path).absolutePath();
    for(int n=0;n<64&&!dir.isEmpty();++n){
        const auto f=folderKey(dir);if(s.contains(f+"mode")){
            const auto m=s.value(f+"mode").toString();p.normalize=m=="on"||m=="up";p.onlyBoost=m=="up";
            p.compress=p.normalize?s.value(f+"compress",true).toBool():m=="gain"&&s.value(f+"gain_compress",false).toBool();
            p.target=s.value(f+"target",-16).toInt();p.style=s.value(f+"style",1).toInt();p.gain=(p.normalize||m=="gain")?s.value(f+"gain_db",0).toDouble():0;
            p.folderWins=s.value(f+"force_files",false).toBool();p.origin=p.gainOrigin="Pasta: "+QDir(dir).dirName();
            if(m=="off"&&p.folderWins){p.bypass=true;p.origin="Original — "+p.origin;}break;}
        if(clean(dir).compare(clean(ttsFolder(s)),Qt::CaseInsensitive)==0&&s.value("tts_fx/auto_normalize_playback",false).toBool()){p.normalize=true;p.compress=true;p.style=3;p.target=-14;p.origin="TTS automático";break;}
        const auto parent=QFileInfo(dir).absolutePath();if(parent==dir)break;dir=parent;
    }
    if(!p.folderWins){
        const auto mode=s.value(k+"fx_mode","inherit").toString();
        if(mode=="off"||mode=="gain"){p.normalize=false;p.compress=mode=="gain"&&s.value(k+"fx_gain_compress",false).toBool();p.onlyBoost=false;p.style=s.value(k+"fx_style",1).toInt();p.origin="Individual (ganho direto)";}
        else if(mode=="on"||mode=="up"){p.normalize=true;p.onlyBoost=mode=="up";p.compress=s.value(k+"fx_compress",true).toBool();p.target=s.value(k+"fx_target",-16).toInt();p.style=s.value(k+"fx_style",1).toInt();p.origin="Individual";}
        const auto old=fileprefs::volumePercent(path,s);
        if(s.contains(k+"gain_db")){p.gain=s.value(k+"gain_db").toDouble();p.gainOrigin="Individual";}
        else if(old!=100&&old>0){p.gain=20.0*std::log10(old/100.0);p.gainOrigin="Individual (legado)";}
    }
    p.target=std::clamp(p.target,-23,-8);p.style=std::clamp(p.style,0,4);
    if(!std::isfinite(p.gain))p.gain=0;
    p.gain=std::clamp(p.gain,-60.,60.);
    return p;
}
inline double finalTarget(const Profile& p){return p.target;} // Normalization reference only. Manual gain is always applied afterwards.
inline QString describe(const Profile& p){if(p.bypass)return p.origin+" | SEM GANHO / SEM TRATAMENTO | 0 dB";return QString("%1%2 | %3 | Ganho %4 dB (%5)").arg(p.origin).arg(p.folderWins?" [prioridade da pasta]":"").arg(p.normalize?QString("Base %1 LUFS%2; ganho aplicado depois").arg(finalTarget(p),0,'f',1).arg(p.onlyBoost?" (somente aumentar)":""):QString("Ganho direto / sem normalização")).arg(p.gain,0,'f',1).arg(p.gainOrigin);}
inline int fallbackVolume(const QString& path,const QSettings& s){
    const auto p=profile(path,s);if(p.bypass)return 100;
    if(fileprefs::volumePercent(path,s)==0)return 0;
    // QAudioOutput cannot amplify beyond unity. Negative trim remains useful while pending.
    return std::clamp(int(std::lround(100*std::pow(10.,std::min(0.,p.gain)/20.))),0,100);
}
inline QString executable(){
    const QDir app(QCoreApplication::applicationDirPath());
    for(const QString& relative:QStringList{"ffmpeg.exe","ffmpeg/bin/ffmpeg.exe","bin/ffmpeg.exe","ffmpeg"}){const auto local=app.filePath(relative);if(QFileInfo(local).isFile())return local;}
    auto exe=QStandardPaths::findExecutable("ffmpeg.exe");if(exe.isEmpty())exe=QStandardPaths::findExecutable("ffmpeg");
#ifdef Q_OS_WIN
    if(exe.isEmpty())for(const QString& p:QStringList{"C:/ffmpeg/bin/ffmpeg.exe","C:/Program Files/ffmpeg/bin/ffmpeg.exe","C:/msys64/mingw64/bin/ffmpeg.exe"})if(QFileInfo(p).isFile()){exe=p;break;}
#endif
    return exe;
}
inline QString directory(){return QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)).filePath("CacheAudioProcessadoD1");}
// Only called after the existing exclusive application lock, before any player is constructed.
// Never evict on the AR thread or while another Catarina instance can use the same cache.
inline void cleanCacheBeforePlayback(){
    QDir cache(directory());if(!cache.exists())return;
    const QRegularExpression generated(R"(^[0-9a-f]{64}\.wav$)");
    const auto entries=cache.entryInfoList(QStringList{"*.wav"},QDir::Files|QDir::NoSymLinks,QDir::Time|QDir::Reversed);
    qint64 total=0;for(const auto& f:entries)if(generated.match(f.fileName()).hasMatch())total+=f.size();
    constexpr qint64 GiB=1024LL*1024*1024;
    const QStorageInfo space(cache.absolutePath());const bool low=space.isValid()&&space.isReady()&&space.bytesAvailable()>=0&&space.bytesAvailable()<2*GiB;
    if(total<=12*GiB&&!low)return;
    qint64 toFree=low?2*GiB-space.bytesAvailable():0;
    for(const auto& f:entries){if(total<=10*GiB&&toFree<=0)break;if(!generated.match(f.fileName()).hasMatch())continue;
        if(QFile::remove(f.absoluteFilePath())){total-=f.size();toFree-=f.size();QFile::remove(f.absoluteFilePath()+".json");}}
}
inline bool isProcessedFile(const QString& path){return !path.isEmpty()&&path.startsWith(directory()+"/",Qt::CaseInsensitive)&&path.endsWith(".wav",Qt::CaseInsensitive);}
struct Job {QString original,source,signature,sourceSignature,target;Profile fx;};
inline Job job(const QString& path,const QString& source,const QSettings& s){
    Job j;j.original=path;j.source=source;j.fx=profile(path,s);if(!j.fx.active()||fileprefs::volumePercent(path,s)==0)return j;
    j.signature=refrain::stamp(path);j.sourceSignature=source==path?j.signature:refrain::stamp(source);if(j.signature.isEmpty()||j.sourceSignature.isEmpty())return j;
    const auto material=QString("D1-R149C|%1|%2|%3|%4|%5|%6|%7|%8").arg(j.signature,j.sourceSignature).arg(j.fx.normalize).arg(j.fx.compress).arg(j.fx.target).arg(j.fx.gain,0,'f',2).arg(j.fx.style).arg(j.fx.onlyBoost);
    j.target=QDir(directory()).filePath(QString::fromLatin1(QCryptographicHash::hash(material.toUtf8(),QCryptographicHash::Sha256).toHex())+".wav");return j;
}
inline bool ready(const Job& j){return !j.target.isEmpty()&&QFileInfo(j.target).size()>44;}
inline QString filter(const Profile& p){
    QStringList f{"aformat=channel_layouts=stereo","ebur128@input=framelog=verbose"};
    if(p.compress){
        switch(p.style){
        case 0:f<<"acompressor=threshold=0.18:ratio=1.8:attack=15:release=180:makeup=1";break;
        case 2:f<<"acompressor=threshold=0.07:ratio=3.5:attack=6:release=120:makeup=1.8";break;
        case 3:f<<"acompressor=threshold=0.06:ratio=4:attack=5:release=100:makeup=2";break;
        case 4:f<<"aresample=48000,highpass=f=65,equalizer=f=180:t=q:w=0.9:g=1.8,equalizer=f=2800:t=q:w=1.0:g=2.5"
            <<"acrossover=split='250 3500':order=4th:precision=double[low][mid][high];[low]acompressor=threshold=0.08:ratio=3:attack=12:release=180:makeup=1.6[l];[mid]acompressor=threshold=0.06:ratio=4:attack=5:release=110:makeup=2[m];[high]acompressor=threshold=0.05:ratio=3:attack=3:release=80:makeup=1.6[h];[l][m][h]amix=inputs=3:normalize=0:duration=first"
            <<"acompressor=threshold=0.1:ratio=4.5:attack=5:release=100:makeup=2";break;
        default:f<<"acompressor=threshold=0.10:ratio=2.5:attack=8:release=140:makeup=1.4";break;
        }
    }
    if(p.normalize)f<<QString("loudnorm=I=%1:TP=-2:LRA=7:linear=false").arg(finalTarget(p),0,'f',2);
    // Floating point gain after ALL normalization. Local soft clipping controls isolated
    // peaks without scaling the whole recording or holding the voice down for 80 ms.
    f<<"aresample=48000"<<"aformat=sample_fmts=dblp"<<QString("volume=%1dB:precision=double").arg(p.gain,0,'f',2);
    if(p.gain>0)f<<"asoftclip=type=tanh:threshold=0.98:output=1:oversample=4"<<"alimiter=limit=0.966051:attack=1:release=5:level=0:latency=1";
    else f<<"alimiter=limit=0.841395:attack=5:release=80:level=0:latency=1";
    f<<"ebur128@output=framelog=verbose";
    return f.join(',');
}
inline std::atomic_bool& stopping(){static std::atomic_bool b{false};return b;}
inline QThreadPool* pool(){static QThreadPool p;static const bool init=[](QThreadPool& t){t.setMaxThreadCount(1);t.setThreadPriority(QThread::LowPriority);return true;}(p);(void)init;return &p;}
// All writes happen in one worker. UI reads short diagnostic snapshots only.
struct WorkState {QString message; qint64 retryAfter=0;};
inline QMutex& stateMutex(){static auto* m=new QMutex;return *m;}
inline QHash<QString,WorkState>& states(){static auto* x=new QHash<QString,WorkState>;return *x;}
inline QSet<QString>& queued(){static auto* x=new QSet<QString>;return *x;}
inline void report(const Job& j,const QString& message,bool failed=false){
    QMutexLocker lock(&stateMutex());if(states().size()>512)states().clear();
    states().insert(j.target,{message,failed?QDateTime::currentMSecsSinceEpoch()+60000:0});
}
inline QString measurements(const Job& j){
    QFile f(j.target+".json");if(!f.open(QIODevice::ReadOnly)||f.size()>16384)return "Cache pronto; medições indisponíveis.";
    const auto o=QJsonDocument::fromJson(f.readAll()).object();
    if(!o.value("input").isDouble()||!o.value("output").isDouble())return "Cache pronto; LUFS indisponíveis (áudio curto ou silencioso).";
    const auto a=o.value("input").toDouble(),b=o.value("output").toDouble();
    return QString("PRONTO | Original %1 LUFS | Tratado %2 LUFS | Diferença %3 dB").arg(a,0,'f',1).arg(b,0,'f',1).arg(b-a,0,'f',1);
}
inline QString diagnostic(const Job& j){
    if(j.fx.bypass)return "ORIGINAL — volume e tratamento desativados.";
    if(j.target.isEmpty())return "Sem tratamento ativo, silenciado ou arquivo indisponível.";
    if(ready(j))return measurements(j);
    if(executable().isEmpty())return "ERRO: ffmpeg.exe não encontrado na pasta do EXE nem no PATH.";
    QMutexLocker lock(&stateMutex());const auto msg=states().value(j.target).message;
    return msg.isEmpty()?QStringLiteral("Pendente — clique em PROCESSAR AGORA."):msg;
}
inline void writeMeasurements(const Job& j,const QByteArray& log){
    const auto text=QString::fromUtf8(log);QJsonObject o; o.insert("gain_db",j.fx.gain);o.insert("profile",describe(j.fx));
    for(const QString& name:QStringList{"input","output"}){
        const QRegularExpression re(QString("ebur128@%1[^\\n]*Summary:\\s*Integrated loudness:\\s*I:\\s*(-?[0-9]+(?:\\.[0-9]+)?)\\s*LUFS").arg(name));
        const auto match=re.match(text);if(match.hasMatch()){bool ok=false;const auto value=match.captured(1).toDouble(&ok);if(ok&&value>-70)o.insert(name,value);}
    }
    QSaveFile f(j.target+".json");if(f.open(QIODevice::WriteOnly)){const auto data=QJsonDocument(o).toJson(QJsonDocument::Compact);if(f.write(data)==data.size())f.commit();}
}
inline std::atomic<quint64>& readyEpoch(){static std::atomic<quint64> e{0};return e;}
inline bool render(const Job& j){
    if(j.target.isEmpty()||ready(j)||stopping().load())return ready(j);
    auto fail=[&](const QString& why){report(j,"ERRO: "+why,true);return false;};
    const auto stillWanted=[&]{const QSettings latest;return job(j.original,stampaudio::playbackFile(j.original),latest).target==j.target;};
    if(!stillWanted())return fail("Configuração alterada; aguardando nova cópia.");
    const auto exe=executable();if(exe.isEmpty())return fail("FFmpeg não encontrado.");
    if(QFileInfo(j.source).size()>8LL*1024*1024*1024)return fail("Arquivo fonte acima de 8 GiB.");
    if(refrain::stamp(j.original)!=j.signature||refrain::stamp(j.source)!=j.sourceSignature)return fail("Arquivo alterado durante a preparação. Tente novamente.");
    if(!QDir().mkpath(directory()))return fail("Não foi possível criar o cache: "+directory());
    constexpr qint64 limit=16LL*1024*1024*1024;
    // RIFF/WAV remains below its 4 GiB format boundary; ~5 h at 48 kHz stereo.
    constexpr qint64 perFile=3500LL*1024*1024;
    constexpr qint64 reserve=512LL*1024*1024;
    constexpr qint64 timeoutMs=1800000;
    const QStorageInfo volume(directory());
    if(volume.isValid()&&volume.isReady()&&volume.bytesAvailable()>=0&&volume.bytesAvailable()<reserve)return fail("Espaço livre abaixo de 512 MiB no cache.");
    qint64 total=0;QDirIterator files(directory(),QStringList{"*.wav"},QDir::Files|QDir::NoSymLinks);
    while(files.hasNext()){files.next();total+=files.fileInfo().size();if(total>=limit)return fail("Cache acima de 16 GiB. Limpe CacheAudioProcessadoD1 com todas as versões fechadas.");}
    // FIXC: QTemporaryFile::close() can retain its native handle on Windows.
    // Reserve a private directory, not an open file; FFmpeg owns the WAV handle.
    QTemporaryDir temp(QDir(directory()).filePath("pending-XXXXXX"));
    if(!temp.isValid())return fail("Não foi possível criar pasta temporária: "+temp.errorString()+" | "+directory());
    const auto partial=QDir(temp.path()).filePath("processed.wav");
    report(j,"Processando com FFmpeg — original preservado.");
    Profile effective=j.fx;
    if(j.fx.normalize&&j.fx.onlyBoost){
        // Measure before applying compression; preserve already loud material.
        QProcess probe;probe.setStandardOutputFile(QProcess::nullDevice());
        probe.start(exe,{"-hide_banner","-nostdin","-nostats","-v","info","-threads","1","-filter_threads","1","-i",j.source,"-map","0:a:0","-vn","-sn","-dn","-af","aformat=channel_layouts=stereo,ebur128@input=framelog=verbose","-f","null","-"});
        if(!probe.waitForStarted(3000))return fail("Análise de LUFS não iniciou: "+probe.errorString());
        QElapsedTimer elapsed;elapsed.start();QByteArray measured;
        while(probe.state()!=QProcess::NotRunning){probe.waitForFinished(100);measured+=probe.readAllStandardError();if(measured.size()>65536)measured=measured.right(65536);if(stopping().load()||elapsed.elapsed()>timeoutMs){probe.kill();probe.waitForFinished(2000);return fail("Análise de LUFS cancelada ou excedeu 30 min.");}}
        measured+=probe.readAllStandardError();
        const QRegularExpression re(R"(ebur128@input[^\n]*Summary:\s*Integrated loudness:\s*I:\s*(-?[0-9]+(?:\.[0-9]+)?)\s*LUFS)");
        const auto match=re.match(QString::fromUtf8(measured));
        if(probe.exitStatus()!=QProcess::NormalExit||probe.exitCode()!=0||!match.hasMatch())return fail("Não foi possível medir LUFS para o modo somente aumentar.");
        const auto measuredLufs=match.captured(1).toDouble();
        if(measuredLufs>=finalTarget(j.fx)-0.5||measuredLufs<=-70){effective.normalize=false;effective.compress=false; /* Explicit manual gain remains independent of the automatic mode. */}
    }
    QProcess proc;proc.setStandardOutputFile(QProcess::nullDevice());
    proc.start(exe,{"-hide_banner","-nostdin","-nostats","-v","info","-y","-threads","1","-filter_threads","1","-i",j.source,"-map","0:a:0","-vn","-sn","-dn","-af",filter(effective),"-ac","2","-ar","48000","-c:a","pcm_s16le","-f","wav",partial});
    if(!proc.waitForStarted(3000))return fail("FFmpeg não iniciou: "+proc.errorString());
    QElapsedTimer clock;clock.start();QByteArray log;double duration=0; qint64 lastProgress=-2000;
    const QRegularExpression durationRe(R"(Duration: (\d+):(\d+):(\d+(?:\.\d+)?))");
    auto drain=[&]{log+=proc.readAllStandardError();if(duration<=0){const auto match=durationRe.match(QString::fromUtf8(log));if(match.hasMatch())duration=match.captured(1).toDouble()*3600+match.captured(2).toDouble()*60+match.captured(3).toDouble();}if(log.size()>65536)log=log.right(65536);};
    auto outputLimit=[&](qint64 size){return size>perFile||total+size>limit;};
    while(proc.state()!=QProcess::NotRunning){
        proc.waitForFinished(100);drain();
        const auto bytes=QFileInfo(partial).size();
        if(stopping().load()||clock.elapsed()>timeoutMs||outputLimit(bytes)){proc.kill();proc.waitForFinished(2000);return fail("Cancelado ou limite de 30 min / 3500 MiB por WAV / 16 GiB de cache atingido.");}
        if(clock.elapsed()-lastProgress>=1000){lastProgress=clock.elapsed();if(!stillWanted()){proc.kill();proc.waitForFinished(2000);return fail("Configuração alterada; aguardando nova cópia.");}const QStorageInfo space(directory());if(space.isValid()&&space.isReady()&&space.bytesAvailable()>=0&&space.bytesAvailable()<reserve){proc.kill();proc.waitForFinished(2000);return fail("Espaço livre insuficiente para continuar o processamento.");}
            if(duration>0)report(j,QString("Processando: %1% (estimativa) — original preservado.").arg(std::clamp(int(100.0*bytes/(duration*192000.0)),0,99)));
            else report(j,QString("Processando: %1 MiB — original preservado.").arg(bytes/(1024*1024)));}
    }
    drain();
    if(outputLimit(QFileInfo(partial).size()))return fail("Saída excede o limite seguro de cache/WAV; original preservado.");
    if(proc.exitStatus()!=QProcess::NormalExit||proc.exitCode()!=0||QFileInfo(partial).size()<44)return fail(QString("FFmpeg (código %1): %2").arg(proc.exitCode()).arg(QString::fromUtf8(log.right(1600)).trimmed()));
    if(refrain::stamp(j.original)!=j.signature||refrain::stamp(j.source)!=j.sourceSignature)return fail("Arquivo substituído durante o processamento.");
    if(!stillWanted())return fail("Configuração alterada; aguardando nova cópia.");
    QFile check(partial);if(!check.open(QIODevice::ReadOnly))return fail(check.errorString());const auto header=check.read(12);check.close();if(!header.startsWith("RIFF")||header.mid(8,4)!="WAVE")return fail("Saída WAV inválida.");
    // Publish by rename only after successful exit; original is never changed.
    // Both paths are on the same volume; no writer/reader handle remains open.
    // Brief retries tolerate transient Windows file locks, without touching AR.
    QString publishError;
    for(int attemptNo=0;attemptNo<4&&!ready(j);++attemptNo){
        if(stopping().load())return fail("Publicação cancelada.");
        QFile output(partial);
        if(output.rename(j.target))break;
        publishError=output.errorString();
        if(ready(j))break;
        if(attemptNo<3)QThread::msleep(100u*(attemptNo+1));
    }
    if(!ready(j))return fail("Não foi possível publicar a cópia WAV: "+publishError+" | Cache: "+directory());
    writeMeasurements(j,log);report(j,"PRONTO");readyEpoch().fetch_add(1);return true;
}
inline bool attempt(const Job& j,bool force=false){
    if(j.target.isEmpty()||ready(j))return ready(j);
    {QMutexLocker lock(&stateMutex());if(!force&&states().value(j.target).retryAfter>QDateTime::currentMSecsSinceEpoch())return false;}
    return render(j);
}
inline void enqueue(const Job& j,bool force=false,bool priority=false){
    if(j.target.isEmpty()||ready(j)||stopping().load())return;
    {QMutexLocker lock(&stateMutex());
        if(queued().contains(j.target))return;
        if(!force&&states().value(j.target).retryAfter>QDateTime::currentMSecsSinceEpoch())return;
        if(queued().size()>=(force||priority?32:12)){states().insert(j.target,{"Fila cheia — tente PROCESSAR AGORA novamente.",QDateTime::currentMSecsSinceEpoch()+5000});return;}
        queued().insert(j.target);states().insert(j.target,{"Na fila de processamento.",0});
    }
    pool()->start([j,force]{attempt(j,force);QMutexLocker lock(&stateMutex());queued().remove(j.target);},force?2:(priority?1:0));
}
inline void request(const QString& path,bool force=false){const QSettings s;enqueue(job(path,stampaudio::playbackFile(path),s),force);}
inline QString status(const QString& path){const QSettings s;const auto j=job(path,stampaudio::playbackFile(path),s);return diagnostic(j)+" | "+describe(j.fx);}
struct Selection{QString path;int volume=100;bool processed=false;};
inline Selection select(const QString& original,const QString& source,bool schedule=true){
    const QSettings s;const auto j=job(original,source,s);if(ready(j))return {j.target,100,true};
    if(schedule)enqueue(j);
    return {source,fallbackVolume(original,s),false};
}
inline void remember(QStringList& list,const QString& path,bool add){list.removeAll(path);if(add)list.append(path);}
inline QThreadPool* scannerPool(){(void)pool();static QThreadPool p;static const bool init=[](QThreadPool& t){t.setMaxThreadCount(1);t.setThreadPriority(QThread::LowPriority);return true;}(p);(void)init;return &p;}
// Snapshot from the open-folder observer, taken at least six seconds earlier.
inline bool scanChanged(const QHash<QString,QString>& observed){
    if(observed.isEmpty()||stopping().load()||executable().isEmpty())return true;
    // Retry from the observer if the worker is busy.
    return scannerPool()->tryStart([observed]{
        const QSettings s;const auto now=QDateTime::currentDateTime();
        for(auto it=observed.cbegin();it!=observed.cend()&&!stopping().load();++it){
            const QFileInfo f(it.key());
            if(!f.isFile()||f.isSymLink()||f.size()<=0||f.lastModified().secsTo(now)<5)continue;
            if(f.suffix().compare("txt",Qt::CaseInsensitive)==0)continue;
            const auto stamp=QString::number(f.size())+":"+QString::number(f.lastModified().toMSecsSinceEpoch());
            if(stamp!=it.value()||!profile(it.key(),s).active())continue;
            enqueue(job(it.key(),stampaudio::playbackFile(it.key()),s));
        }
    });
}
inline void scan(QStringList priorityPaths={},QStringList preferredFolders={}){
    if(stopping().load()||executable().isEmpty())return;
    auto work=[priorityPaths=std::move(priorityPaths),preferredFolders]() {
        const QSettings s;auto dirs=preferredFolders;dirs.append(s.value("audio_fx/folders").toStringList());
        if(s.value("tts_fx/auto_normalize_playback",false).toBool())dirs<<ttsFolder(s);
        dirs.removeDuplicates();const auto now=QDateTime::currentDateTime();int jobs=0,visits=0;QElapsedTimer time;time.start();
        auto check=[&](const QString& path,bool priority=false){const QFileInfo f(path);if(!f.isFile()||f.isSymLink()||f.size()<=0||f.lastModified().secsTo(now)<5)return;const auto j=job(path,stampaudio::playbackFile(path),s);if(j.target.isEmpty()||ready(j))return;{QMutexLocker lock(&stateMutex());if(queued().contains(j.target)||states().value(j.target).retryAfter>QDateTime::currentMSecsSinceEpoch()||queued().size()>=(priority?32:12))return;}++jobs;enqueue(j,false,priority);};
        for(const auto& path:priorityPaths){if(stopping().load()||jobs>=24||time.elapsed()>3000)break;check(path,true);}
        // Prefer the just-configured folder; resume large scans over later ticks.
        // Scanner is single-threaded; cursors are not touched by GUI or renderer.
        static auto* cursorStorage=new QHash<QString,std::shared_ptr<QDirIterator>>;auto& cursors=*cursorStorage;
        if(cursors.size()>128)cursors.clear();
        for(const auto& dir:preferredFolders)cursors.remove(dir);
        static int nextFolder=0;
        if(preferredFolders.isEmpty()&&!dirs.isEmpty()){
            const int rotate=nextFolder%int(dirs.size());nextFolder=(rotate+1)%int(dirs.size());
            std::rotate(dirs.begin(),dirs.begin()+rotate,dirs.end());
        }
        for(const auto& dir:dirs){if(stopping().load()||jobs>=24||time.elapsed()>3000||visits>=5000)break;
            const bool preferred=preferredFolders.contains(dir);
            {QMutexLocker lock(&stateMutex());if(queued().size()>=(preferred?32:12))continue;}
            auto& cursor=cursors[dir];if(!cursor)cursor=std::make_shared<QDirIterator>(dir,QStringList{"*.mp3","*.wav","*.flac","*.ogg","*.aac","*.m4a","*.wma","*.opus"},QDir::Files|QDir::Readable|QDir::NoSymLinks,QDirIterator::Subdirectories);
            while(cursor->hasNext()&&!stopping().load()&&jobs<24&&visits++<5000&&time.elapsed()<3000){{QMutexLocker lock(&stateMutex());if(queued().size()>=(preferred?32:12))break;}check(cursor->next(),preferred);}
            if(!cursor->hasNext())cursors.remove(dir);
        }
        for(const auto& path:s.value("audio_fx/files").toStringList()){if(stopping().load()||jobs>=24||time.elapsed()>3000)break;check(path);}

    };
    if(!preferredFolders.isEmpty())scannerPool()->start(std::move(work));else scannerPool()->tryStart(std::move(work));
}
}
