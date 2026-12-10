#include "marker_wave_clock.hpp"
#include "refrain_range.hpp"
#include <cmath>
#include <iostream>
#define CHECK(x) do {if(!(x)){std::cerr<<"failed: " #x "\n";return 1;}}while(false)
int main(){
    catarina::MarkerWaveClock clock;
    CHECK(clock.append(44100,44100)==0);
    CHECK(clock.append(44100,44100)==1000000);
    CHECK(clock.append(48000,48000)==2000000);
    CHECK(clock.elapsedUs()==3000000);
    catarina::MarkerWaveClock mp3;
    for(int i=0;i<7000;++i)mp3.append(1152,44100);
    CHECK(std::abs(mp3.elapsedUs()-182857142LL)<=1);
    CHECK(mp3.append(0,0)==mp3.elapsedUs());
    using catarina::editRefrainRange;
    auto r=editRefrainRange(96000,15000,187000,true);CHECK(r.startMs==96000&&r.endMs==111000);
    r=editRefrainRange(96000,64100,187000,false,15,111000);CHECK(r.endMs==111000);
    r=editRefrainRange(185000,15000,187000,true);CHECK(r.startMs==185000&&r.endMs==187000);
    r=editRefrainRange(12000,300000,187000,false);CHECK(r.endMs==187000);
    r=editRefrainRange(187000,300000,187000,true);CHECK(r.startMs==186999&&r.endMs==187000);
    std::cout<<"11 checks OK\n";
}
