#include "operational_window.hpp"
#include "streaming_item.hpp"
#include "playlist_forecast.hpp"
#include <algorithm>

namespace catarina::mix {
namespace {
bool commandBoundary(const Item& i){
    return forecast::isHoraCertaCommand(i)||(i.type==ItemType::Tts&&i.code.starts_with("TTS_"));
}
bool playable(const Item& i) {
    return !streaming::isItem(i) && !i.path.empty() && (i.type==ItemType::Music || i.type==ItemType::Vinheta ||
                               i.type==ItemType::Commercial || i.type==ItemType::Tts ||
                               i.type==ItemType::Other || i.type==ItemType::Track);
}
}
OperationalWindow operationalWindow(const Timeline& t,const std::string& anchor,
                                     std::size_t maximum,bool includeAnchor) {
    OperationalWindow out;
    if(!t.hasStarted() || anchor.empty() || maximum==0 || maximum>operationalReserveLimit){out.stopReason="Cursor invalido";return out;}
    const auto& blocks=t.blocks();
    std::size_t anchorB=blocks.size(),anchorI=0;
    std::size_t currentB=blocks.size(),currentI=0;
    auto current=t.current();
    for(std::size_t b=0;b<blocks.size();++b)for(std::size_t i=0;i<blocks[b].items.size();++i){
        if(blocks[b].items[i].id==anchor){anchorB=b;anchorI=i;}
        if(current && blocks[b].items[i].id==current->id){currentB=b;currentI=i;}
    }
    if(anchorB==blocks.size() || currentB==blocks.size() ||
       anchorB<currentB || (anchorB==currentB&&anchorI<currentI)){
        out.stopReason="Ancora nao pertence ao futuro operacional";return out;
    }
    // Nao permitir enfileirar alem de uma PAUSA/TXT/FIXO ja existente entre o AR e a ancora.
    for(std::size_t b=currentB;b<=anchorB;++b){
        if(b>currentB && blocks[b].hardStart && !blocks[b].items.empty()){
            out.stopReason="Barreira de FIXO";return out;
        }
        for(std::size_t i=(b==currentB?currentI:0);i<blocks[b].items.size();++i){
            if(b==anchorB && i>anchorI)break;
            if(!playable(blocks[b].items[i])){out.stopReason="Barreira de PAUSA ou comando";return out;}
        }
    }
    if(!includeAnchor && blocks[anchorB].items[anchorI].type==ItemType::Track){
        out.stopReason="TRILHA em LOOP: aguardando PROXIMO";return out;
    }
    for(std::size_t b=anchorB;b<blocks.size();++b){
        if(b>anchorB && blocks[b].hardStart && !blocks[b].items.empty()){
            out.stopReason="Proximo bloco FIXO";return out;
        }
        if(blocks[b].date!=blocks[currentB].date){
            out.stopReason="Mudanca de dia civil";return out;
        }
        const auto start=b==anchorB?anchorI+(includeAnchor?0U:1U):0U;
        for(std::size_t i=start;i<blocks[b].items.size();++i){
            const auto& item=blocks[b].items[i];
            if(!playable(item)){out.stopReason="PAUSA/TXT/TTS ou item sem arquivo";return out;}
            out.items.push_back(item);out.blockIds.push_back(blocks[b].id);
            if(item.type==ItemType::Track){
                out.stopReason="TRILHA em LOOP: aguardando PROXIMO";return out;
            }
            if(out.items.size()==maximum)return out;
        }
    }
    out.stopReason="Fim da programacao disponivel";
    return out;
}
static OperationalWindow afterBoundaryWindow(const Timeline& timeline,std::size_t maximum,bool clock){
    OperationalWindow out;
    const auto stream=timeline.current();
    const auto blockId=timeline.currentBlockId();
    if(!stream||!(clock?commandBoundary(*stream):streaming::isItem(*stream))||!blockId||maximum==0||maximum>8)return out;
    const auto& blocks=timeline.blocks();
    const auto block=std::find_if(blocks.begin(),blocks.end(),[&](const auto& b){return b.id==*blockId;});
    if(block==blocks.end())return out;
    const auto at=std::find_if(block->items.begin(),block->items.end(),[&](const auto& i){return i.id==stream->id;});
    if(at==block->items.end())return out;
    for(auto b=block;b!=blocks.end();++b){
        if(b->date!=block->date||(b!=block&&b->hardStart&&!b->items.empty()))break;
        for(auto i=b==block?at+1:b->items.begin();i!=b->items.end();++i){
            if(i->path.empty()||streaming::isItem(*i)||
               (i->type!=ItemType::Music&&i->type!=ItemType::Vinheta&&i->type!=ItemType::Commercial&&i->type!=ItemType::Tts))return out;
            out.items.push_back(*i);out.blockIds.push_back(b->id);
            if(out.items.size()==maximum)return out;
        }
    }
    return out;
}
OperationalWindow afterStreamWindow(const Timeline& timeline,std::size_t maximum){
    return afterBoundaryWindow(timeline,maximum,false);
}
OperationalWindow afterClockWindow(const Timeline& timeline,std::size_t maximum){
    return afterBoundaryWindow(timeline,maximum,true);
}
std::optional<Timeline> clockBoundaryAfter(const Timeline& timeline,const std::string& tailId){
    const auto current=timeline.current();
    if(!current||tailId.empty())return {};
    const auto prefix=operationalWindow(timeline,current->id,operationalReserveLimit,true);
    const auto tail=std::find_if(prefix.items.begin(),prefix.items.end(),[&](const auto& item){return item.id==tailId;});
    if(tail==prefix.items.end()||tail->type==ItemType::Track)return {};
    auto probe=timeline;probe.clearQueuedIds();
    for(auto i=prefix.items.begin();i!=tail;++i)if(!probe.next())return {};
    const auto before=probe.currentBlockId();
    if(!before||!probe.next()||!probe.current()||!commandBoundary(*probe.current()))return {};
    const auto after=probe.currentBlockId();
    if(!after)return {};
    const auto& blocks=probe.blocks();
    const auto b=std::find_if(blocks.begin(),blocks.end(),[&](const auto& x){return x.id==*before;});
    const auto a=std::find_if(blocks.begin(),blocks.end(),[&](const auto& x){return x.id==*after;});
    if(b==blocks.end()||a==blocks.end()||a->date!=b->date||(*before!=*after&&a->hardStart))return {};
    return probe;
}
OperationalWindow fixedAudioWindow(const Timeline& timeline,const std::string& blockId,std::size_t maximum){
    if(maximum==0||maximum>8)return {};
    auto probe=timeline;
    if(!probe.jumpToFixedBlock(blockId))return {};
    const auto first=probe.current();
    if(!first)return {};
    auto out=operationalWindow(probe,first->id,maximum,true);
    std::size_t valid=0;
    for(const auto& item:out.items){
        if(item.type!=ItemType::Music&&item.type!=ItemType::Vinheta&&item.type!=ItemType::Commercial&&item.type!=ItemType::Tts)break;
        ++valid;
    }
    out.items.resize(valid);out.blockIds.resize(valid);
    return out;
}
std::string rigidWaitPredecessor(const Timeline& timeline,const std::string& blockId){
    const auto current=timeline.currentBlockId();
    if(!current)return {};
    const auto& blocks=timeline.blocks();
    const auto target=std::find_if(blocks.begin(),blocks.end(),[&](const auto& b){return b.id==blockId;});
    const auto active=std::find_if(blocks.begin(),blocks.end(),[&](const auto& b){return b.id==*current;});
    if(target==blocks.end()||active==blocks.end()||target<=active||target->date!=active->date||
       !target->hardStart||target->flexibleStart||target->items.empty())return {};
    auto it=target;
    while(it!=active){
        --it;
        if(it->date!=target->date)return {};
        if(it->items.empty())continue;
        const auto& item=it->items.back();
        if(item.path.empty()||streaming::isItem(item)||
           (item.type!=ItemType::Music&&item.type!=ItemType::Vinheta&&item.type!=ItemType::Commercial))return {};
        return item.id;
    }
    return {};
}
bool verifiedRecoveryAdvance(const Timeline& timeline,const std::vector<std::string>& observed){
    const auto current=timeline.current();
    if(!current||observed.empty()||observed.size()>operationalReserveLimit||current->id!=observed.front())return false;
    const auto expected=operationalWindow(timeline,current->id,observed.size(),true);
    if(expected.items.size()!=observed.size())return false;
    for(std::size_t i=0;i<observed.size();++i){
        const auto& item=expected.items[i];
        if(item.id!=observed[i]||!recoverablePreparedFile(item.type,true,-1))return false;
        if(item.type==ItemType::Track&&i+1!=observed.size())return false;
    }
    return true;
}
static bool verifiedBoundaryRecoveryAdvance(const Timeline& timeline,const std::vector<std::string>& observed,bool clock){
    if(observed.empty()||observed.size()>8)return false;
    const auto expected=clock?afterClockWindow(timeline,observed.size()):afterStreamWindow(timeline,observed.size());
    if(expected.items.size()!=observed.size())return false;
    for(std::size_t i=0;i<observed.size();++i){
        const auto& item=expected.items[i];
        if(item.id!=observed[i]||(item.type!=ItemType::Music&&item.type!=ItemType::Vinheta&&item.type!=ItemType::Commercial))return false;
    }
    return true;
}
bool verifiedStreamRecoveryAdvance(const Timeline& timeline,const std::vector<std::string>& observed){
    return verifiedBoundaryRecoveryAdvance(timeline,observed,false);
}
bool verifiedClockRecoveryAdvance(const Timeline& timeline,const std::vector<std::string>& observed){
    return verifiedBoundaryRecoveryAdvance(timeline,observed,true);
}
bool preparedFutureMatches(const Timeline& timeline, const std::vector<Item>& prepared,
                           const std::vector<std::string>& blockIds){
    if(prepared.size()<2 || prepared.size()>operationalReserveLimit || blockIds.size()!=prepared.size())return false;
    const auto current=timeline.current();
    if(!current || current->id!=prepared.front().id)return false;
    const auto expected=operationalWindow(timeline,current->id,prepared.size(),true);
    if(expected.items.size()!=prepared.size() || expected.blockIds!=blockIds)return false;
    for(std::size_t i=0;i<prepared.size();++i){
        const auto& a=prepared[i];const auto& b=expected.items[i];
        if(a.id!=b.id || a.code!=b.code || a.path!=b.path || a.type!=b.type ||
           a.title!=b.title || (i>0 && a.durationSeconds!=b.durationSeconds))return false;
    }
    return true;
}
} // namespace catarina::mix
