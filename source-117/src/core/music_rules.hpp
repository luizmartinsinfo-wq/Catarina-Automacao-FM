#pragma once
#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace catarina::rules {
enum class Kind { Track, Artist, Folder, Vinheta };
struct Key { Kind kind; std::string value; };
struct Entry { std::string id, title; std::int64_t seconds; bool actual; };
struct Conflict { Kind kind; Entry other; std::int64_t gap; int minimumMinutes; };
struct Policy {
    int track=180, artist=60, folder=0, vinheta=0;
    bool past=true, future=true;
    int minutes(Kind k) const {
        switch(k){case Kind::Track:return track;case Kind::Artist:return artist;case Kind::Folder:return folder;case Kind::Vinheta:return vinheta;}
        return 0;
    }
};
// Sorted per-key index: no filesystem or media decoding; each lookup inspects
// only the corresponding artists/tracks/folders within the configured window.
class Index {
    std::map<std::pair<Kind,std::string>,std::vector<Entry>> entries_;
public:
    void add(const std::vector<Key>& keys,const Entry& entry){
        for(const auto& k:keys)if(!k.value.empty())entries_[{k.kind,k.value}].push_back(entry);
    }
    void finish(){for(auto& [key,entries]:entries_)std::sort(entries.begin(),entries.end(),[](const Entry& a,const Entry& b){return a.seconds<b.seconds;});}
    std::vector<Conflict> check(const std::vector<Key>& keys,const Entry& candidate,const Policy& p) const {
        std::vector<Conflict> result;
        std::set<std::pair<Kind,std::string>> seen;
        for(const auto& k:keys){
            const int min=p.minutes(k.kind);if(min<=0||k.value.empty())continue;
            const auto found=entries_.find({k.kind,k.value});if(found==entries_.end())continue;
            const auto& rows=found->second;const auto window=std::int64_t(min)*60;
            auto i=std::lower_bound(rows.begin(),rows.end(),candidate.seconds-window+1,[](const Entry& e,std::int64_t t){return e.seconds<t;});
            for(;i!=rows.end()&&i->seconds<candidate.seconds+window;++i){
                if(i->id==candidate.id || (i->actual?!p.past:!p.future))continue;
                const auto gap=i->seconds>=candidate.seconds?i->seconds-candidate.seconds:candidate.seconds-i->seconds;
                if(seen.emplace(k.kind,i->id).second)result.push_back({k.kind,*i,gap,min});
            }
        }
        std::sort(result.begin(),result.end(),[](const Conflict& a,const Conflict& b){return a.gap<b.gap;});
        return result;
    }
};
}
