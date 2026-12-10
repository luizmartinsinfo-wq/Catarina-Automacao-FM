#pragma once
#include "timeline.hpp"
#include "tts_voice_fx.hpp"
#include <cctype>
#include <string_view>
#include <limits>

namespace catarina::ttsrefrain {
struct Command { bool present=false, valid=true, previous=false; int seconds=0; std::string speech; };
// One audio instruction per occurrence, always appended AFTER the narration.
inline Command parse(std::string_view text){
    Command r; r.speech=std::string(text); std::string upper(text);
    for(char& c:upper)c=char(std::toupper(static_cast<unsigned char>(c)));
    const auto p=upper.find("@REFRAO"); if(p==std::string::npos)return r;
    r.present=true; auto end=p+7;
    if(upper.compare(end,9,"_ANTERIOR")==0){r.previous=true;end+=9;}
    else if(upper.compare(end,8,"_PROXIMA")==0)end+=8;
    if(end<upper.size()&&upper[end]=='('){
        ++end; int n=0,digits=0;
        while(end<upper.size()&&upper[end]>='0'&&upper[end]<='9'&&digits<3){n=n*10+upper[end++]-'0';++digits;}
        if(!digits||end>=upper.size()||upper[end++]!=')'||n<1||n>60){r.valid=false;return r;}r.seconds=n;
    }
    if((end<upper.size()&&(std::isalnum(static_cast<unsigned char>(upper[end]))||upper[end]=='_'||upper[end]=='('))||upper.find("@REFRAO",end)!=std::string::npos){r.valid=false;return r;}
    r.speech.erase(p,end-p);return r;
}
inline std::optional<Item> musicNear(const std::vector<Block>& blocks,const std::string& id,bool previous){
    std::optional<Item> last; bool found=false;
    for(const auto& b:blocks)for(const auto& item:b.items){
        if(item.id==id){if(previous)return last;found=true;continue;}
        if(item.type!=ItemType::Music)continue;
        if(found)return item;
        last=item;
    }
    return std::nullopt;
}
struct Pcm { std::size_t offset=0,frames=0; unsigned rate=0,channels=0; };
inline std::optional<Pcm> pcm(const std::vector<std::uint8_t>& w){
    using namespace ttsfx;
    if(w.size()<44||std::memcmp(w.data(),"RIFF",4)||std::memcmp(w.data()+8,"WAVE",4))return {};
    std::size_t fmt=0,data=0,bytes=0;
    for(std::size_t p=12;p+8<=w.size();){
        auto n=std::size_t(u32(w.data()+p+4));if(n>w.size()-p-8)return {};
        if(!std::memcmp(w.data()+p,"fmt ",4)){if(n<16)return {};fmt=p+8;}
        if(!std::memcmp(w.data()+p,"data",4)){data=p+8;bytes=n;}
        p+=8+n+(n&1);
    }
    if(!fmt||!data||u16(w.data()+fmt)!=1||u16(w.data()+fmt+14)!=16)return {};
    unsigned ch=u16(w.data()+fmt+2),rate=u32(w.data()+fmt+4);
    if((ch!=1&&ch!=2)||rate<8000||rate>192000||!bytes||bytes%(2*ch))return {};
    return Pcm{data,bytes/(2*ch),rate,ch};
}
// Keep the clip stereo at its native sampling rate; interpolate only the voice.
// Existing refrain fade is part of the cached PCM. No extra compressor on music.
inline std::optional<std::vector<std::uint8_t>> append(const std::vector<std::uint8_t>& voice,const std::vector<std::uint8_t>& clip){
    using namespace ttsfx;
    auto v=pcm(voice),c=pcm(clip);if(!v||!c||v->frames>std::size_t(v->rate)*600||c->frames>std::size_t(c->rate)*61)return {};
    const auto voiceFrames=std::size_t((std::uint64_t(v->frames)*c->rate+v->rate-1)/v->rate);
    const auto frames=voiceFrames+c->frames;if(frames>(std::numeric_limits<std::uint32_t>::max()-36)/4)return {};
    std::vector<std::uint8_t> out(44+frames*4,0);
    auto put32=[&](std::size_t p,std::uint32_t n){for(int i=0;i<4;++i)out[p+i]=std::uint8_t(n>>(i*8));};
    std::memcpy(out.data(),"RIFF",4);put32(4,std::uint32_t(out.size()-8));std::memcpy(out.data()+8,"WAVEfmt ",8);put32(16,16);
    put16(out.data()+20,1);put16(out.data()+22,2);put32(24,c->rate);put32(28,c->rate*4);put16(out.data()+32,4);put16(out.data()+34,16);
    std::memcpy(out.data()+36,"data",4);put32(40,std::uint32_t(frames*4));
    for(std::size_t i=0;i<voiceFrames;++i){
        const auto pos=double(i)*v->rate/c->rate;auto a=std::min(std::size_t(pos),v->frames-1),b=std::min(a+1,v->frames-1);double f=pos-a;
        for(unsigned ch=0;ch<2;++ch){auto k=std::min(ch,v->channels-1);auto x=read16(voice.data()+v->offset+(a*v->channels+k)*2),y=read16(voice.data()+v->offset+(b*v->channels+k)*2);
            put16(out.data()+44+(i*2+ch)*2,std::int16_t(std::lround(x+(y-x)*f)));}
    }
    for(std::size_t i=0;i<c->frames;++i)for(unsigned ch=0;ch<2;++ch){
        auto k=std::min(ch,c->channels-1);put16(out.data()+44+((voiceFrames+i)*2+ch)*2,read16(clip.data()+c->offset+(i*c->channels+k)*2));
    }
    return out;
}
}
