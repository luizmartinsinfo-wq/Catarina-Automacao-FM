#include "marker_timing.hpp"
#include "playlist_mix_lab.hpp"
#include <iostream>
using namespace catarina;
using namespace catarina::mix;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<#x<<"\n";return 1;}}while(0)
int main(){Globals g;std::string why;auto speech=g.locucao;speech.protectSpeech=true;
    PlaybackWindow news{0,90000,90000,85000,2000};PlaybackWindow music{0,180000,180000,175000,5000};
    auto after=operationalOutgoingProfile(ItemType::Other,ItemType::Music,news,music,speech);
    auto before=operationalOutgoingProfile(ItemType::Music,ItemType::Other,music,news,g.music,true);
    CHECK(after.style==Style::Sequential&&after.overlapMs==0&&after.fadeOutMs==0);
    CHECK(before.style==Style::Sequential&&before.overlapMs==0&&before.fadeInMs==0);
    auto normal=operationalOutgoingProfile(ItemType::Music,ItemType::Music,music,music,g.music);
    CHECK(normal.overlapMs==5000);
    auto plan=planPlaylistMix({{"m",ItemType::Music,180000,g.music},{"news",ItemType::Other,90000,before},{"n",ItemType::Music,180000,after}},false,why);
    CHECK(plan&&plan->cues[1].startMs==180000&&plan->cues[2].startMs==270000&&plan->peakActive==1);
    // A short segue cannot allow an older music deck to overlap protected voice.
    Profile deep{Style::DryOverlap,5000,0,0,0};
    auto p=planPlaylistMix({{"m",ItemType::Music,180000,g.music},{"v",ItemType::Vinheta,8000,deep},{"news",ItemType::Other,90000,before},{"n",ItemType::Music,180000,after}},false,why);
    CHECK(p&&p->cues[2].startMs>=180000&&p->cues[3].startMs==p->cues[2].startMs+90000);
    std::cout<<"PASS protected voice before/after; marked mix cannot override; music unchanged\n";
}
