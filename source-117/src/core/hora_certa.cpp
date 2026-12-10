#include "hora_certa.hpp"
#include <algorithm>
#include <array>
#include <cctype>
#include <random>
#include <unordered_set>

namespace catarina::hora_certa {
namespace {
namespace fs=std::filesystem;
std::string upper(std::string s){
    for(char& c:s)c=static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}
bool audio(const fs::path& p){
    const auto ext=upper(p.extension().string());
    return ext==".MP3"||ext==".WAV"||ext==".FLAC"||ext==".OGG"||
           ext==".AAC"||ext==".M4A"||ext==".WMA";
}
std::string asPath(const fs::path& path){const auto s=path.u8string();return {reinterpret_cast<const char*>(s.data()),s.size()};}
std::string hh(int n){return (n<10?"0":"")+std::to_string(n);}
BankIndex indexBank(const catalog::FolderEntry& voice){
    BankIndex out;out.path=voice.path;
    std::error_code ec;
    fs::recursive_directory_iterator it(fs::u8path(voice.path),fs::directory_options::skip_permission_denied,ec),end;
    while(!ec&&it!=end){
        std::error_code e;
        if(it->is_regular_file(e)&&!e&&audio(it->path())){
            // u8string evita conversao ANSI de nomes acentuados no Windows.
            const auto name=upper(asPath(it->path().stem()));
            if((name.starts_with("H")||name.starts_with("M")||name.starts_with("FR_")) &&
                fs::file_size(it->path(),e)>0&&!e)out.clips[name].push_back(it->path());
        }
        it.increment(ec);
    }
    for(auto& [name,paths]:out.clips)std::sort(paths.begin(),paths.end());
    return out;
}
std::vector<fs::path> matching(const BankIndex& bank,const std::string& stem,bool numbered){
    std::vector<fs::path> result;
    for(auto it=bank.clips.lower_bound(stem);it!=bank.clips.end()&&it->first.starts_with(stem);++it){
        const auto& name=it->first;
        if(name==stem || (numbered&&name.size()==stem.size()+3&&name[stem.size()]=='_'&&
            std::isdigit(static_cast<unsigned char>(name.back()))&&std::isdigit(static_cast<unsigned char>(name[name.size()-2]))))
            result.insert(result.end(),it->second.begin(),it->second.end());
    }
    return result;
}
std::vector<fs::path> clockParts(const BankIndex& bank,const std::string& legacy,const std::string& compact,int n){
    auto clips=matching(bank,legacy+hh(n),false);
    if(clips.empty())clips=matching(bank,compact+hh(n),false);
    return clips;
}
std::mt19937& rng(){static thread_local std::mt19937 generator{std::random_device{}()};return generator;}
}
BankIndexes indexBanks(const catalog::FolderRegistry& registry){
    BankIndexes out;
    for(const auto& voice:registry.folders())if(voice.category=="HORA_CERTA"){
        try{out.emplace(voice.id,indexBank(voice));}catch(...){/* banco inacessivel: nao derrubar outros */}
    }
    return out;
}
namespace {
Sequence candidate(const catalog::FolderEntry& voice,const BankIndexes& indexes,int hour,int minute,
                   const std::string& previousPhrase,bool randomIntro){
    Sequence out;out.voiceCode=voice.code;
    const auto it=indexes.find(voice.id);
    if(it==indexes.end()||it->second.path!=voice.path){out.error="Banco "+voice.code+" ainda nao indexado ou caminho alterado";return out;}
    const auto& bank=it->second;
    const auto hours=clockParts(bank,"HORA_","H",hour);
    const auto minutes=clockParts(bank,"MIN_","M",minute);
    if(hours.size()!=1||(minute!=0&&minutes.size()!=1)||minutes.size()>1){
        out.error="Banco "+voice.code+": H"+hh(hour)+" / HORA_"+hh(hour)+
            " ("+std::to_string(hours.size())+") e M"+hh(minute)+" / MIN_"+hh(minute)+
            " ("+std::to_string(minutes.size())+") — ausente, vazio ou duplicado";
        return out;
    }
    const auto period=hour>=5&&hour<12?"MANHA":hour>=12&&hour<18?"TARDE":"NOITE";
    auto intros=matching(bank,std::string("FR_")+period,true);
    if(randomIntro){
        if(intros.size()>1&&!previousPhrase.empty())std::erase_if(intros,[&](const auto& p){return asPath(p)==previousPhrase;});
        std::shuffle(intros.begin(),intros.end(),rng());
    }
    out.hasIntro=!intros.empty();if(out.hasIntro)out.clips.push_back(intros.front());
    out.clips.push_back(hours.front());if(!minutes.empty())out.clips.push_back(minutes.front());
    out.ok=true;return out;
}
}
std::vector<Sequence> forecastCandidates(const catalog::FolderRegistry& registry,const std::string& command,int hour,int minute){
    std::vector<Sequence> options;
    if(hour<0||hour>23||minute<0||minute>59)return options;
    const auto indexes=indexBanks(registry);const auto c=upper(command);
    for(const auto& voice:registry.folders())if(voice.category=="HORA_CERTA"&&(c=="HORA_CERTA"||voice.code==c)){
        auto seq=candidate(voice,indexes,hour,minute,"",false);if(seq.ok)options.push_back(std::move(seq));
    }
    return options;
}
bool isCommand(const std::string& code,const catalog::FolderRegistry& registry){
    const auto c=upper(code);if(c=="HORA_CERTA")return true;
    const auto* folder=registry.byCode(c);return folder&&folder->category=="HORA_CERTA";
}
Sequence resolveIndexed(const catalog::FolderRegistry& registry,const BankIndexes& indexes,const std::string& command,
                 int hour,int minute,const std::string& previousVoice,const std::string& previousPhrase){
    Sequence out;if(hour<0||hour>23||minute<0||minute>59){out.error="Horario local invalido";return out;}
    const auto c=upper(command);std::vector<Sequence> available;
    for(const auto& voice:registry.folders())if(voice.category=="HORA_CERTA"&&(c=="HORA_CERTA"||voice.code==c)){
        auto seq=candidate(voice,indexes,hour,minute,previousPhrase,true);
        if(seq.ok)available.push_back(std::move(seq));else if(out.error.empty())out.error=seq.error;
    }
    if(available.empty()){if(out.error.empty())out.error="Nenhum banco HORA CERTA para "+command;return out;}
    if(available.size()>1&&!previousVoice.empty())std::erase_if(available,[&](const auto& seq){return seq.voiceCode==upper(previousVoice);});
    std::shuffle(available.begin(),available.end(),rng());return std::move(available.front());
}
Sequence resolve(const catalog::FolderRegistry& registry,const std::string& command,int hour,int minute,
                 const std::string& previousVoice,const std::string& previousPhrase){
    return resolveIndexed(registry,indexBanks(registry),command,hour,minute,previousVoice,previousPhrase);
}
} // namespace catarina::hora_certa
