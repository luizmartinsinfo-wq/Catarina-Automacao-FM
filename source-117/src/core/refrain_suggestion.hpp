#pragma once
#include "refrain_range.hpp"
#include <vector>
#include <cmath>
#include <limits>
namespace catarina {
// One observation per second. Local acoustic heuristic, not a semantic chorus classifier.
struct RefrainFeature { double rms=0, peak=0, motion=0, pulse=0; };
inline std::optional<RefrainRange> suggestRefrain(const std::vector<RefrainFeature>& f,int seconds=15){
    const int n=int(f.size()); seconds=std::clamp(seconds,5,60);
    if(n<seconds+8)return std::nullopt;
    double maximum=0;for(auto& a:f)maximum=std::max(maximum,a.rms);
    if(maximum<0.008)return std::nullopt;
    const int first=std::max(3,n/9),last=std::min(n-seconds-2,n*4/5);
    const int compare=std::min(seconds,10);double best=-1e9;int pick=-1;
    for(int i=first;i<=last;++i){
        double energy=0,pulse=0,texture=0;
        for(int k=0;k<seconds;++k){energy+=f[i+k].rms; pulse+=f[i+k].pulse;texture+=f[i+k].motion;}
        energy/=seconds*maximum; pulse/=seconds*maximum;texture/=seconds*maximum;
        if(energy<0.12)continue;
        double repeat=0;
        for(int j=first;j<=last;j+=2){
            if(std::abs(i-j)<seconds+3)continue;
            double distance=0,other=0;
            for(int k=0;k<compare;++k){const auto& a=f[i+k];const auto& b=f[j+k];
                distance+=std::abs(a.rms-b.rms)+.4*std::abs(a.peak-b.peak)+.7*std::abs(a.motion-b.motion)+.7*std::abs(a.pulse-b.pulse);other+=b.rms;}
            if(other/compare/maximum<.12)continue;
            repeat=std::max(repeat,std::exp(-3*distance/(compare*maximum)));
        }
        const double rise=(f[i].rms-f[std::max(0,i-2)].rms)/maximum;
        const double score=1.2*repeat+.7*energy+.22*std::min(1.,pulse)+.12*std::min(1.,texture)+.13*std::clamp(rise,-1.,1.)-.15*double(i)/n;
        if(score>best){best=score;pick=i;}
    }
    if(pick<0)return std::nullopt;
    return RefrainRange{1000LL*pick,1000LL*(pick+seconds)};
}
}
