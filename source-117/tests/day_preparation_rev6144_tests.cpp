#include "day_preparation_cache.hpp"
#include <iostream>
#include <cstdlib>
using namespace catarina;
static void check(bool ok,const char* msg){if(!ok){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
    std::vector<Block> blocks;
    Timeline::SourceBaselines sources;
    for(int d=1;d<=18;++d){
        std::string date="2026-12-"+std::string(d<10?"0":"")+std::to_string(d);
        for(int b=0;b<50;++b){
            auto id=date+"/"+std::to_string(b);
            Block block{id,date,b*20,BlockType::Musical,"GRADE",{}};
            for(int i=0;i<20;++i)block.items.push_back({id+"/"+std::to_string(i),"M","Musica","C:/music/song.mp3",ItemType::Music,200});
            blocks.push_back(std::move(block));sources[id]={"0123456789abcdef"};
        }
    }
    DayPreparationCache<int> cache;int encodes=0;
    bool manual=false,sealed=false;
    auto run=[&](int expected){int hits=0;cache.begin(blocks,sources);
        for(size_t pos=0;pos<blocks.size();){size_t end=pos+1;while(end<blocks.size()&&blocks[end].date==blocks[pos].date)++end;
            std::vector<DayBlockMetadata> m;
            for(size_t j=pos;j<end;++j){auto it=sources.find(blocks[j].id);m.push_back({j==0&&manual,j==0&&sealed,it==sources.end()?nullptr:&it->second});}
            bool hit=false;auto value=cache.get(std::span<const Block>(blocks).subspan(pos,end-pos),m,[&]{return ++encodes;},hit);check(value>0,"encode value");hits+=hit;pos=end;}
        cache.end();check(hits==expected,"wrong cache hit count");};
    run(0);run(18);std::swap(blocks[0].items[0],blocks[0].items[1]);run(17);run(18);
    blocks[1].items[0].durationSeconds++;run(17);manual=true;run(17);sealed=true;run(17);
    sources[blocks[0].id][0]="fedcba9876543210";run(17);
    sources[blocks[0].id].clear();run(17);sources.erase(blocks[0].id);run(17);
    blocks[0].label="MUDOU";run(17);blocks[0].hardStart=true;run(17);
    blocks[0].items.erase(blocks[0].items.begin());run(17);run(18);
    cache.clear();run(0);
    std::cout<<"18 days, 18,000 items: exact cache hit, order, deletion, metadata, source and reset verified\n";
}
