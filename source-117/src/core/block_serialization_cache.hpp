#pragma once
#include "timeline.hpp"
#include <unordered_map>
#include <utility>
namespace catarina {
// Cache exclusivamente de representação, nunca de validação ou persistência.
inline bool identicalSerializedBlock(const Block& a,const Block& b){
    if(a.id!=b.id||a.date!=b.date||a.minuteOfDay!=b.minuteOfDay||a.type!=b.type||a.label!=b.label||a.hardStart!=b.hardStart||a.flexibleStart!=b.flexibleStart||a.fixedWaitSeconds!=b.fixedWaitSeconds||a.fixedOverride!=b.fixedOverride||a.items.size()!=b.items.size())return false;
    for(std::size_t i=0;i<a.items.size();++i){const auto& x=a.items[i];const auto& y=b.items[i];
        if(x.id!=y.id||x.code!=y.code||x.title!=y.title||x.path!=y.path||x.type!=y.type||x.durationSeconds!=y.durationSeconds)return false;
    }
    return true;
}
template<class Value> class BlockSerializationCache {
    struct Entry{Block block;Value value;std::uint64_t stamp;};
    std::unordered_map<std::string,Entry> entries_;
    std::uint64_t stamp_=0;bool enabled_=false;
public:
    void clear(){entries_.clear();stamp_=0;enabled_=false;}
    void begin(const std::vector<Block>& blocks){
        std::size_t count=0;for(const auto& b:blocks)count+=b.items.size();
        enabled_=blocks.size()<=4000&&count<=15000;
        if(!enabled_){clear();return;}
        ++stamp_;
    }
    template<class Encode> Value get(const Block& block,Encode encode){
        if(!enabled_)return encode(block);
        auto it=entries_.find(block.id);
        if(it!=entries_.end()&&identicalSerializedBlock(it->second.block,block)){
            it->second.stamp=stamp_;return it->second.value;
        }
        auto value=encode(block);
        entries_.insert_or_assign(block.id,Entry{block,value,stamp_});
        return value;
    }
    void end(){
        for(auto it=entries_.begin();it!=entries_.end();){
            if(it->second.stamp!=stamp_)it=entries_.erase(it);else ++it;
        }
    }
};
}
