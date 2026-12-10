#include "timeline.hpp"
#include "daily_contract.hpp"
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>
using namespace catarina;
static void require(bool ok,const char* what){if(!ok){std::cerr<<what<<'\n';std::exit(1);}}
static Block block(std::string id,std::string date,int minute,int n){
    Block b{id,date,minute,BlockType::Musical,"GRADE",{}};
    for(int i=0;i<n;++i){auto uid=id+"-"+std::to_string(i);b.items.push_back({uid,"SAME_CODE",uid,"C:/audio/"+uid+".mp3",ItemType::Music,180});}
    return b;
}
int main(){
    std::vector<Block> blocks;
    for(int d=1;d<=3;++d)for(int h=23;h>=0;--h){
        auto id=std::to_string(d)+"-"+std::to_string(h);
        blocks.push_back(block(id,"2026-11-0"+std::to_string(d),h*60,40));
    }
    blocks.push_back(block("z-same","2026-11-01",0,2));
    blocks.push_back(block("a-same","2026-11-01",0,2));
    auto begin=std::chrono::steady_clock::now();
    Timeline old;
    for(const auto& b:blocks)require(old.addBlock(b),"legacy add");
    auto middle=std::chrono::steady_clock::now();
    Timeline fast;
    require(fast.loadEmptySnapshot(blocks),"bulk load");
    auto end=std::chrono::steady_clock::now();
    require(fast.blocks().size()==old.blocks().size(),"block count");
    for(std::size_t i=0;i<old.blocks().size();++i){
        const auto& a=old.blocks()[i];const auto& b=fast.blocks()[i];
        require(a.id==b.id && a.date==b.date && a.minuteOfDay==b.minuteOfDay && a.items.size()==b.items.size(),"identical block ordering");
        for(std::size_t j=0;j<a.items.size();++j)
            require(a.items[j].id==b.items[j].id && Timeline::sourceSignature(a.items[j])==Timeline::sourceSignature(b.items[j]) && a.items[j].durationSeconds==b.items[j].durationSeconds,"identical item identity/content");
    }
    auto bad=blocks;bad.back().items.back().id=bad.front().items.front().id;
    Timeline invalid;
    require(!invalid.loadEmptySnapshot(bad)&&invalid.blocks().empty()&&invalid.revision()==0,"duplicate item atomic rejection");
    bad=blocks;bad.back().id=bad.front().id;
    require(!invalid.loadEmptySnapshot(bad)&&invalid.blocks().empty(),"duplicate block rejection");
    bad=blocks;bad.back().date="2026-02-30";
    require(!invalid.loadEmptySnapshot(bad),"invalid date");
    bad=blocks;bad.back().items.back().durationSeconds=-1;
    require(!invalid.loadEmptySnapshot(bad),"invalid duration");
    require(!fast.loadEmptySnapshot({}),"existing playlist must not be overwritten");
    require(fast.startFromBeginning(),"start");
    const auto current=fast.current()->id;
    const auto next=fast.upcoming()->id;
    require(fast.protectQueuedIds({current,next}),"queued identity");
    require(!fast.deleteItem(current),"on air protected");
    require(!fast.moveItem(current,"2-0"),"on air movement protected");
    require(fast.moveItem(next,"2-0"),"future cross-block movement");
    require(fast.current()->id==current,"no change on air");
    require(fast.deleteItem(next),"future removal");
    require(fast.current()->id==current,"no change on air after deletion");
    std::string error;
    require(daily::split(fast,error).size()==3&&error.empty(),"daily validity after edits");
    std::cout<<"Snapshot: "<<blocks.size()<<" blocks, 2884 items. Legacy add: "
             <<std::chrono::duration<double,std::milli>(middle-begin).count()<<" ms; bulk: "
             <<std::chrono::duration<double,std::milli>(end-middle).count()<<" ms.\n";
}
