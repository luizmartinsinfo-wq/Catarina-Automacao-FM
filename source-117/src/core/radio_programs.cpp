#include "radio_programs.hpp"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <iomanip>
#include <map>
#include <set>
#include <sstream>

namespace catarina::radio {
namespace {
int dayInMonth(int year,int month){
    constexpr int days[]={0,31,28,31,30,31,30,31,31,30,31,30,31};
    if(month<1 || month>12)return 0;
    const bool leap=year%4==0&&(year%100!=0||year%400==0);
    return days[month]+(month==2 && leap?1:0);
}
bool readIso(const std::string& s,int& year,int& month,int& day){
    if(s.size()!=10||s[4]!='-'||s[7]!='-')return false;
    for(std::size_t i=0;i<s.size();++i)if(i!=4 && i!=7 && !std::isdigit(static_cast<unsigned char>(s[i])))return false;
    year=std::stoi(s.substr(0,4));month=std::stoi(s.substr(5,2));day=std::stoi(s.substr(8,2));
    return year>=2000&&year<=2199&&day>=1&&day<=dayInMonth(year,month);
}
bool dateMatches(const ScheduledVoice& voice,const std::string& date){
    int year,month,day;
    return readIso(date,year,month,day)&&voice.month==month&&voice.day==day;
}
std::string lowercase(std::string s){
    std::transform(s.begin(),s.end(),s.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});
    return s;
}
}
std::optional<ScheduledVoice> parseScheduledFilename(const std::string& filename){
    const auto slash=filename.find_last_of("/\\");
    const std::string name=filename.substr(slash==std::string::npos?0:slash+1);
    const auto dot=name.find_last_of('.');
    if(dot==std::string::npos)return std::nullopt;
    const auto extension=lowercase(name.substr(dot));
    if(extension!=".mp3"&&extension!=".wav"&&extension!=".flac"&&extension!=".ogg"&&extension!=".m4a"&&extension!=".aac")return std::nullopt;
    const auto stem=name.substr(0,dot);
    // Ex.: 22111500A.mp3; opcional _descricao ou -descricao.
    if(stem.size()<9)return std::nullopt;
    for(int i=0;i<8;++i)if(!std::isdigit(static_cast<unsigned char>(stem[i])))return std::nullopt;
    if(stem[8]!='A'&&stem[8]!='a'&&stem[8]!='B'&&stem[8]!='b')return std::nullopt;
    if(stem.size()>9&&stem[9]!='_'&&stem[9]!='-')return std::nullopt;
    ScheduledVoice out;
    out.day=std::stoi(stem.substr(0,2));out.month=std::stoi(stem.substr(2,2));
    const int hour=std::stoi(stem.substr(4,2)),minute=std::stoi(stem.substr(6,2));
    if(out.day<1||out.day>dayInMonth(2000,out.month)||hour>23||minute>59)return std::nullopt;
    out.minuteOfDay=hour*60+minute;out.position=static_cast<char>(std::toupper(static_cast<unsigned char>(stem[8])));
    out.filename=name;
    return out;
}
int weekday(const std::string& date){
    int y,m,d;
    if(!readIso(date,y,m,d))return -1;
    // Tomohiko Sakamoto, resultado: 0 domingo.
    constexpr int t[]={0,3,2,5,0,3,5,1,4,6,2,4};
    if(m<3)--y;
    return (y+y/4-y/100+y/400+t[m-1]+d)%7;
}
bool covers(const Program& p,const std::string& date,int minute){
    if(!p.enabled||p.code.empty()||p.startMinute<0||p.startMinute>=1440||
       p.endMinute<0||p.endMinute>=1440||p.startMinute==p.endMinute||minute<0||minute>=1440)return false;
    const int dow=weekday(date);
    if(dow<0)return false;
    if(p.startMinute<p.endMinute)
        return (p.daysMask&(1u<<dow))&&minute>=p.startMinute&&minute<p.endMinute;
    // 22:00-02:00: a faixa apos meia-noite pertence ao programa de ontem.
    if(minute>=p.startMinute)return (p.daysMask&(1u<<dow))!=0;
    return minute<p.endMinute&&(p.daysMask&(1u<<((dow+6)%7)))!=0;
}
const Program* findProgram(const std::vector<Program>& p,const std::string& date,int minute){
    const Program* selected=nullptr;
    for(const auto& x:p)if(covers(x,date,minute)){
        if(selected)return nullptr; // sobreposicao: identidade ambigua, nunca sortear BG errado
        selected=&x;
    }
    return selected;
}
bool overlapsWeekly(const Program& a,const Program& b){
    if(!a.enabled||!b.enabled)return false;
    // Dia modelo 2026-11-22 = domingo, por isso sete dias cobrem toda semana.
    constexpr const char* dates[]={"2026-11-22","2026-11-23","2026-11-24",
        "2026-11-25","2026-11-26","2026-11-27","2026-11-28","2026-11-29"};
    for(const auto* date:dates)for(int minute=0;minute<1440;++minute)
        if(covers(a,date,minute)&&covers(b,date,minute))return true;
    return false;
}
std::string stableVoiceId(const std::string& date,const std::string& path){
    // FNV-1a 64 bits. Sem std::hash (dependente do compilador).
    std::uint64_t digest=14695981039346656037ull;
    const auto input=date+"|"+lowercase(path);
    for(unsigned char c:input){digest^=c;digest*=1099511628211ull;}
    std::ostringstream oss;oss<<"AUTOLOC|"<<date<<"|"<<std::hex<<std::setw(16)<<std::setfill('0')<<digest;
    return oss.str();
}
ImportReport insertScheduledVoices(Timeline& timeline,const std::vector<VoiceFile>& files,
                                  const std::string& today,const std::vector<std::string>& ignoredIds){
    ImportReport report;
    if(weekday(today)<0){report.diagnostics.push_back("Data atual invalida");return report;}
    struct Target {VoiceFile file;ScheduledVoice spec;std::string blockId;std::string id;};
    std::vector<Target> choices;
    std::set<std::string> seenPaths;
    for(const auto& file:files){
        auto parsed=parseScheduledFilename(file.filename);
        if(!parsed)continue;
        const std::string pathKey=lowercase(file.path);
        if(!seenPaths.insert(pathKey).second)continue;
        bool targetFound=false;
        for(const auto& block:timeline.blocks()){
            if(block.type!=BlockType::Musical||block.minuteOfDay!=parsed->minuteOfDay||
               !dateMatches(*parsed,block.date)||block.date<today)continue;
            targetFound=true;
            choices.push_back({file,*parsed,block.id,stableVoiceId(block.date,file.path)});
        }
        if(!targetFound){++report.unassigned;report.diagnostics.push_back("Sem bloco futuro correspondente: "+file.filename);}
    }
    // A e B sao slots singulares por bloco. Mais de um arquivo candidato para
    // o MESMO slot nao entra aleatoriamente, deve ser resolvido pelo operador.
    std::map<std::pair<std::string,char>,int> counts;
    for(const auto& c:choices)++counts[{c.blockId,c.spec.position}];
    std::set<std::string> ignored(ignoredIds.begin(),ignoredIds.end());
    for(const auto& c:choices){
        if(counts[{c.blockId,c.spec.position}]>1){
            ++report.conflicts;report.diagnostics.push_back("Mais de uma locucao no mesmo slot: "+c.blockId+" / "+c.spec.position);continue;
        }
        if(ignored.count(c.id)){
            ++report.alreadyPresent;continue;
        }
        bool existing=false;
        for(const auto& block:timeline.blocks())for(const auto& item:block.items)if(item.id==c.id)existing=true;
        if(existing){++report.alreadyPresent;continue;}
        // Obter snapshot atualizado: a insercao A ou B anterior mudou itens.
        const Block* now=nullptr;
        for(const auto& block:timeline.blocks())if(block.id==c.blockId){now=&block;break;}
        if(!now)continue;
        // Preserve every aired item. A can only enter a future block.
        // B may append to the current block while its end is still pending.
        // Timeline::insertItem also protects the already committed audio queue.
        bool blocked=false;
        if(timeline.hasStarted()){
            const auto current=timeline.currentBlockId();
            bool reached=false;
            for(const auto& block:timeline.blocks()){
                if(current&&block.id==*current)reached=true;
                if(block.id==now->id){
                    blocked=!reached||(current&&block.id==*current&&c.spec.position!='B');
                    break;
                }
            }
        }
        if(blocked){++report.protectedBlocks;continue;}
        // Renaming a recording must not create a second A/B in an occupied slot.
        const bool slotOccupied=std::any_of(now->items.begin(),now->items.end(),[&](const Item& i){
            if(i.code!="AUTOLOC")return false;
            const auto previous=parseScheduledFilename(i.title);
            return previous&&previous->position==c.spec.position;
        });
        if(slotOccupied){
            ++report.conflicts;report.diagnostics.push_back("Slot A/B ja ocupado: "+c.file.filename);continue;
        }
        Item fresh;
        fresh.id=c.id;fresh.code="AUTOLOC";fresh.title=c.file.filename;
        fresh.path=c.file.path;fresh.type=ItemType::Tts;
        fresh.durationSeconds=0;
        const std::string anchor=(c.spec.position=='A'&&!now->items.empty())?now->items.front().id:"";
        if(timeline.insertItem(now->id,std::move(fresh),anchor,InsertSide::Before)){
            ++report.inserted;report.insertedIds.push_back(c.id);
        }else{
            ++report.protectedBlocks;report.diagnostics.push_back("Insercao recusada pelo motor: "+c.file.filename);
        }
    }
    return report;
}
} // namespace catarina::radio
