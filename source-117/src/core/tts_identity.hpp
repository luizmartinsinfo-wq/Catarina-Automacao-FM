#pragma once
// Contrato puro C++: nomes deterministas para ocorrencias de comandos TTS.
// Indices de GRADE diferentes recebem identidades diferentes; sem sobrescrever
// o MP3 de outro programa. Este codigo nao depende de Qt.
#include <cstdint>
#include <string>
#include <filesystem>
namespace catarina::ttsbridge {
inline bool validCode(const std::string& s){
    if(s.size()<7 || s.size()>32 || s.rfind("TTS_",0)!=0)return false;
    for(std::size_t i=4;i<s.size();++i)
        if(!((s[i]>='A'&&s[i]<='Z')||(s[i]>='0'&&s[i]<='9')||s[i]=='_'))return false;
    return true;
}
inline std::string hashUid(const std::string& id){
    std::uint64_t value=14695981039346656037ull;
    for(const unsigned char c:id){value^=c;value*=1099511628211ull;}
    char out[17];
    static constexpr char digits[]="0123456789abcdef";
    for(int i=15;i>=0;--i){out[i]=digits[value&15u];value>>=4u;}
    out[16]='\0';return {out};
}
inline std::string outputFile(const std::string& folder,const std::string& uid){
    if(folder.empty()||uid.empty())return {};
    auto path=std::filesystem::path(folder)/("TTS_"+hashUid(uid)+".wav");
    const auto encoded=path.u8string();
    return {reinterpret_cast<const char*>(encoded.data()),encoded.size()};
}
}
