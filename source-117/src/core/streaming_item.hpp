#pragma once
#include "timeline.hpp"
#include <charconv>
#include <optional>
#include <string_view>
namespace catarina::streaming {
inline bool isItem(const Item& i){return i.type==ItemType::Other && i.code=="@STREAMING";}
inline bool safeField(std::string_view s){return !s.empty() && s.find_first_of("[]|\r\n\t\"\\")==s.npos;}
inline bool valid(const Item& i){
    return isItem(i)&&i.durationSeconds>=1&&i.durationSeconds<=86400&&safeField(i.title)&&safeField(i.path)&&
        (i.path.starts_with("https://")||i.path.starts_with("http://"))&&i.path.find(' ')==std::string::npos;
}
inline std::string token(const Item& i){
    if(!valid(i))return {};
    return "[STREAM:"+std::to_string(i.durationSeconds)+"|"+i.title+"|"+i.path+"]";
}
inline std::optional<Item> parse(std::string_view s){
    if(!s.starts_with("[STREAM:")||!s.ends_with("]"))return {};
    s.remove_prefix(8);s.remove_suffix(1);
    const auto a=s.find('|');if(a==s.npos)return {};
    const auto b=s.find('|',a+1);if(b==s.npos)return {};
    int seconds=0;auto r=std::from_chars(s.data(),s.data()+a,seconds);
    if(r.ec!=std::errc{}||r.ptr!=s.data()+a)return {};
    Item i{"","@STREAMING",std::string(s.substr(a+1,b-a-1)),std::string(s.substr(b+1)),ItemType::Other,seconds};
    return valid(i)?std::optional<Item>{i}:std::nullopt;
}
}
