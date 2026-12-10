#include "audiomixer.h"
#include <QtEndian>
#include <QSaveFile>
#include <cmath>
#include <cstring>
#include <algorithm>
#include <QtConcurrent/QtConcurrent>

namespace {
constexpr int kRate = 44100;
constexpr qint64 kMaxFrames = qint64(44100) * 8 * 60; // max 8 minutos por fonte
float sampleValue(const char* p, QAudioFormat::SampleFormat type) {
    switch (type) {
    case QAudioFormat::UInt8: return (static_cast<quint8>(*p) - 128.f) / 128.f;
    case QAudioFormat::Int16: { qint16 v; std::memcpy(&v,p,2); return float(v) / 32768.f; }
    case QAudioFormat::Int32: { qint32 v; std::memcpy(&v,p,4); return float(double(v) / 2147483648.0); }
    case QAudioFormat::Float: { float v; std::memcpy(&v,p,4); return std::isfinite(v) ? std::clamp(v,-1.f,1.f) : 0.f; }
    default: return 0.f;
    }
}
void writeLE16(QIODevice& device, quint16 val) {
    uchar b[2]; qToLittleEndian<quint16>(val,b); device.write(reinterpret_cast<const char*>(b),2);
}
void writeLE32(QIODevice& device, quint32 val) {
    uchar b[4]; qToLittleEndian<quint32>(val,b); device.write(reinterpret_cast<const char*>(b),4);
}
float readStereo(const QVector<float>& s,int rate,qint64 outputFrame,int channel,bool loop) {
    if(s.isEmpty() || rate<=0) return 0.f;
    const qint64 count=s.size()/2;
    if(count<=0) return 0.f;
    const double position=double(outputFrame)*rate/kRate;
    qint64 i=qint64(position);
    const double alpha=position-double(i);
    if(loop) i%=count;
    else if(i>=count) return 0.f;
    qint64 j=i+1;
    if(loop)j%=count; else j=std::min(j,count-1);
    return float(s[int(i*2+channel)]*(1.0-alpha)+s[int(j*2+channel)]*alpha);
}
}

AudioMixer::~AudioMixer() {
    if(worker_)worker_->waitForFinished();
}
void AudioMixer::postProgress(int percent, const QString& stage) {
    QMetaObject::invokeMethod(this,[this,percent,stage]{
        if(running_ && progress_)progress_(percent,stage);
    },Qt::QueuedConnection);
}
void AudioMixer::begin(const MixSettings& opts,std::function<void(bool,QString)> completed,
                       std::function<void(int,QString)> progress) {
    if(running_) { completed(false,"Ja existe uma mixagem em andamento."); return; }
    settings_=opts; callback_=std::move(completed); progress_=std::move(progress); voice_={}; music_={}; readingMusic_=false; failed_=false;running_=true;
    if(!QFileInfo::exists(settings_.voiceFile)){fail("Selecione um arquivo de voz existente.");return;}
    if(!settings_.musicFile.isEmpty() && !QFileInfo::exists(settings_.musicFile)){fail("Trilha nao encontrada no disco.");return;}
    if(progress_)progress_(0,"Decodificando a voz...");
    decode(settings_.voiceFile);
}
void AudioMixer::decode(const QString& filename) {
    decoder_=new QAudioDecoder(this);
    if(!decoder_->isSupported()){fail("O decodificador de audio do Qt nao esta disponivel. Confira o plugin multimedia do Qt.");return;}
    decoder_->setSource(QUrl::fromLocalFile(filename));
    connect(decoder_,&QAudioDecoder::bufferReady,this,[this]{receiveBuffer();});
    connect(decoder_,&QAudioDecoder::finished,this,[this]{finishDecode();});
    connect(decoder_,qOverload<QAudioDecoder::Error>(&QAudioDecoder::error),this,[this](QAudioDecoder::Error){
        if(!failed_)fail("Falha ao decodificar audio: "+decoder_->errorString());
    });
    decoder_->start();
}
void AudioMixer::receiveBuffer() {
    if(!decoder_ || failed_)return;
    const QAudioBuffer buffer=decoder_->read();
    if(!buffer.isValid() || buffer.frameCount()<=0)return;
    auto& clip=readingMusic_?music_:voice_;
    const QAudioFormat fmt=buffer.format();
    const int channels=fmt.channelCount();
    const int rate=fmt.sampleRate();
    const auto type=fmt.sampleFormat();
    const int bps=fmt.bytesPerSample();
    if(channels<1 || rate<8000 || bps<1 || type==QAudioFormat::Unknown) {
        fail("Formato PCM nao suportado pelo decodificador Qt.");return;
    }
    if(clip.rate==0)clip.rate=rate;
    if(clip.rate!=rate || qint64(clip.samples.size()/2)+buffer.frameCount()>kMaxFrames){
        fail("Audio muito longo (limite 8 minutos) ou formato variavel.");return;
    }
    const char* base=buffer.constData<char>();
    clip.samples.reserve(clip.samples.size()+buffer.frameCount()*2);
    for(int i=0;i<buffer.frameCount();++i){
        const char* row=base+size_t(i)*size_t(channels)*size_t(bps);
        const float left=sampleValue(row,type);
        const float right=channels>1?sampleValue(row+bps,type):left;
        clip.samples.append(left);
        clip.samples.append(right);
    }
}
void AudioMixer::finishDecode() {
    if(failed_)return;
    if(decoder_){decoder_->deleteLater();decoder_=nullptr;}
    if(!readingMusic_ && !settings_.musicFile.isEmpty()){
        readingMusic_=true;if(progress_)progress_(0,"Decodificando a trilha...");decode(settings_.musicFile);return;
    }
    // A renderizacao longa nao roda na thread da interface.
    if(progress_)progress_(0,"Mixando voz e trilha...");
    worker_=new QFutureWatcher<bool>(this);
    auto* watcher=worker_;
    connect(watcher,&QFutureWatcher<bool>::finished,this,[this,watcher]{
        const bool ok=watcher->result();
        watcher->deleteLater();worker_=nullptr;
        if(!ok){fail(renderError_);return;}
        if(progress_)progress_(100,"Mixagem concluida.");
        succeed("Audio mixado e salvo em: "+settings_.outputFile);
    });
    watcher->setFuture(QtConcurrent::run([this]{return render(renderError_);}));
}
void AudioMixer::fail(const QString& message) {
    if(failed_)return;failed_=true;running_=false;
    if(decoder_){decoder_->disconnect(this);decoder_->stop();decoder_->deleteLater();decoder_=nullptr;}
    auto callback=std::move(callback_);if(callback)callback(false,message);
}
void AudioMixer::succeed(const QString& message) {
    running_=false;
    auto callback=std::move(callback_);if(callback)callback(true,message);
}
bool AudioMixer::render(QString& error) {
    if(voice_.rate<8000 || voice_.samples.size()<2){error="Voz sem amostras PCM validas.";return false;}
    if(!settings_.musicFile.isEmpty() && (music_.rate<8000 || music_.samples.size()<2)){
        error="Trilha sem amostras PCM validas.";return false;
    }
    const qint64 voiceFrames=qint64(voice_.samples.size()/2)*kRate/voice_.rate;
    const bool hasMusic=!settings_.musicFile.isEmpty();
    const qint64 endFrames=voiceFrames+(hasMusic?kRate*2:0);
    if(endFrames<=0 || endFrames>kRate*8*60){error="Tempo da mixagem invalido ou superior a 8 minutos.";return false;}
    double voicePeak=0;
    for(const float sample : voice_.samples)voicePeak=std::max(voicePeak,double(std::abs(sample)));
    // Aumenta ate no maximo 4x, com limite de pico proprio para voz.
    const double norm=settings_.normalizeVoice && voicePeak>0.0001?
          std::min(4.0,0.85/voicePeak):1.0;
    const double gainVoice=settings_.voiceGain*norm;
    const double gainMusic=settings_.musicGain;
    const qint64 fadeLen=qint64(kRate*1.3), inLen=qint64(kRate*0.35);
    double envelope=0.0;
    auto valueAt=[&](qint64 i,int ch,double& env)->double{
        const double speech=(i<voiceFrames?readStereo(voice_.samples,voice_.rate,i,ch,false):0.0)*gainVoice;
        const double detector=(i<voiceFrames?std::abs(readStereo(voice_.samples,voice_.rate,i,0,false)) : 0.0)*norm;
        // Ataque rapido, soltura suave. Sem alterar a voz.
        const double coeff=detector>env?0.006:0.00018;
        env+=(detector-env)*coeff;
        double music=0.0;
        if(hasMusic){
            const double duck=settings_.ducking?(1.0-(1.0-settings_.duckFactor)*std::clamp(env*20.0,0.0,1.0)):1.0;
            double fade=1.0;
            if(settings_.fadeMusic){
                fade=std::min(1.0,double(i)/double(inLen));
                if(endFrames-i<fadeLen)fade*=std::max(0.0,double(endFrames-i)/double(fadeLen));
            }
            music=readStereo(music_.samples,music_.rate,i,ch,settings_.loopMusic)*gainMusic*duck*fade;
        }
        return speech+music;
    };
    double maxPeak=0.0;
    const qint64 progressStep=std::max<qint64>(1,endFrames/40);
    for(qint64 i=0;i<endFrames;++i){
        if(i%progressStep==0)postProgress(int(i*40/endFrames),"Analisando picos da mixagem...");
        double l=valueAt(i,0,envelope),r=valueAt(i,1,envelope);
        maxPeak=std::max(maxPeak,std::max(std::abs(l),std::abs(r)));
    }
    const double limiter=maxPeak>0.89125?0.89125/maxPeak:1.0; // -1dBFS
    QSaveFile out(settings_.outputFile);
    if(!out.open(QIODevice::WriteOnly)){error="Nao foi possivel criar o WAV na pasta selecionada: "+out.errorString();return false;}
    const quint64 payloadBytes=quint64(endFrames)*4;
    if(payloadBytes>0xFFFFFF00ULL){error="Audio WAV muito longo.";return false;}
    out.write("RIFF",4);writeLE32(out,quint32(36+payloadBytes));out.write("WAVEfmt ",8);
    writeLE32(out,16);writeLE16(out,1);writeLE16(out,2);writeLE32(out,kRate);writeLE32(out,kRate*4);
    writeLE16(out,4);writeLE16(out,16);out.write("data",4);writeLE32(out,quint32(payloadBytes));
    envelope=0.0;
    QByteArray chunk;chunk.reserve(65536);
    for(qint64 i=0;i<endFrames;++i){
        if(i%progressStep==0)postProgress(40+int(i*59/endFrames),"Exportando WAV...");
        for(int ch=0;ch<2;++ch){
            const double x=std::clamp(valueAt(i,ch,envelope)*limiter,-1.0,0.99997);
            const qint16 v=qint16(std::lround(x*32767.0));
            chunk.append(char(quint16(v)&0xff));chunk.append(char((quint16(v)>>8)&0xff));
        }
        if(chunk.size()>=65536){if(out.write(chunk)!=chunk.size()){error="Falha ao escrever WAV.";out.cancelWriting();return false;}chunk.clear();}
    }
    if(!chunk.isEmpty() && out.write(chunk)!=chunk.size()){
        error="Falha na gravacao final do WAV.";out.cancelWriting();return false;
    }
    if(!out.commit()){error="Falha ao finalizar WAV: "+out.errorString();return false;}
    return true;
}
