#include "stamp_mix.hpp"
#include <cmath>
#include <iostream>
using namespace catarina::stampmix;
int main(){int errors=0;auto check=[&](bool ok,const char* msg){if(!ok){++errors;std::cerr<<msg<<'\n';}};
check(envelope(0,1000,1000,100,100)==0,"start");check(envelope(50,1000,1000,100,100)==.5,"attack");check(envelope(500,1000,1000,100,100)==1,"plateau");check(envelope(999,1000,1000,100,100)==0,"end");check(envelope(0,1000,1000,0,0)==1,"no fade");check(envelope(-1,1000,1000,0,0)==0,"outside");check(overlay(10000,10000,.7,1,1)==17000,"sum");check(overlay(10000,10000,.7,.5,1)==12000,"volume");check(overlay(10000,10000,.7,.5,0)==10000,"outside fade");check(sample(50000)==32767&&sample(-50000)==-32768,"clip bounds");check(sample(-100.6)==-101,"round");return errors?1:0;}
