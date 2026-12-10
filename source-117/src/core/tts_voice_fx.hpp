#pragma once
// REV6.8: processamento offline e deterministico de PCM16 WAV da API Google.
// Sem dependencia externa, chamadas de rede ou modificacao da playlist.
// Nao processar formatos desconhecidos: conservar o WAV valido original.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace catarina::ttsfx {
struct Settings {
    double gainDb=12.0;
    double voiceLevel=1.0; // volume do locutor (100% = referencia)
    bool compressor=true;
};
struct Result {bool processed=false; double peakBefore=0,peakAfter=0,rmsBefore=0,rmsAfter=0; std::size_t clippedSamples=0,totalSamples=0;};
inline std::uint16_t u16(const std::uint8_t* p){return std::uint16_t(p[0])|(std::uint16_t(p[1])<<8);}
inline std::uint32_t u32(const std::uint8_t* p){return std::uint32_t(p[0])|(std::uint32_t(p[1])<<8)|(std::uint32_t(p[2])<<16)|(std::uint32_t(p[3])<<24);}
inline std::int16_t read16(const std::uint8_t* p){return std::int16_t(u16(p));}
inline void put16(std::uint8_t* p,std::int16_t v){
    const auto u=static_cast<std::uint16_t>(v);p[0]=std::uint8_t(u&255);p[1]=std::uint8_t(u>>8);
}
inline Result process(std::vector<std::uint8_t>& wav,Settings cfg){
    Result result;
    if(wav.size()<44 || std::memcmp(wav.data(),"RIFF",4)!=0 ||
       std::memcmp(wav.data()+8,"WAVE",4)!=0)return result;
    std::size_t fmt=0,data=0,dataSize=0;
    for(std::size_t pos=12;pos+8<=wav.size();){
        const auto size=std::size_t(u32(wav.data()+pos+4));
        if(size>wav.size()-pos-8)return result;
        if(std::memcmp(wav.data()+pos,"fmt ",4)==0){fmt=pos+8;}
        if(std::memcmp(wav.data()+pos,"data",4)==0){data=pos+8;dataSize=size;}
        const std::size_t step=8+size+(size&1);
        if(step>wav.size()-pos)break;
        pos+=step;
    }
    if(!fmt || !data || dataSize<2 || fmt+16>wav.size() ||
       u16(wav.data()+fmt)!=1 || u16(wav.data()+fmt+14)!=16)return result;
    const auto channels=u16(wav.data()+fmt+2);
    const auto rate=u32(wav.data()+fmt+4);
    if((channels!=1&&channels!=2)||rate<8000||rate>192000 ||
       dataSize%(2*channels)!=0 || data+dataSize>wav.size())return result;
    const auto frames=dataSize/(2*channels);
    if(frames<128)return result;
    const double baseGain=std::pow(10.0,std::clamp(cfg.gainDb,0.0,24.0)/20.0) *
        std::clamp(cfg.voiceLevel,0.5,1.5);
    const double threshold=std::pow(10.0,-20.0/20.0);
    const double aAttack=std::exp(-1.0/(0.007*rate));
    const double aRelease=std::exp(-1.0/(0.14*rate));
    double detector=0, priorGain=1.0, sumBefore=0, sumAfter=0;
    std::vector<double> samples(frames*channels);
    for(std::size_t i=0;i<frames;++i){
        double framePeak=0;
        for(unsigned ch=0;ch<channels;++ch){
            const auto index=i*channels+ch;
            const double sample=double(read16(wav.data()+data+index*2))/32768.0;
            samples[index]=sample;
            framePeak=std::max(framePeak,std::abs(sample));
            result.peakBefore=std::max(result.peakBefore,std::abs(sample));
            sumBefore+=sample*sample;
        }
        detector=(framePeak>detector?aAttack:aRelease)*detector+
                 (1.0-(framePeak>detector?aAttack:aRelease))*framePeak;
        double reduction=1.0;
        if(cfg.compressor && detector>threshold)
            reduction=std::pow(threshold/detector,0.58); // ratio ~2.4:1
        // Limitacao de variacao do ganho entre quadros adjacentes (sem clicks).
        const double smoothing=reduction<priorGain?0.08:0.002;
        priorGain+=(reduction-priorGain)*smoothing;
        for(unsigned ch=0;ch<channels;++ch){
            auto& value=samples[i*channels+ch];
            value*=baseGain*priorGain;
            result.peakAfter=std::max(result.peakAfter,std::abs(value));
        }
    }
    // Sem normalizacao por pico e sem limitador. Nunca reduzir o arquivo
    // inteiro por causa de uma amostra. PCM16 tem faixa finita: saturar
    // somente amostras fora da faixa e registrar a quantidade.
    result.peakAfter=0;
    for(std::size_t i=0;i<samples.size();++i){
        if(samples[i]>1.0 || samples[i]<-1.0)++result.clippedSamples;
        const double x=std::clamp(samples[i],-1.0,1.0);
        result.peakAfter=std::max(result.peakAfter,std::abs(x));
        sumAfter+=x*x;
        put16(wav.data()+data+i*2,static_cast<std::int16_t>(std::lround(x*32767.0)));
    }
    result.rmsBefore=std::sqrt(sumBefore/samples.size());
    result.rmsAfter=std::sqrt(sumAfter/samples.size());
    result.totalSamples=samples.size();
    result.processed=true;
    return result;
}
} // namespace catarina::ttsfx
