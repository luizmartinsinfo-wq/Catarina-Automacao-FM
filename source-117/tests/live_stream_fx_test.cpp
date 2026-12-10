#include "live_stream_fx.hpp"
#include <iostream>
#include <array>
#include <cmath>
#include <cstdlib>
using namespace catarina::livefx;
void check(bool ok,const char* what){if(!ok){std::cerr<<"FAIL: "<<what<<"\n";std::exit(1);}}
void tone(Processor& fx,double level,int seconds){std::array<std::int16_t,9600> b{};for(int n=0;n<seconds*10;++n){for(int i=0;i<4800;++i)b[2*i]=b[2*i+1]=static_cast<std::int16_t>(std::lround(amp(level)*32767*std::sin(i*2*3.141592653589793*1000/48000)));fx.process(b.data(),4800);for(auto x:b)check(std::abs(int(x))<=27572,"sample peak ceiling");}}
int main(){Profile p;p.enabled=true;p.target=-9;for(double level:{-35.,-22.,-5.}){Processor fx(p);tone(fx,level,15);std::cout<<level<<" dBFS sine: "<<fx.input()<<" -> "<<fx.output()<<" LUFS approx; gain "<<fx.gain()<<" dB\n";check(std::abs(fx.output()+9)<1.0,"target convergence");}
Processor fx(p);tone(fx,-30,12);double prior=fx.gain();tone(fx,-100,5);check(fx.silence()>4.5,"silence detector");check(std::abs(fx.gain()-prior)<1.5,"no gain ramp in silence");tone(fx,-3,15);check(std::abs(fx.output()+9)<1.0,"loud after quiet");
p.automatic=false;p.compress=false;p.gain=12;Processor manual(p);tone(manual,-35,10);check(std::abs(manual.output()-manual.input()-12)<.2,"manual +12dB");std::cout<<"PASS manual, silence, loud after quiet, peak protection\n";}
