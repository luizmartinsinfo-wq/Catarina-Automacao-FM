#include "mix_engine.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
using namespace catarina::mix;
#define CHECK(x) do {if(!(x)){std::fprintf(stderr,"FALHOU linha %d: %s\n",__LINE__,#x);std::exit(1);}}while(false)
static void validGains(const LivePreviewGains& g){
    CHECK(g.a>=0&&g.a<=1);CHECK(g.b>=0&&g.b<=1);CHECK(g.v>=0&&g.v<=1);
    CHECK(g.a+g.b+g.v<=1.0000001);
}
int main(){
    Globals global;
    // Ensaio do motor LEGADO com fade explicitamente selecionado; padrao do AR e seco.
    const Profile explicitLegacyFade{Style::Crossfade,2000,0,2000,2000};
    CHECK(!planLivePreview(-1,1000,0,explicitLegacyFade,explicitLegacyFade,global.vinheta).has_value());
    auto basic=planLivePreview(10000,15000,0,explicitLegacyFade,explicitLegacyFade,global.vinheta);
    CHECK(basic.has_value());CHECK(basic->startB==8000);CHECK(basic->end==23000);
    CHECK(gainsAt(*basic,0).a==1);CHECK(gainsAt(*basic,7999).b==0);
    CHECK(gainsAt(*basic,8000).b==0);CHECK(gainsAt(*basic,9000).a>0);
    CHECK(gainsAt(*basic,9000).b>0);CHECK(gainsAt(*basic,10000).a==0);
    CHECK(gainsAt(*basic,22999).b>0);CHECK(gainsAt(*basic,23000).b==0);
    auto shortTrack=planLivePreview(500,1000,0,explicitLegacyFade,explicitLegacyFade,global.vinheta);
    CHECK(shortTrack.has_value());CHECK(shortTrack->startB==250);
    Profile bridge{Style::Bridge,10000,9,300,300};
    auto three=planLivePreview(120000,140000,16000,explicitLegacyFade,explicitLegacyFade,bridge);
    CHECK(three.has_value());CHECK(three->bridge);
    CHECK(three->startV==112000);CHECK(three->startB==118000);
    bool threeLive=false;
    for(std::int64_t t=0;t<three->end;t+=29){
        auto g=gainsAt(*three,t);validGains(g);
        if(g.a>0&&g.v>0&&g.b>0)threeLive=true;
    }
    CHECK(threeLive);
    CHECK(!planLivePreview(10000,10000,16000,explicitLegacyFade,explicitLegacyFade,global.vinheta).has_value());
    Profile sequential{Style::Sequential,0,0,0,0};
    auto plain=planLivePreview(10000,6000,0,sequential,sequential,global.vinheta);
    CHECK(plain.has_value());CHECK(plain->startB==10000);
    CHECK(gainsAt(*plain,9999).a==1);CHECK(gainsAt(*plain,10000).b==1);
    CHECK(gainsAt(*plain,10000).a==0);
    CHECK(gainsAt(*three,three->end+100).a==0);
    CHECK(gainsAt(*three,three->end+100).b==0);
    CHECK(gainsAt(*three,three->end+100).v==0);
    std::puts("MixEngineV013: 2 decks, 3 decks, bridge, ducking, limites, sem corte, OK");
}
