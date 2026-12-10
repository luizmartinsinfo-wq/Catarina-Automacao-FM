#pragma once
#include "refrain_audio.hpp"
#include "stamp_mix.hpp"
#include <QVector>
#include <QList>
#include <QThreadPool>
#include <QTemporaryDir>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonDocument>
#include <vector>
#include <QUuid>
#include <QSet>
#include <QVariantMap>
#include <QStringList>
namespace catarina::stampaudio {
struct Stamp {QString path; qint64 position=0,duration=0; int volume=70,music=100,fadeIn=30,fadeOut=100;bool enabled=true;};
inline QString settingsKey(const QString& id){return "marcadores/carimbos/"+QString::fromLatin1(QCryptographicHash::hash(id.toUtf8(),QCryptographicHash::Sha256).toHex());}
inline QList<Stamp> load(const QString& id){QList<Stamp> out;const auto arr=QJsonDocument::fromJson(QSettings().value(settingsKey(id)).toByteArray()).array();for(const auto& v:arr){if(out.size()>=8)break;const auto o=v.toObject();Stamp s;s.path=o.value("path").toString();if(s.path.isEmpty())continue;s.position=std::clamp<qint64>(o.value("position").toInteger(),0,720000);s.duration=std::clamp<qint64>(o.value("duration").toInteger(),0,60000);s.volume=std::clamp(o.value("volume").toInt(70),0,200);s.music=std::clamp(o.value("music").toInt(100),0,100);s.fadeIn=std::clamp(o.value("fadeIn").toInt(30),0,5000);s.fadeOut=std::clamp(o.value("fadeOut").toInt(100),0,5000);s.enabled=o.value("enabled").toBool(true);out.append(s);}return out;}
inline void save(const QString& id,const QList<Stamp>& stamps){QJsonArray a;for(const auto& s:stamps)a.append(QJsonObject{{"path",s.path},{"position",s.position},{"duration",s.duration},{"volume",s.volume},{"music",s.music},{"fadeIn",s.fadeIn},{"fadeOut",s.fadeOut},{"enabled",s.enabled}});QSettings().setValue(settingsKey(id),QJsonDocument(a).toJson(QJsonDocument::Compact));}
struct Pcm {std::vector<std::int16_t> data;int rate=0;QString error;};
inline Pcm decode(const QString& path,qint64 maxMs,const std::shared_ptr<std::atomic_bool>& cancel){
    Pcm p;QAudioDecoder d;QEventLoop loop;QTimer timeout,poll;timeout.setSingleShot(true);poll.setInterval(100);bool done=false;
    QObject::connect(&d,&QAudioDecoder::finished,&loop,[&]{done=true;loop.quit();});
    QObject::connect(&d,static_cast<void(QAudioDecoder::*)(QAudioDecoder::Error)>(&QAudioDecoder::error),&loop,[&](auto){p.error=d.errorString();if(p.error.isEmpty())p.error="Falha no codec.";loop.quit();});
    QObject::connect(&timeout,&QTimer::timeout,&loop,[&]{p.error="Tempo limite da decodificação.";loop.quit();});
    QObject::connect(&poll,&QTimer::timeout,&loop,[&]{if(cancel->load()){p.error="Cancelado.";loop.quit();}});
    QObject::connect(&d,&QAudioDecoder::bufferReady,&loop,[&]{
        if(cancel->load()){p.error="Cancelado.";loop.quit();return;}const auto b=d.read();if(!b.isValid())return;const auto f=b.format();const int rate=f.sampleRate();
        if(rate<=0||rate>96000||f.channelCount()<1||f.sampleFormat()==QAudioFormat::Unknown||(p.rate&&p.rate!=rate)){p.error="Formato PCM não suportado.";loop.quit();return;}p.rate=rate;
        if(qint64(p.data.size()/2)+b.frameCount()>std::min<qint64>(40000000,maxMs*rate/1000)){p.error="Áudio acima do limite do editor de carimbos.";loop.quit();return;}
        for(qsizetype i=0;i<b.frameCount();++i)for(int c=0;c<2;++c)p.data.push_back(stampmix::sample(refrain::sample(b,f,i,c)*32767.));
    });
    const auto sig=refrain::stamp(path);if(sig.isEmpty()||cancel->load()){p.error="Arquivo indisponível ou operação cancelada.";return p;}
    d.setSource(QUrl::fromLocalFile(path));timeout.start(120000);poll.start();d.start();if(!done&&p.error.isEmpty())loop.exec();d.stop();
    if(!done||p.data.empty()||refrain::stamp(path)!=sig||cancel->load()){if(p.error.isEmpty())p.error="Decodificação incompleta ou arquivo alterado.";}return p;
}
inline QThreadPool* pool(){static QThreadPool p;static const bool configured=[](QThreadPool& x){x.setMaxThreadCount(1);x.setThreadPriority(QThread::LowPriority);return true;}(p);(void)configured;return &p;}
struct Result{QString error,path;QList<qint64> durations; qint64 clipped=0;};
inline Result render(const QString& source,const QList<Stamp>& stamps,const QString& target,const std::shared_ptr<std::atomic_bool>& cancel){
    Result r;const auto same=[&](const QString& path){const QFileInfo a(path),b(target);return a.absoluteFilePath().compare(b.absoluteFilePath(),Qt::CaseInsensitive)==0||(!a.canonicalFilePath().isEmpty()&&a.canonicalFilePath().compare(b.canonicalFilePath(),Qt::CaseInsensitive)==0);};
    if(QFileInfo::exists(target)){r.error="Escolha um novo nome para a cópia; não sobrescrevemos arquivos existentes.";return r;}
    if(same(source)){r.error="Escolha uma cópia diferente do original.";return r;}
    for(const auto& s:stamps)if(same(s.path)){r.error="Não sobrescreva uma vinheta original.";return r;}
    auto music=decode(source,720000,cancel);if(!music.error.isEmpty()){r.error=music.error;return r;}
    const auto frames=qint64(music.data.size()/2);const auto rate=music.rate;
    // Accumulate in float only in the affected region? Full buffer bounded to 40M frames; avoid a second full copy.
    for(const auto& s:stamps){
        if(cancel->load()){r.error="Cancelado.";return r;}if(!s.enabled){r.durations.append(s.duration);continue;}
        auto v=decode(s.path,60000,cancel);if(!v.error.isEmpty()){r.error=QFileInfo(s.path).fileName()+": "+v.error;return r;}
        const qint64 vFrames=v.data.size()/2,at=s.position*rate/1000,n=(vFrames*rate)/v.rate;
        r.durations.append(vFrames*1000/v.rate);
        if(at<0||at>=frames||n<=0||n>frames-at){r.error="A vinheta ultrapassa o fim do áudio. Reposicione o carimbo.";return r;}
        for(qint64 i=0;i<n;++i){if(i%4096==0&&cancel->load()){r.error="Cancelado.";return r;}
            const double src=double(i)*v.rate/rate;const auto a=std::min<qint64>(qint64(src),vFrames-1),b=std::min(a+1,vFrames-1);const double frac=src-a;
            const double fade=stampmix::envelope(i,n,rate,s.fadeIn,s.fadeOut);
            for(int c=0;c<2;++c){const double voice=v.data[a*2+c]*(1-frac)+v.data[b*2+c]*frac;auto& base=music.data[(at+i)*2+c];const double mixed=stampmix::overlay(base,voice,s.volume/100.,s.music/100.,fade);if(mixed>32767||mixed<-32768)++r.clipped;base=stampmix::sample(mixed);}
        }
    }
    if(cancel->load()){r.error="Cancelado.";return r;}
    if(QFileInfo::exists(target)){r.error="O destino já existe. Escolha outro nome.";return r;}
    QSaveFile f(target);if(!f.open(QIODevice::WriteOnly)){r.error=f.errorString();return r;}
    QDataStream stream(&f);stream.setByteOrder(QDataStream::LittleEndian);const quint32 bytes=quint32(frames*4);
    stream.writeRawData("RIFF",4);stream<<quint32(36+bytes);stream.writeRawData("WAVEfmt ",8);stream<<quint32(16)<<quint16(1)<<quint16(2)<<quint32(rate)<<quint32(rate*4)<<quint16(4)<<quint16(16);stream.writeRawData("data",4);stream<<bytes;
    QByteArray buffer;buffer.reserve(65536);for(std::size_t i=0;i<music.data.size();++i){if(i%32768==0&&cancel->load()){f.cancelWriting();r.error="Cancelado.";return r;}const auto x=quint16(music.data[i]);buffer.append(char(x&255));buffer.append(char(x>>8));if(buffer.size()>=65536){if(f.write(buffer)!=buffer.size()){r.error=f.errorString();return r;}buffer.clear();}}
    if(f.write(buffer)!=buffer.size()||stream.status()!=QDataStream::Ok||cancel->load()||!f.commit()){r.error="Não foi possível salvar a cópia WAV.";return r;}r.path=target;return r;
}
// Private playback cache: never place rendered files in the music library.
inline QString cacheDir(){static const QString dir=QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)).filePath("CacheCarimbos");return dir;}
inline bool isCacheFile(const QString& path){return !path.isEmpty()&&path.startsWith(cacheDir()+"/",Qt::CaseInsensitive)&&path.endsWith(".wav",Qt::CaseInsensitive);}
inline QString cacheKey(const QString& source){return "marcadores/carimbosCache/"+QString::fromLatin1(QCryptographicHash::hash(QDir::cleanPath(QFileInfo(source).absoluteFilePath()).toCaseFolded().toUtf8(),QCryptographicHash::Sha256).toHex());}
inline QString recipeSignature(const QString& source,const QList<Stamp>& stamps){
    const auto base=refrain::stamp(source);if(base.isEmpty())return {};
    QJsonArray a;for(const auto& s:stamps){if(!s.enabled)continue;const auto sig=refrain::stamp(s.path);if(sig.isEmpty())return {};a.append(QJsonObject{{"file",sig},{"position",s.position},{"volume",s.volume},{"music",s.music},{"in",s.fadeIn},{"out",s.fadeOut}});}
    if(a.isEmpty())return {};return QString::fromLatin1(QCryptographicHash::hash(base.toUtf8()+QJsonDocument(a).toJson(QJsonDocument::Compact),QCryptographicHash::Sha256).toHex());
}
inline bool hasActive(const QList<Stamp>& stamps){return std::any_of(stamps.begin(),stamps.end(),[](const Stamp& s){return s.enabled;});}
inline QString newCacheTarget(){if(!QDir().mkpath(cacheDir()))return {};return QDir(cacheDir()).filePath(QUuid::createUuid().toString(QUuid::WithoutBraces)+".wav");}
inline QJsonObject readMeta(const QString& path){QFile f(path+".json");if(!f.open(QIODevice::ReadOnly)||f.size()>65536)return {};return QJsonDocument::fromJson(f.readAll()).object();}
inline QString cachePath(const QString& source){
    const auto name=QSettings().value(cacheKey(source)).toString();if(name.isEmpty()||QFileInfo(name).fileName()!=name||!name.endsWith(".wav"))return {};
    const auto path=QDir(cacheDir()).filePath(name);const auto meta=readMeta(path);
    if(meta.isEmpty()||meta.value("source").toString()!=refrain::stamp(source)||refrain::cachedClipMs(path)<=0)return {};
    for(const auto& v:meta.value("regions").toArray()){const auto o=v.toObject();if(refrain::stamp(o.value("path").toString())!=o.value("signature").toString())return {};}
    return path;
}
inline QString playbackFile(const QString& source){const auto p=cachePath(source);return p.isEmpty()?source:p;}
inline quint64& cacheEpoch(){static quint64 epoch=0;return epoch;}
inline bool publish(const QString& source,const QList<Stamp>& stamps,const QString& path,const QString& expected){
    QSettings settings;if(!hasActive(stamps)){if(!settings.contains(cacheKey(source)))return true;settings.remove(cacheKey(source));settings.sync();if(settings.status()!=QSettings::NoError)return false;++cacheEpoch();return true;}
    if(!isCacheFile(path)||expected.isEmpty()||recipeSignature(source,stamps)!=expected||refrain::cachedClipMs(path)<=0)return false;
    if(cachePath(source)==path&&readMeta(path).value("recipe").toString()==expected)return true;
    QJsonArray regions;for(const auto& s:stamps){if(!s.enabled)continue;regions.append(QJsonObject{{"path",s.path},{"signature",refrain::stamp(s.path)},{"start",s.position},{"end",s.position+s.duration},{"title",QFileInfo(s.path).completeBaseName()}});}
    QSaveFile meta(path+".json");if(!meta.open(QIODevice::WriteOnly))return false;
    const auto data=QJsonDocument(QJsonObject{{"source",refrain::stamp(source)},{"original",QFileInfo(source).absoluteFilePath()},{"recipe",expected},{"regions",regions}}).toJson(QJsonDocument::Compact);
    if(meta.write(data)!=data.size()||!meta.commit())return false;
    settings.setValue(cacheKey(source),QFileInfo(path).fileName());settings.sync();if(settings.status()!=QSettings::NoError)return false;++cacheEpoch();return true;
}
// Called under exclusive app lock at startup, or with loaded player files pinned.
inline void cleanObsolete(const QSet<QString>& pinned={}){QSettings s;s.beginGroup("marcadores/carimbosCache");QSet<QString> keep=pinned;for(const auto& k:s.childKeys())keep.insert(s.value(k).toString());s.endGroup();if(s.status()!=QSettings::NoError)return;QDir dir(cacheDir());for(const auto& name:dir.entryList(QStringList{"*.wav","*.wav.json"},QDir::Files)){const auto base=name.endsWith(".json")?name.chopped(5):name;if(!keep.contains(base)&&!QUuid(base.chopped(4)).isNull())dir.remove(name);}}

}
