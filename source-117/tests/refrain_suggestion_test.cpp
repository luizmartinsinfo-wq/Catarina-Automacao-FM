#include "refrain_suggestion.hpp"
#include <iostream>
using namespace catarina;
int main(){
    if(suggestRefrain(std::vector<RefrainFeature>(100)))return 1;
    if(suggestRefrain(std::vector<RefrainFeature>(10,{.4,.7,.15,.1}),15))return 2;
    std::vector<RefrainFeature> music(180,{.06,.1,.01,.01});
    for(int i=0;i<20;++i){const double value=.4+.05*(i%4);music[40+i]=music[105+i]={value,.85,.16,.13};}
    const auto r=suggestRefrain(music,15);
    if(!r||r->endMs-r->startMs!=15000||!((r->startMs>=38000&&r->startMs<=47000)||(r->startMs>=103000&&r->startMs<=112000)))return 3;
    const auto longRange=suggestRefrain(music,100);if(!longRange||longRange->endMs-longRange->startMs!=60000||longRange->endMs>180000)return 4;
    std::cout<<"4 checks passed: silence, short audio, repeated high-energy region, duration bounds\n";
}
