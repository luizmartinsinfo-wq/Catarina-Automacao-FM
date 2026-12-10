#pragma once
#include "block_serialization_cache.hpp"
#include <span>
#include <optional>
#include <string_view>
#include <unordered_map>

namespace catarina {
// Cache only of serialization. Every transaction still validates global IDs,
// source signatures and on-disk files. Metadata is part of the exact key.
struct DayBlockMetadata {
    bool manual=false,sealed=false;
    const std::vector<std::string>* source=nullptr;
};
template<class Value> class DayPreparationCache {
    struct Metadata {
        bool manual=false,sealed=false;
        std::optional<std::vector<std::string>> source;
        bool matches(DayBlockMetadata m) const {
            return manual==m.manual&&sealed==m.sealed&&source.has_value()==(m.source!=nullptr)&&
                (!m.source||*source==*m.source);
        }
    };
    struct Entry {std::vector<Block> blocks;std::vector<Metadata> metadata;Value value;std::uint64_t stamp;};
    std::unordered_map<std::string,Entry> entries_;
    std::uint64_t stamp_=0;
    bool enabled_=false;
public:
    void clear(){entries_.clear();stamp_=0;enabled_=false;}
    void begin(const std::vector<Block>& blocks,const Timeline::SourceBaselines& baselines){
        std::size_t items=0, bytes=0;
        for(const auto& b:blocks){
            items+=b.items.size();bytes+=sizeof(Block)+b.id.size()+b.date.size()+b.label.size();
            for(const auto& i:b.items)bytes+=sizeof(Item)+i.id.size()+i.code.size()+i.title.size()+i.path.size();
        }
        std::size_t signatures=0;for(const auto& [id,source]:baselines){(void)id;signatures+=source.size();}
        enabled_=blocks.size()<=8000&&items<=40000&&bytes<=32u*1024u*1024u&&signatures<=60000;
        if(!enabled_){clear();return;}++stamp_;
    }
    template<class Encode> Value get(std::span<const Block> blocks,std::span<const DayBlockMetadata> metadata,Encode encode,bool& hit){
        hit=false;
        if(!enabled_||blocks.empty()||blocks.size()!=metadata.size())return encode();
        auto it=entries_.find(blocks.front().date);
        if(it!=entries_.end()&&it->second.blocks.size()==blocks.size()){
            bool same=true;
            for(std::size_t i=0;i<blocks.size();++i){
                if(!identicalSerializedBlock(it->second.blocks[i],blocks[i])||!it->second.metadata[i].matches(metadata[i])){same=false;break;}
            }
            if(same){hit=true;it->second.stamp=stamp_;return it->second.value;}
        }
        auto value=encode();
        // Bound metadata as well (source signatures may exceed item count).
        std::size_t sources=0;for(auto m:metadata)if(m.source)sources+=m.source->size();
        if(sources>12000){if(it!=entries_.end())entries_.erase(it);return value;}
        Entry entry{std::vector<Block>(blocks.begin(),blocks.end()),{},value,stamp_};
        entry.metadata.reserve(metadata.size());
        for(auto m:metadata)entry.metadata.push_back({m.manual,m.sealed,m.source?std::optional<std::vector<std::string>>(*m.source):std::nullopt});
        entries_.insert_or_assign(blocks.front().date,std::move(entry));
        return value;
    }
    void end(){for(auto it=entries_.begin();it!=entries_.end();)if(it->second.stamp!=stamp_)it=entries_.erase(it);else ++it;}
};
}
