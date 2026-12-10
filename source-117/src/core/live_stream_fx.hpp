#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstddef>
namespace catarina::livefx {
// 48 kHz stereo. Approximate short-term BS.1770 weighted loudness, not integrated LUFS.
struct Profile { bool enabled=false, automatic=true, compress=true; int target=-9, style=2; double gain=0; int retries=1, silenceSeconds=30; };
inline Profile sanitize(Profile p){p.target=std::clamp(p.target,-23,-8);p.style=std::clamp(p.style,0,3);p.gain=std::isfinite(p.gain)?std::clamp(p.gain,-20.,20.):0.;p.retries=std::clamp(p.retries,0,5);p.silenceSeconds=std::clamp(p.silenceSeconds,0,120);return p;}
inline double db(double power){return -0.691+10*std::log10(std::max(1e-12,power));}
inline double amp(double d){return std::pow(10.,d/20.);}
struct Biquad {double b0,b1,b2,a1,a2,z1=0,z2=0;double step(double x){double y=b0*x+z1;z1=b1*x-a1*y+z2;z2=b2*x-a2*y;return y;}};
struct KChannel {Biquad shelf{1.53512485958697,-2.69169618940638,1.19839281085285,-1.69065929318241,.73248077421585}; Biquad hp{1,-2,1,-1.99004745483398,.99007225036621}; double step(double x){return hp.step(shelf.step(x));}};
struct Meter {std::array<KChannel,2> k{}; double power=0; bool valid=false; double block(const std::int16_t* samples,std::size_t frames){double sum=0;for(std::size_t i=0;i<frames;++i)for(int c=0;c<2;++c){const double y=k[c].step(samples[i*2+c]/32768.);sum+=y*y;}return frames?sum/frames:0;} void update(double x,double seconds){if(!valid){power=x;valid=true;}else power+=(x-power)*(1-std::exp(-seconds/1.0));} double loudness()const{return db(power);} };
class Processor {
    Profile p_; Meter in_,out_,compressed_; double agc_=0,applied_=1,comp_=1,lim_=1,controlPower_=0; bool haveControl_=false; double silent_=0;
public:
    explicit Processor(Profile p={}):p_(sanitize(p)){}
    double input()const{return in_.loudness();}double output()const{return out_.loudness();}double gain()const{return agc_;}double silence()const{return silent_;}
    // Fixed blocks up to 100ms. Freeze AGC during silence; maximum boost +30 dB.
    void process(std::int16_t* samples,std::size_t frames){if(!frames)return;const double dt=frames/48000.;const double power=in_.block(samples,frames);in_.update(power,dt);const bool signal=db(power)>-55.;silent_=signal?0:silent_+dt;
        const double thresholds[]{.32,.24,.18,.15}, ratios[]{1.8,2.5,3.5,4.};
        const double attack=1-std::exp(-1./(48000*.006)), release=1-std::exp(-1./(48000*.14));
        if(p_.compress)for(std::size_t i=0;i<frames;++i){const double l=samples[2*i]/32768.,r=samples[2*i+1]/32768.;const double peak=std::max(std::abs(l),std::abs(r));const double wanted=peak>thresholds[p_.style]?std::pow(thresholds[p_.style]/peak,1-1/ratios[p_.style]):1.;comp_+=(wanted-comp_)*(wanted<comp_?attack:release);samples[2*i]=static_cast<std::int16_t>(std::lround(samples[2*i]*comp_));samples[2*i+1]=static_cast<std::int16_t>(std::lround(samples[2*i+1]*comp_));}
        const double control=compressed_.block(samples,frames);
        if(signal){if(!haveControl_){controlPower_=control;haveControl_=true;}else controlPower_+=(control-controlPower_)*(1-std::exp(-dt/1.5));}
        const double target=std::clamp(p_.target+p_.gain,-43.,-8.);
        const double desired=p_.automatic&&haveControl_?std::clamp(target-db(controlPower_),-30.,30.):p_.automatic?0:p_.gain;
        if(signal||!p_.automatic)agc_+=std::clamp(desired-agc_,-12*dt,6*dt);
        const double g=amp(agc_), smooth=1-std::exp(-1./(48000*.03)), limiterRelease=1-std::exp(-1./(48000*.08));
        constexpr double ceiling=.8413951416; // -1.5 dBFS sample peaks, not true peak.
        for(std::size_t i=0;i<frames;++i){applied_+=(g-applied_)*smooth;double l=samples[2*i]/32768.*applied_,r=samples[2*i+1]/32768.*applied_;const double peak=std::max(std::abs(l),std::abs(r));const double wanted=peak>ceiling?ceiling/peak:1.;if(wanted<lim_)lim_=wanted;else lim_+=(wanted-lim_)*limiterRelease;
            samples[2*i]=static_cast<std::int16_t>(std::lround(std::clamp(l*lim_,-ceiling,ceiling)*32767));samples[2*i+1]=static_cast<std::int16_t>(std::lround(std::clamp(r*lim_,-ceiling,ceiling)*32767));}
        out_.update(out_.block(samples,frames),dt);
    }
};
}
