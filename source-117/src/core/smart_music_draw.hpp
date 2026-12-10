#pragma once
#include "music_rules.hpp"
#include "audio_catalog.hpp"
#include <chrono>
#include <functional>
#include <limits>
#include <unordered_map>
#include <tuple>
#include <utility>

namespace catarina::rules {
// One session per TXT preparation. Only *new* musical folder draws use it.
// No RNG or I/O: equal inputs produce equal choices across confirmation reads.
class SmartMusicDraw {
public:
    using KeysFor = std::function<std::vector<Key>(const catalog::Record&)>;
    SmartMusicDraw(Policy policy, KeysFor keys):policy_(policy),keys_(std::move(keys)){}
    void begin(const txt::PlannedBlock& b){
        using namespace std::chrono;
        // readWindow has already validated the ISO civil date.
        if(b.date.size()!=10){valid_=false;return;}
        try{
            const year_month_day date{year{std::stoi(b.date.substr(0,4))},month{unsigned(std::stoi(b.date.substr(5,2)))},day{unsigned(std::stoi(b.date.substr(8,2)))}};
            valid_=date.ok();if(!valid_)return;
            const std::int64_t nominal=duration_cast<seconds>(sys_days{date}.time_since_epoch()).count()+std::int64_t(b.minuteOfDay)*60;
            time_=std::max(time_,nominal);
        }catch(...){valid_=false;}
    }
    const catalog::Record* choose(const std::vector<const catalog::Record*>& pool,std::size_t start,const std::set<std::string>& used){
        if(pool.empty())return nullptr;
        const catalog::Record* best=nullptr;
        // Track separation first, then artist, then folder. Prefer unused on ties.
        // When the library is small, choose the least conflicting recording.
        auto bestScore=std::tuple<int,int,int,int,std::int64_t>{};
        for(std::size_t off=0;off<pool.size();++off){
            const auto* rec=pool[(start+off)%pool.size()];
            int track=0,artist=0,folder=0;std::int64_t penalty=0;
            if(valid_&&policy_.future)for(const auto& k:keys(*rec)){
                const auto minutes=policy_.minutes(k.kind);if(minutes<=0)continue;
                auto found=last_.find({k.kind,k.value});if(found==last_.end())continue;
                auto deficit=std::int64_t(minutes)*60-(time_-found->second);if(deficit<=0)continue;
                if(k.kind==Kind::Track)track=1;
                if(k.kind==Kind::Artist)artist=1;
                if(k.kind==Kind::Folder)folder=1;
                penalty=std::max(penalty,deficit);
            }
            const auto score=std::make_tuple(track,artist,folder,used.count(rec->id)?1:0,penalty);
            if(!best||score<bestScore){best=rec;bestScore=score;}
            if(score==std::make_tuple(0,0,0,0,std::int64_t(0)))break;
        }
        return best;
    }
    void observeResolved(const catalog::Catalog& catalog,const std::string& id){
        // Catalog is immutable for this preparation. Build the lookup only once.
        if(catalog_!=&catalog){
            byId_.clear();byId_.reserve(catalog.records().size());
            for(const auto& rec:catalog.records())byId_.emplace(rec.id,&rec);
            catalog_=&catalog;
        }
        const auto it=byId_.find(id);observe(it==byId_.end()?nullptr:it->second);
    }
    void observe(const catalog::Record* rec){
        if(!valid_)return;
        if(rec&&rec->category=="MUSICA"){
            if(policy_.future)for(const auto& k:keys(*rec))if(policy_.minutes(k.kind)>0)last_[{k.kind,k.value}]=time_;
            time_+=180; // estimates only; never change playlist durations
        }else if(rec&&rec->category=="VINHETA")time_+=8;
        else if(rec&&rec->category=="COMERCIAL")time_+=30;
        else time_+=30;
    }
private:
    const std::vector<Key>& keys(const catalog::Record& r){
        auto it=cache_.find(r.id);if(it!=cache_.end())return it->second;
        if(cache_.size()>=20000)cache_.clear();
        return cache_.emplace(r.id,keys_(r)).first->second;
    }
    const catalog::Catalog* catalog_=nullptr;
    std::unordered_map<std::string,const catalog::Record*> byId_;
    Policy policy_;KeysFor keys_;bool valid_=false;
    std::int64_t time_=std::numeric_limits<std::int64_t>::min();
    std::map<std::pair<Kind,std::string>,std::int64_t> last_;
    std::unordered_map<std::string,std::vector<Key>> cache_;
};
}
