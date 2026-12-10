#include "programbackground.hpp"
#include <QAudioBuffer>
#include <QAudioDecoder>
#include <QAudioFormat>
#include <QAudioOutput>
#include <QDirIterator>
#include <QDir>
#include <QFileInfo>
#include <QMediaPlayer>
#include <QPointer>
#include <QRandomGenerator>
#include <QUrl>
#include <algorithm>
#include <cmath>

using catarina::radio::Program;
namespace {
QStringList tracks(const Program& program){
    QStringList candidates;
    const QString dir=QString::fromStdString(program.bgFolder);
    if(dir.isEmpty())return candidates;
    const QFileInfo fixed(dir);
    if(fixed.isFile() && !fixed.isSymLink() && fixed.isReadable()){
        const QString ext=fixed.suffix().toLower();
        if(ext=="mp3"||ext=="wav"||ext=="flac"||ext=="ogg"||ext=="m4a"||ext=="aac")
            candidates.push_back(fixed.absoluteFilePath());
        return candidates;
    }
    if(!QDir(dir).exists())return candidates;
    QDirIterator iter(dir,QDir::Files|QDir::NoDotAndDotDot,QDirIterator::Subdirectories);
    while(iter.hasNext()&&candidates.size()<400){
        const auto path=iter.next();const QFileInfo file(path);
        if(file.isSymLink()||file.size()<=0||!file.isReadable())continue;
        const QString suffix=file.suffix().toLower();
        if(suffix=="mp3"||suffix=="wav"||suffix=="flac"||suffix=="ogg"||suffix=="m4a"||suffix=="aac")
            candidates.push_back(file.absoluteFilePath());
    }
    return candidates;
}
double linear(int db){return std::pow(10.0,double(db)/20.0);}
}
struct ProgramBackground::Bed {
    QString id,voiceFile,trackFile;
    Program program;
    QMediaPlayer* player=nullptr;
    QAudioOutput* output=nullptr;
    QAudioDecoder* decoder=nullptr;
    QElapsedTimer clock;
    qint64 pausedAt=0,pausedTotal=0,voiceStart=0,tailStart=0;
    double gain=0;
    bool speaking=false,tail=false,analysisReady=false;
    qint64 silenceSince=0;
    // 100ms por bloco, sinal indicativo: true = voz (janela RMS).
    std::vector<unsigned char> activity;
};
ProgramBackground::ProgramBackground(QObject* parent):QObject(parent){
    timer_.setParent(this);timer_.setInterval(40);
    timer_.setTimerType(Qt::PreciseTimer);
    connect(&timer_,&QTimer::timeout,this,[this]{tick();});
}
ProgramBackground::~ProgramBackground(){stopAll();}
bool ProgramBackground::hasTrack(const Program& program){return !tracks(program).isEmpty();}
bool ProgramBackground::startIntro(const QString& id,const Program& program,
                                  const QString& voiceFile,const QAudioDevice& dev){
    if(id.isEmpty()||dev.isNull())return false;
    for(const auto& b:beds_)if(b->id==id)return true;
    const auto choices=tracks(program);
    if(choices.isEmpty())return false;
    // Duas trilhas do mesmo programa podem coexistir durante a transicao
    // (saida de uma locucao e entrada da seguinte). Limitar a tres decks BG.
    while(beds_.size()>=3){
        auto& old=beds_.front();
        if(old->player)old->player->stop();
        if(old->decoder)old->decoder->stop();
        beds_.erase(beds_.begin());
    }
    auto bed=std::make_unique<Bed>();
    bed->id=id;bed->program=program;bed->voiceFile=voiceFile;
    bed->trackFile=choices.at(QRandomGenerator::global()->bounded(int(choices.size())));
    bed->output=new QAudioOutput(this);bed->output->setDevice(dev);
    bed->output->setVolume(0);
    bed->player=new QMediaPlayer(this);bed->player->setAudioOutput(bed->output);
    if(onPlayerCreated)onPlayerCreated(bed->player,bed->output);
    bed->player->setLoops(program.bgLoop?QMediaPlayer::Infinite:QMediaPlayer::Once);
    bed->player->setSource(QUrl::fromLocalFile(bed->trackFile));
    bed->clock.start();
    bed->player->play();
    beds_.push_back(std::move(bed));
    timer_.start();
    return true;
}
void ProgramBackground::beginAnalyze(Bed& bed){
    if(bed.decoder||bed.voiceFile.isEmpty())return;
    auto* decoder=new QAudioDecoder(this);
    bed.decoder=decoder;
    const QString identity=bed.id;
    connect(decoder,&QAudioDecoder::bufferReady,this,[this,identity,decoder]{
        Bed* dest=nullptr;
        for(const auto& b:beds_)if(b->id==identity&&b->decoder==decoder){dest=b.get();break;}
        if(!dest)return;
        const QAudioBuffer buffer=decoder->read();
        if(!buffer.isValid()||buffer.frameCount()<=0)return;
        const QAudioFormat fmt=buffer.format();
        const int frames=buffer.frameCount(),channels=fmt.channelCount();
        if(channels<=0||fmt.sampleRate()<=0)return;
        const int maxFrames=std::min(frames,fmt.sampleRate()*60);
        const auto sampleFormat=fmt.sampleFormat();
        auto amplitude=[&](int index)->double{
            switch(sampleFormat){
            case QAudioFormat::UInt8:return std::abs(int(buffer.constData<quint8>()[index])-128)/128.0;
            case QAudioFormat::Int16:return std::abs(double(buffer.constData<qint16>()[index]))/32768.0;
            case QAudioFormat::Int32:return std::abs(double(buffer.constData<qint32>()[index]))/2147483648.0;
            case QAudioFormat::Float:return std::abs(double(buffer.constData<float>()[index]));
            default:return 0.0;
            }
        };
        if(sampleFormat==QAudioFormat::Unknown)return;
        const auto beginMs=std::max<qint64>(0,buffer.startTime()/1000);
        for(int f=0;f<maxFrames;){
            const int end=std::min(maxFrames,f+std::max(1,fmt.sampleRate()/100));
            double sum=0;int count=0;
            for(int n=f;n<end;n+=2)for(int ch=0;ch<channels;++ch){
                const auto v=amplitude(n*channels+ch);
                sum+=v*v;++count;
            }
            const qint64 ms=beginMs+(qint64(f)*1000)/fmt.sampleRate();
            const auto bucket=std::size_t(ms/100);
            if(bucket<120000){
                if(dest->activity.size()<=bucket)dest->activity.resize(bucket+1,0);
                if(count>0 && std::sqrt(sum/count)>0.018)dest->activity[bucket]=1;
            }
            f=end;
        }
    });
    connect(decoder,&QAudioDecoder::finished,this,[this,identity,decoder]{
        for(const auto& b:beds_)if(b->id==identity&&b->decoder==decoder){
            b->analysisReady=!b->activity.empty();break;
        }
        decoder->deleteLater();
        for(const auto& b:beds_)if(b->id==identity&&b->decoder==decoder)b->decoder=nullptr;
    });
    // Falha na analise: o BG fica reduzido continuamente. Nunca pode
    // elevar a trilha por uma falta de medicao.
    decoder->setSource(QUrl::fromLocalFile(bed.voiceFile));
    decoder->start();
}
void ProgramBackground::startVoice(const QString& id){
    for(const auto& b:beds_)if(b->id==id){
        if(b->speaking)return;
        b->speaking=true;b->voiceStart=b->clock.elapsed()-b->pausedTotal;
        b->silenceSince=b->voiceStart;
        if(b->program.ducking)beginAnalyze(*b);
        return;
    }
}
void ProgramBackground::finishVoice(const QString& id){
    for(const auto& b:beds_)if(b->id==id && !b->tail){
        b->speaking=false;b->tail=true;
        b->tailStart=b->clock.elapsed()-b->pausedTotal;
    }
}
bool ProgramBackground::hasVoice(const QString& id) const {
    return std::any_of(beds_.begin(),beds_.end(),[&](const auto& b){return b->id==id;});
}
int ProgramBackground::outroFor(const QString& id) const {
    for(const auto& b:beds_)if(b->id==id)return b->program.outroMs;
    return 0;
}
void ProgramBackground::setMaster(double volume,bool muted){
    master_=std::clamp(volume,0.,1.);muted_=muted;
}
void ProgramBackground::setPaused(bool pause){
    if(paused_==pause)return;
    paused_=pause;
    for(const auto& b:beds_){
        if(pause){b->pausedAt=b->clock.elapsed();b->player->pause();}
        else{b->pausedTotal+=b->clock.elapsed()-b->pausedAt;b->player->play();}
    }
}
void ProgramBackground::stopAll(){
    timer_.stop();
    for(auto& b:beds_){
        if(b->decoder){b->decoder->stop();b->decoder->deleteLater();b->decoder=nullptr;}
        if(b->output)b->output->setVolume(0);
        if(b->player)b->player->stop();
        if(b->player)b->player->deleteLater();
        if(b->output)b->output->deleteLater();
    }
    beds_.clear();paused_=false;
}
void ProgramBackground::tick(){
    if(paused_)return;
    for(auto it=beds_.begin();it!=beds_.end();){
        auto& b=**it;
        const qint64 now=b.clock.elapsed()-b.pausedTotal;
        if(b.tail && now-b.tailStart>=b.program.outroMs){
            if(b.output)b.output->setVolume(0);
            if(b.decoder){b.decoder->stop();b.decoder->deleteLater();}
            b.player->stop();b.player->deleteLater();b.output->deleteLater();
            it=beds_.erase(it);continue;
        }
        const double base=linear(b.program.bgDb);
        double target=base;
        if(b.tail){
            target=base*std::clamp(1.0-double(now-b.tailStart)/std::max(1,b.program.outroMs),0.0,1.0);
        }else if(!b.speaking){
            target=base*std::clamp(double(now)/std::max(1,b.program.introMs),0.0,1.0);
        }else if(b.program.ducking){
            // Ate terminar o decoder, tratar a locucao como fala continua.
            const qint64 voiceMs=std::max<qint64>(0,now-b.voiceStart);
            bool voice=true;
            if(b.analysisReady){
                const auto i=std::size_t(voiceMs/100);
                voice=i<b.activity.size() && b.activity[i];
            }
            if(voice)b.silenceSince=now;
            const bool hold=now-b.silenceSince<b.program.pauseMs;
            target=hold?base*linear(-b.program.duckDb):base;
        }
        const bool lower=target<b.gain;
        const double step=40.0/std::max(1,lower?b.program.attackMs:b.program.releaseMs);
        b.gain+= (target-b.gain)*std::clamp(step,0.0,1.0);
        if(b.output)b.output->setVolume(std::clamp(b.gain*master_*(muted_?0.0:1.0),0.0,1.0));
        ++it;
    }
    if(beds_.empty())timer_.stop();
}
