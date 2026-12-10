#include "timeline.hpp"
#include <cstdlib>
#include <iostream>
using namespace catarina;
static void check(bool ok,const char* m){if(!ok){std::cerr<<m<<'\n';std::exit(1);}}
int main(){
    Block a{"a","2026-12-03",60,BlockType::Musical,"",{{"air","M","a","a.mp3",ItemType::Music,200},{"next","M","b","b.mp3",ItemType::Music,200},{"after","M","c","c.mp3",ItemType::Music,200}}};
    Block b{"b","2026-12-03",120,BlockType::Musical,"",{{"later","M","d","d.mp3",ItemType::Music,200}}};
    Timeline t;check(t.loadEmptySnapshot({a,b}),"load");check(t.startAt("2026-12-03",60),"start");
    auto token=t.contentToken();auto media=t.mediaToken();auto rev=t.revision();int calls=0;
    check(t.protectQueuedIds({"air","next","after"}),"queue before rollback");
    check(t.deleteItemAndPublish("air",[&]{++calls;return true;})==Timeline::DeleteResult::Rejected&&calls==0,"protect air");
    check(t.deleteItemAndPublish("next",[&]{++calls;check(t.upcoming()->id=="after","staged visible");return false;})==Timeline::DeleteResult::PublishFailed,"rollback");
    check(t.contentToken()==token&&t.mediaToken()==media&&t.revision()==rev&&t.current()->id=="air"&&t.upcoming()->id=="next"&&t.blocks()[1].items[0].id=="later","rollback exact");
    check(t.deleteItemAndPublish("next",[&]{++calls;return true;})==Timeline::DeleteResult::Published,"success");
    check(t.revision()==rev+1&&t.contentToken()!=token&&t.mediaToken()!=media&&t.upcoming()->id=="after"&&calls==2,"successor");
    auto movedMedia=t.mediaToken(),movedContent=t.contentToken();
    check(t.moveItem("after","b","later",InsertSide::After),"move across blocks");
    check(t.mediaToken()==movedMedia&&t.contentToken()!=movedContent,"reorder preserves only media token");
    check(t.updateItemDuration("after",321)&&t.mediaToken()!=movedMedia,"duration invalidates media token");
    std::cout<<"Local delete rollback and air protection OK\n";
}
