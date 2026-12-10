#include "playlist_rolling_view.hpp"
#include <algorithm>
#include <optional>

namespace catarina {
namespace {
struct Entry { const Block* block; const Item* item; };
bool atOrAfter(const Block& b,const std::string& date,int minute){
    return b.date>date || (b.date==date && b.minuteOfDay>=minute);
}
bool after(const Block& b,const std::string& date,int minute){
    return b.date>date || (b.date==date && b.minuteOfDay>minute);
}
int fallbackDuration(const Item& item){
    if(item.durationSeconds>0) return item.durationSeconds;
    switch(item.type){
        case ItemType::Music: return 210;
        case ItemType::Vinheta: return 20;
        case ItemType::Commercial: return 30;
        case ItemType::Pause: return 1;
        case ItemType::Tts: return 90;
        case ItemType::Txt: return 120;
        default: return 60;
    }
}
}
RollingPlaylistView referenceRollingView(const std::vector<Block>& blocks,
    const std::string& nowDate,int nowMinute,
    const std::string& endDate,int endMinute,
    const std::string& onAirId,const std::string& focusBlockId,
    const std::string& manualDate,int manualMinute,
    std::size_t historyItems,int aheadHours,
    const std::unordered_map<std::string,int>& usefulDurations){
    RollingPlaylistView result;
    std::vector<Entry> entries;
    for(const auto& block:blocks)for(const auto& item:block.items)
        entries.push_back({&block,&item});
    result.total=entries.size();
    if(entries.empty())return result;
    std::optional<std::size_t> focusByOnAir, focusByBlock, focusAtOrAfter, lastBefore, todayNext, todayLast;
    for(std::size_t i=0;i<entries.size();++i){
        const auto& b=*entries[i].block;
        if(!onAirId.empty() && entries[i].item->id==onAirId)focusByOnAir=i;
        if(!focusBlockId.empty() && b.id==focusBlockId && !focusByBlock)focusByBlock=i;
        if(b.date==nowDate && (i==0 || entries[i-1].block!=entries[i].block)){
            if(b.minuteOfDay>=nowMinute && !todayNext)todayNext=i;
            if(b.minuteOfDay<nowMinute && (!todayLast || entries[*todayLast].block->minuteOfDay!=b.minuteOfDay))todayLast=i;
        }
        const bool manual=!manualDate.empty();
        const auto& date=manual?manualDate:nowDate;
        const int minute=manual?manualMinute:nowMinute;
        if(atOrAfter(b,date,minute) && !focusAtOrAfter)focusAtOrAfter=i;
        if(!atOrAfter(b,date,minute))lastBefore=i;
    }
    if(focusByBlock)result.focus=*focusByBlock;
    else if(!manualDate.empty())result.focus=focusAtOrAfter.value_or(lastBefore.value_or(0));
    else if(focusByOnAir)result.focus=*focusByOnAir;
    else result.focus=todayNext.value_or(todayLast.value_or(focusAtOrAfter.value_or(lastBefore.value_or(0))));

    result.first=result.focus>historyItems?result.focus-historyItems:0;
    const int budget=std::clamp(aheadHours,1,24)*3600;
    int estimated=0;
    result.last=result.focus;
    // No UI, mais horas carregam apenas linhas da tabela; nao alteram o AR.
    for(std::size_t i=result.focus;i<entries.size();++i){
        if(i>result.focus && estimated>=budget)break;
        // Blocos programados apos o horizonte de 24h nao entram na visualizacao.
        if(after(*entries[i].block,endDate,endMinute))break;
        const auto& item=*entries[i].item;
        const auto util=usefulDurations.find(item.id);
        const int duration=util!=usefulDurations.end() && util->second>0 ? util->second:fallbackDuration(item);
        estimated+=duration;
        result.last=i+1;
    }
    // Caso a musica atual seja longa e a janela termine na virada, mostrar ao menos o foco.
    if(result.last==result.focus && !after(*entries[result.focus].block,endDate,endMinute))
        result.last=result.focus+1;
    result.estimatedAheadSeconds=estimated;
    return result;
}
}

#include <chrono>
#include <iostream>
#include <random>
#include <stdexcept>
using namespace catarina;
static bool equal(const RollingPlaylistView& a,const RollingPlaylistView& b){return a.first==b.first&&a.last==b.last&&a.focus==b.focus&&a.total==b.total&&a.estimatedAheadSeconds==b.estimatedAheadSeconds;}
int main(){
    std::mt19937 rng(6140);auto rnd=[&](unsigned n){return rng()%n;};
    std::vector<Block> blocks;std::unordered_map<std::string,int> useful;
    for(int caseNo=0;caseNo<2500;++caseNo){
        blocks.clear();useful.clear();std::vector<std::string> ids;
        for(unsigned j=0,n=rnd(90);j<n;++j){
            Block b;b.id="B"+std::to_string(j);b.date="2026-12-0"+std::to_string(1+j/30);b.minuteOfDay=int(j%30)*40;
            for(unsigned k=0,m=rnd(22);k<m;++k){Item it;it.id=b.id+"-"+std::to_string(k);it.type=static_cast<ItemType>(rnd(8));it.durationSeconds=int(rnd(360));if(rnd(4)==0)it.durationSeconds=0;if(rnd(4)==0)useful[it.id]=int(rnd(700))-20;ids.push_back(it.id);b.items.push_back(std::move(it));}blocks.push_back(std::move(b));
        }
        if(caseNo%11==0)std::shuffle(blocks.begin(),blocks.end(),rng);
        const std::string date="2026-12-0"+std::to_string(1+rnd(4)),end="2026-12-0"+std::to_string(2+rnd(3));
        const int minute=int(rnd(1440)),endMinute=int(rnd(1440)),manualMinute=int(rnd(1440));
        const std::string live=ids.empty()||rnd(3)==0?"":ids[rnd(ids.size())],focus=blocks.empty()||rnd(3)!=0?"":blocks[rnd(blocks.size())].id,manual=rnd(3)==0?date:"";
        const auto history=rnd(100);const int hours=int(rnd(30));
        auto a=referenceRollingView(blocks,date,minute,end,endMinute,live,focus,manual,manualMinute,history,hours,useful);
        auto b=rollingPlaylistView(blocks,date,minute,end,endMinute,live,focus,manual,manualMinute,history,hours,useful);
        if(!equal(a,b))throw std::runtime_error("Divergencia no caso "+std::to_string(caseNo));
    }
    std::cout<<"2500 cenarios equivalentes (foco, janela, historico, duracoes, virada e blocos vazios)\n";
    blocks.clear();useful.clear();for(int d=1;d<=7;++d)for(int h=0;h<24;++h){Block b;b.id=std::to_string(d)+"-"+std::to_string(h);b.date="2026-12-0"+std::to_string(d);b.minuteOfDay=h*60;for(int k=0;k<60;++k){Item it;it.id=b.id+"-"+std::to_string(k);it.type=ItemType::Music;it.durationSeconds=180;b.items.push_back(it);}blocks.push_back(std::move(b));}
    auto bench=[&](auto fn){std::size_t sum=0;const auto t=std::chrono::steady_clock::now();for(int i=0;i<2000;++i){auto v=fn(blocks,"2026-12-04",600,"2026-12-05",600,"4-10-20","","",-1,6,3,useful);sum+=v.last;}const auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();if(!sum)throw std::runtime_error("benchmark invalido");return ms;};
    const double oldMs=bench(referenceRollingView),newMs=bench(rollingPlaylistView);
    std::cout<<"Benchmark 10080 itens, 2000 consultas: anterior="<<oldMs<<"ms nova="<<newMs<<"ms\n";
}
