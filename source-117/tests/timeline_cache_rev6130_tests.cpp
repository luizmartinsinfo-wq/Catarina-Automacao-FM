#include "timeline.hpp"
#include "playlist_forecast.hpp"
#include <chrono>
#include <cstdlib>
#include <iostream>
using namespace catarina;
static void check(bool ok,const char* message){if(!ok){std::cerr<<message<<'\n';std::exit(1);}}
int main(){
    std::vector<Block> blocks;
    for(int day=1;day<=3;++day)for(int hour=0;hour<24;++hour){
        const auto id=std::to_string(day)+"-"+std::to_string(hour);
        Block block{id,"2026-11-0"+std::to_string(day),hour*60,BlockType::Musical,"GRADE",{},hour==23};
        for(int n=0;n<40;++n){const auto uid=id+"-"+std::to_string(n);block.items.push_back({uid,"MUSIC",uid,"C:/audio/"+uid+".mp3",ItemType::Music,180});}
        blocks.push_back(std::move(block));
    }
    Timeline t;check(t.loadEmptySnapshot(blocks),"load");auto content=t.contentToken();
    check(t.startAt("2026-11-03",22*60),"start near end");
    check(t.contentToken()==content && t.current()->id=="3-22-0","start does not invalidate content");
    check(t.next()&&t.current()->id=="3-22-1"&&t.contentToken()==content,"next preserves content");
    auto original=t;auto branch=t;
    check(!t.deleteItem(t.current()->id)&&t.contentToken()==content,"protected operation preserves token");
    check(t.updateItemDuration("3-22-2",123),"duration edit");
    check(branch.updateItemDuration("3-22-2",234),"independent branch edit");
    check(t.revision()==branch.revision()&&t.contentToken()!=branch.contentToken()&&t.contentToken()!=content,"distinct content despite equal revision");
    check(t.upcoming()->durationSeconds==123 && branch.upcoming()->durationSeconds==234,"branch data isolation");
    check(t.moveItem("3-22-2","3-23")&&t.current()->id=="3-22-1"&&t.upcoming()->id=="3-22-3","move and cursor");
    check(t.deleteItem("3-22-3")&&t.upcoming()->id=="3-22-4","delete and cursor");
    t=original;check(t.contentToken()==content&&t.upcoming()->id=="3-22-2","rollback restores identity and cursor");
    auto projected=forecast::project(t,10000,{},{});
    check(!projected.empty()&&projected.front().itemId=="3-22-2","forecast current anchor");
    check(t.jumpToFixedBlock("3-23")&&t.current()->id=="3-23-0"&&t.contentToken()==content,"fixed jump");
    auto start=std::chrono::steady_clock::now();
    std::size_t sum=0;constexpr int repeats=100000;
    for(int n=0;n<repeats;++n){auto item=t.current();sum+=item->id.size();}
    auto end=std::chrono::steady_clock::now();
    check(sum==std::string("3-23-0").size()*repeats,"repeated current lookup");
    std::cout<<"100000 consultas ao AR, 2880 itens: "<<std::chrono::duration<double,std::milli>(end-start).count()<<" ms (cache de posicao).\n";
    t.stop();check(!t.current()&&t.contentToken()==content,"stop preserves content");
    check(t.startFromBeginning()&&t.current()->id=="1-0-0","restart");
    Timeline fresh;check(fresh.contentToken()!=content,"new snapshot identity");
    t=std::move(fresh);check(!t.current()&&t.contentToken()!=content,"replacement");
}
