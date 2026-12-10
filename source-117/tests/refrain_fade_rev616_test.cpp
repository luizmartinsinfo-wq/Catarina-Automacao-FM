#include "refrain_fade.hpp"
#include <cstdlib>
#include <cmath>
#include <iostream>
using namespace catarina::refrain;
int main(){
    const int rate=48000;const int n=rate*15;
    auto check=[](bool x){if(!x)std::exit(1);};
    check(clipGain(0,n,rate)==0);check(clipGain(n-1,n,rate)==0);
    check(clipGain(rate,n,rate)==1);check(clipGain(n-rate*2,n,rate)==1);
    check(std::abs(clipGain(n-rate/2-1,n,rate)-.5)<.001);
    check(fadeSample(-20000,n-rate/2-1,n,rate)==-10000);
    check(fadeSample(32767,n-1,n,rate)==0);
    check(clipGain(0,10,rate)==0&&clipGain(9,10,rate)==0);
    check(clipGain(-1,n,rate)==0&&clipGain(n,n,rate)==0);
    check(frameAtOrAfter(0,0,rate,480)==0);
    check(frameAtOrAfter(100,0,rate,480)==480);
    check(frameAtOrAfter(101,100000,rate,480)==48);
    check(frameAtOrAfter(100,100001,rate,480)==0);
    check(frameAtOrAfter(101,100001,44100,480)==45);
    std::cout<<"Fade exclusivo do refrão: OK\n";
}
