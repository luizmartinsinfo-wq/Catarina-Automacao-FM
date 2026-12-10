#include "tts_voice_fx.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <vector>
#include <cstring>
using namespace catarina::ttsfx;
void p16(std::uint8_t* p,std::uint16_t v){p[0]=v&255;p[1]=(v>>8)&255;}
void p32(std::uint8_t* p,std::uint32_t v){for(int n=0;n<4;n++)p[n]=(v>>(8*n))&255;}
std::vector<std::uint8_t> generate(int sampleRate=24000,double amplitude=0.035,int len=24000){
    std::vector<std::uint8_t> w(44+len*2,0);
    std::memcpy(w.data(),"RIFF",4);p32(w.data()+4,36+len*2);
    std::memcpy(w.data()+8,"WAVEfmt ",8);
    p32(w.data()+16,16);p16(w.data()+20,1);p16(w.data()+22,1);
    p32(w.data()+24,sampleRate);p32(w.data()+28,sampleRate*2);
    p16(w.data()+32,2);p16(w.data()+34,16);
    std::memcpy(w.data()+36,"data",4);p32(w.data()+40,len*2);
    for(int i=0;i<len;i++){
      const double a=amplitude*std::sin(2*3.141592653589793*440*i/sampleRate);
      put16(w.data()+44+i*2,static_cast<std::int16_t>(a*32767));
    }
    return w;
}
int main(){
    auto w=generate();const auto old=w;
    const auto result=process(w,{12,1.0,true});
    assert(result.processed && w.size()==old.size());
    assert(std::memcmp(w.data(),"RIFF",4)==0 && w!=old);
    assert(result.rmsAfter > result.rmsBefore * 3.9);
    assert(result.clippedSamples==0);
    // Um pico isolado NAO pode reduzir nenhuma outra amostra.
    auto quiet=generate(24000,0.035), spike=quiet;
    put16(spike.data()+44+1000*2,32000);
    const auto q=process(quiet,{18,1.0,false});
    const auto peak=process(spike,{18,1.0,false});
    assert(q.processed && peak.processed && peak.clippedSamples==1);
    assert(peak.totalSamples==24000);
    for(int i=0;i<24000;++i) if(i!=1000)
        assert(read16(quiet.data()+44+i*2)==read16(spike.data()+44+i*2));
    assert(read16(spike.data()+44+1000*2)==32767);
    auto loud=generate(24000,0.98);
    const auto high=process(loud,{24,1.5,true});
    assert(high.processed && high.clippedSamples>0 && high.peakAfter<=1.0);
    auto g12=generate(),g18=g12,g24=g12;
    const auto a=process(g12,{12,1.0,true});
    const auto b=process(g18,{18,1.0,true});
    const auto c=process(g24,{24,1.0,true});
    assert(a.rmsAfter<b.rmsAfter && b.rmsAfter<c.rmsAfter);
    auto invalid=generate();invalid[0]='X';const auto unchanged=invalid;
    assert(!process(invalid,{}).processed && invalid==unchanged);
    auto truncated=generate();truncated.resize(44+16);
    assert(!process(truncated,{}).processed);
    std::printf("REV6.8.2: PASSOU. RMS +12 dB: %.4f -> %.4f; +18: %.4f; +24: %.4f. Pico isolado: %zu amostra saturada, demais identicas.\n",a.rmsBefore,a.rmsAfter,b.rmsAfter,c.rmsAfter,peak.clippedSamples);
}
