#include "mix_policy.hpp"
#include <iostream>
#include <stdexcept>
using namespace catarina;
void check(bool good,const char* message){if(!good)throw std::runtime_error(message);}
int main(){
try{
    mix::Globals g;
    check(g.music.style==mix::Style::DryOverlap && g.music.overlapMs==5000,"music dry 5s default");
    check(g.vinheta.style==mix::Style::DryOverlap,"vinheta dry default");
    check(g.commercial.overlapMs==2000,"commercial dry 2s default");
    check(&mix::category(g,ItemType::Vinheta)==&g.vinheta,"vinheta category");
    check(&mix::category(g,ItemType::Commercial)==&g.commercial,"commercial category");
    check(&mix::category(g,ItemType::Pause)==&g.other,"other category");
    std::string error;
    check(mix::validProfile(g.music,error),"default valid");
    auto invalid=g.music;invalid.overlapMs=-1;
    check(!mix::validProfile(invalid,error),"negative not permitted");
    invalid=g.music;invalid.duckDb=37;
    check(!mix::validProfile(invalid,error),"unsafe ducking rejected");
    invalid=g.music;invalid.style=static_cast<mix::Style>(9);
    check(!mix::validProfile(invalid,error),"unknown style rejected");
    mix::Profile optedInFade{mix::Style::Crossfade,2000,0,2000,2000};
    auto c=mix::previewCrossfade(200000,180000,optedInFade);
    check(c.has_value(),"crossfade available");
    check(c->overlapMs==2000 && c->secondStartMs==198000,"crossfade 2s overlap");
    check(c->firstEndMs==200000 && c->secondEndMs==378000,"no truncate full duration");
    check(!mix::previewCrossfade(0,180000,g.music),"unknown duration fail safe");
    mix::Profile fifty=optedInFade;fifty.overlapMs=50000;
    auto limited=mix::previewCrossfade(60000,40000,fifty);
    check(limited&&limited->overlapMs==20000,"overlap clamped to half tracks");
    auto dry=mix::previewCrossfade(10000,10000,g.commercial);
    check(dry&&!dry->simultaneous&&dry->secondStartMs==10000,"sequential preserved");
    auto bridge=g.vinheta;bridge.style=mix::Style::Bridge;
    bridge.overlapMs=10000;bridge.duckDb=8;
    auto p=mix::previewBridge(180000,16000,200000,bridge,optedInFade);
    check(p&&p->musicAEndMs==180000,"first song full");
    check(p->vinhetaStartMs==172000&&p->vinhetaEndMs==188000,"vinheta straddles end");
    check(p->musicBStartMs==178000&&p->musicBEndMs==378000,"second song starts under stinger and music crossfade");
    check(p->leadOverAms==8000&&p->tailOverBms==10000,"stinger overlays both songs");
    check(p->overlapMusicABms==2000,"three simultaneous decks for 2 seconds");
    check(p->duckDb==8,"ducking forwarded");
    bridge.overlapMs=0;auto same=mix::previewBridge(180000,16000,200000,bridge,optedInFade);
    check(same&&same->vinhetaStartMs==180000,"zero overlap does not start early");
    check(same->overlapMusicABms==0,"no triple overlap without stinger lead");
    bridge.style=mix::Style::Crossfade;
    check(!mix::previewBridge(180000,16000,200000,bridge,g.music),"not a bridge unless requested");
    std::cout<<"Mix Policy V0.12 24 checks passed\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<"\n";return 1;}
}
