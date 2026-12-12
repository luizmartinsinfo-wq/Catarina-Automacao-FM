#include "smart_music_draw.hpp"
#include "audio_catalog.hpp"
#include "hora_certa.hpp"

#include <algorithm>
#include <array>
#include <ctime>
#include <chrono>
#include <cstring>
#include <cctype>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <cwctype>
#include <random>
#include <chrono>
#include <set>
#include <sstream>
#include <system_error>
#include <unordered_map>
#include <unordered_set>
#ifdef _WIN32
# include <windows.h>
#endif

namespace catarina::catalog {
namespace {
namespace fs=std::filesystem;

std::string utf8(const fs::path& p) {
    const auto raw=p.u8string();
    return {reinterpret_cast<const char*>(raw.data()),raw.size()};
}
fs::path pathOf(const std::string& s) {
    return fs::path(std::u8string(reinterpret_cast<const char8_t*>(s.data()),s.size()));
}
std::string upperAscii(std::string s) {
    for(char& c:s) c=static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}
std::string trim(std::string s) {
    const auto a=s.find_first_not_of(" \t\r\n");
    if(a==std::string::npos) return {};
    const auto b=s.find_last_not_of(" \t\r\n");
    return s.substr(a,b-a+1);
}
std::string normalizedCategory(std::string s) {
    s=upperAscii(trim(std::move(s)));
    return s;
}
std::string normalizeName(std::string s) {
    // Nomes de pastas antigos sao diversos; normalizar so para identificacao
    // da categoria, nunca para chaves de identidade nem codigos do acervo.
    for (const auto& [a,b] : std::array<std::pair<const char*,const char*>,20>{
        {{"Á","A"},{"À","A"},{"Â","A"},{"Ã","A"},{"É","E"},{"Ê","E"},
          {"Í","I"},{"Ó","O"},{"Ô","O"},{"Õ","O"},{"Ú","U"},{"Ç","C"},
          {"á","A"},{"à","A"},{"é","E"},{"í","I"},{"ó","O"},{"ú","U"},
          {"ç","C"},{"ê","E"}}}) {
        std::string::size_type at=0;
        while((at=s.find(a,at))!=std::string::npos) {s.replace(at,std::strlen(a),b);at+=std::strlen(b);}
    }
    return upperAscii(s);
}
std::string classify(const fs::path& root,const fs::path& file) {
    std::error_code ec;
    auto relative=fs::relative(file.parent_path(),root,ec);
    if(ec) relative=file.parent_path();
    std::vector<std::string> folders;
    for(const auto& p:relative) folders.push_back(normalizeName(utf8(p)));
    // Usar primeiro a pasta mais proxima do arquivo para evitar tomar um
    // acervo completo como "MUSICA" quando a subpasta e COMERCIAIS.
    std::reverse(folders.begin(),folders.end());
    for(const auto& s:folders) {
        if(s.find("VINHETA")!=std::string::npos || s=="VHT") return "VINHETA";
        if(s.find("COMERCIA")!=std::string::npos || s=="MAPA") return "COMERCIAL";
        if(s.find("MUSICA")!=std::string::npos || s=="MUSIC") return "MUSICA";
        if(s.find("HORA CERTA")!=std::string::npos || s.find("HORA_CERTA")!=std::string::npos) return "HORA_CERTA";
        if(s.find("TRILHA")!=std::string::npos) return "TRILHA";
        if(s.find("JINGLE")!=std::string::npos) return "JINGLE";
        if(s.find("CHAMADA")!=std::string::npos) return "CHAMADA";
        if(s.find("SPOT")!=std::string::npos) return "SPOT";
        if(s.find("LOCU")!=std::string::npos) return "LOCUCAO";
    }
    return "OUTRO";
}
bool audioFile(const fs::path& file) {
    static const std::set<std::string> ext={".MP3",".WAV",".FLAC",".OGG",".AAC",".M4A",".WMA"};
    return ext.count(upperAscii(utf8(file.extension())))>0;
}
std::uint64_t hash64(const std::string& s) {
    std::uint64_t h=14695981039346656037ULL;
    for(unsigned char c:s){h^=c;h*=1099511628211ULL;}
    return h;
}
std::string hex64(std::uint64_t h){
    std::ostringstream o; o<<std::hex<<std::setw(16)<<std::setfill('0')<<h;return o.str();
}
std::string fileSignature(const fs::path& p) {
    // Assinatura rapida e REPRODUZIVEL: tamanho + primeiro/meio/ultimo 64 KiB.
    // Serve para evitar reatribuir codigo ao encontrar so o mesmo nome em
    // outro caminho. Nao e um hash criptografico de identidade de conteudo.
    std::error_code ec;
    const auto size=fs::file_size(p,ec);
    if(ec) return {};
    std::ifstream in(p,std::ios::binary);
    if(!in)return {};
    std::uint64_t h=14695981039346656037ULL;
    const auto feed=[&](unsigned char byte){h^=byte;h*=1099511628211ULL;};
    for(int byte=0;byte<8;++byte)feed(static_cast<unsigned char>((size>>(byte*8))&255));
    constexpr std::uint64_t kChunk=65536;
    std::vector<std::uint64_t> offsets={0};
    if(size>kChunk) offsets.push_back(size/2>kChunk/2?size/2-kChunk/2:0);
    if(size>2*kChunk) offsets.push_back(size-kChunk);
    std::array<char,65536> buffer{};
    for(auto offset:offsets){
        in.clear();
        in.seekg(static_cast<std::streamoff>(offset),std::ios::beg);
        const auto amount=static_cast<std::streamsize>(std::min(kChunk,size-offset));
        in.read(buffer.data(),amount);
        if(in.gcount()!=amount)return {};
        for(std::streamsize i=0;i<amount;++i)feed(static_cast<unsigned char>(buffer[static_cast<std::size_t>(i)]));
    }
    return "S1:"+hex64(h);
}
// Nome explicito de vinheta: uma copia na pasta de pontes pode ser
// equivalente, mas a assinatura amostral sozinha nao prova igualdade.
bool equalFileBytes(const Record& a,const Record& b) {
    if(a.signature.empty() || a.signature!=b.signature)return false;
    std::error_code ec;
    const auto sizeA=fs::file_size(pathOf(a.path),ec);
    if(ec)return false;
    const auto sizeB=fs::file_size(pathOf(b.path),ec);
    if(ec || sizeA!=sizeB)return false;
    std::ifstream x(pathOf(a.path),std::ios::binary),y(pathOf(b.path),std::ios::binary);
    if(!x || !y)return false;
    std::array<char,65536> first{},second{};
    auto remaining=sizeA;
    while(remaining){
        const auto n=static_cast<std::streamsize>(std::min<std::uintmax_t>(remaining,first.size()));
        x.read(first.data(),n);y.read(second.data(),n);
        if(x.gcount()!=n || y.gcount()!=n || std::memcmp(first.data(),second.data(),static_cast<std::size_t>(n))!=0)return false;
        remaining-=static_cast<std::uintmax_t>(n);
    }
    return x.peek()==std::char_traits<char>::eof() && y.peek()==std::char_traits<char>::eof() && !x.bad() && !y.bad();
}
std::mt19937_64& rng() {
    static thread_local std::mt19937_64 engine([]{
        std::random_device rd;
        std::seed_seq seq{rd(),rd(),rd(),rd()};
        return std::mt19937_64(seq);
    }());
    return engine;
}
bool safeValue(const std::string& s) {
    return s.size()<32768 && s.find('\n')==std::string::npos && s.find('\r')==std::string::npos &&
           s.find('\0')==std::string::npos;
}
bool flushReplace(const fs::path& source,const fs::path& target,std::string& error) {
#ifdef _WIN32
    if (!MoveFileExW(source.c_str(),target.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) {
        error="Windows nao conseguiu substituir o cadastro (codigo "+std::to_string(GetLastError())+")";
        return false;
    }
#else
    std::error_code ec;
    fs::rename(source,target,ec);
    if(ec) {error="Nao foi possivel salvar cadastro: "+ec.message(); return false;}
#endif
    return true;
}
template <typename F> bool writeAtomically(const fs::path& path, const char* header,F callback,std::string& error) {
    std::error_code ec;
    if(!path.parent_path().empty()) fs::create_directories(path.parent_path(),ec);
    if(ec){error="Pasta do cadastro indisponivel: "+ec.message();return false;}
    const auto tmp=pathOf(utf8(path)+".tmp."+hex64(rng()()));
    {
        std::ofstream out(tmp,std::ios::binary|std::ios::trunc);
        if(!out){error="Nao foi possivel criar arquivo temporario do cadastro";return false;}
        out<<header<<'\n';
        callback(out);
        out.flush();
        if(!out) {error="Falha ao gravar o cadastro";out.close();fs::remove(tmp,ec);return false;}
    }
    if(!flushReplace(tmp,path,error)) {fs::remove(tmp,ec);return false;}
    return true;
}
std::string cleanedCode(const std::string& s){return upperAscii(trim(s));}
}

const std::vector<std::string>& Catalog::categories() {
    static const std::vector<std::string> v={"MUSICA","VINHETA","COMERCIAL","TRILHA","JINGLE","CHAMADA","SPOT","LOCUCAO","HORA_CERTA","GERAL","OUTRO"};
    return v;
}
bool Catalog::validCode(const std::string& code,const std::string& category) {
    if(code.empty() || code.size()>16) return false;
    const auto first=code.front();
    if(!((first>='A'&&first<='Z')||(first>='0'&&first<='9'))) return false;
    if(!std::all_of(code.begin()+1,code.end(),[](unsigned char x){return (x>='A'&&x<='Z') || (x>='0'&&x<='9')|| x=='-';})) return false;
    const bool mapCode=code.size()==4 && code[0]=='C' &&
           std::all_of(code.begin()+1,code.end(),[](char c){return c>='0'&&c<='9';});
    const bool provisional=code.size()==8 && code.starts_with("PC") &&
           std::all_of(code.begin()+2,code.end(),[](char c){return c>='0'&&c<='9';});
    if(category=="COMERCIAL")return true;
    return !mapCode && !provisional;
}
bool Catalog::available(const Record& r) {
    std::error_code ec;
    const auto path=pathOf(r.path);
    return fs::is_regular_file(path,ec) && !ec && utf8(path.filename())==r.filename;
}
bool Catalog::signatureMatches(const Record& r) {
    return available(r) && !r.signature.empty() && fileSignature(pathOf(r.path))==r.signature;
}
const Record* Catalog::relocatedVinheta(const Record& old, const FolderRegistry& registry) const {
    // Nao substituir vinculo ativo, codigo manual,
    // nem adivinhar entre duas pastas com copias da mesma vinheta.
    if(old.category!="VINHETA" || old.manualCode || old.signature.empty() ||
       old.folderId.empty() || registry.byId(old.folderId) || old.code.size()<=6 ||
       !std::all_of(old.code.end()-6,old.code.end(),[](char c){return c>='0'&&c<='9';}))return nullptr;
    const auto prefix=old.code.substr(0,old.code.size()-6);
    const auto* dest=registry.byCode(prefix);
    if(!dest || dest->category!="VINHETA" || dest->id==old.folderId)return nullptr;
    const Record* found=nullptr;
    for(const auto& r:records_){
        if(r.folderId!=dest->id || r.category!=old.category || r.filename!=old.filename ||
           r.signature!=old.signature)continue;
        if(found)return nullptr; // ambiguidade: nao selecionar por ordem
        found=&r;
    }
    if(!found || !available(*found))return nullptr;
    // Confirma que o destino e filho direto da pasta cadastrada.
    std::error_code ec;
    if(!fs::equivalent(pathOf(found->path).parent_path(),pathOf(dest->path),ec) || ec)return nullptr;
    return found; // staging confirma a assinatura fisica antes de publicar
}
const Record* Catalog::byId(const std::string& id) const {
    const auto it=std::find_if(records_.begin(),records_.end(),[&](const Record& r){return r.id==id;});
    return it==records_.end()?nullptr:&*it;
}
std::vector<const Record*> Catalog::byCode(const std::string& code) const {
    std::vector<const Record*> found;
    const auto wanted=cleanedCode(code);
    for(const auto& r:records_) if(r.code==wanted) found.push_back(&r);
    return found;
}
std::vector<const Record*> Catalog::byFolder(const std::string& folderId) const {
    std::vector<const Record*> found;
    for(const auto& r:records_) if(r.folderId==folderId) found.push_back(&r);
    return found;
}
std::vector<const Record*> Catalog::byCategory(const std::string& category) const {
    std::vector<const Record*> found;
    for(const auto& r:records_) if(r.category==category) found.push_back(&r);
    return found;
}
bool Catalog::changeCode(const std::string& id,std::string code,std::string& error) {
    code=cleanedCode(code);
    auto it=std::find_if(records_.begin(),records_.end(),[&](const Record& r){return r.id==id;});
    if(it==records_.end()){error="Registro do acervo nao encontrado";return false;}
    if(!validCode(code,it->category)){error="Codigo invalido para a categoria";return false;}
    if(it->category=="COMERCIAL" && (code=="PAUSA"||code=="TXT"||code=="TRILHA"||
        code=="GRADE"||code=="MAPA"||code=="HORA_CERTA"||code=="COMERCIAIS")){
        error="Codigo reservado a um comando operacional";return false;
    }
    it->code=code;
    it->manualCode=true;
    return true;
}
bool Catalog::changeCategory(const std::string& id,std::string category,std::string& error) {
    category=normalizedCategory(std::move(category));
    if(std::find(categories().begin(),categories().end(),category)==categories().end()) {
        error="Categoria invalida"; return false;
    }
    auto it=std::find_if(records_.begin(),records_.end(),[&](const Record& r){return r.id==id;});
    if(it==records_.end()){error="Registro nao encontrado";return false;}
    if(it->category==category) return true;
    // Quando a mudanca para/de COMERCIAL exige outro formato, gerar apenas
    // depois da autorizacao explicita do operador na tela de categoria.
    if(!validCode(it->code,category)) {
        const auto replacement=generateCode(category);
        if(replacement.empty()) {error="Sem codigo disponivel para a categoria nova";return false;}
        it->code=replacement;
        it->manualCode=false;
    }
    it->category=category;
    return true;
}
std::string Catalog::generateFolderCode(const std::string& prefix, const FolderRegistry* registry) const {
    std::uniform_int_distribution<int> distribution(0,999999);
    for(int tries=0;tries<15000;++tries){
        std::ostringstream ss;ss<<prefix<<std::setfill('0')<<std::setw(6)<<distribution(rng());
        if(byCode(ss.str()).empty() && (!registry || !registry->byCode(ss.str())))return ss.str();
    }
    return {};
}
std::string Catalog::generateId() const {
    for(int tries=0;tries<10000;++tries){
        const std::string id="R"+hex64(rng()());
        if(!byId(id)) return id;
    }
    return {};
}
std::string Catalog::generateCode(const std::string& cat) const {
    // NUNCA vincular um comercial automaticamente a C000-C999.
    // O codigo PCxxxxxx e provisório e nao executável no MAPA.
    const std::string prefix=cat=="MUSICA"?"M":cat=="VINHETA"?"V":cat=="COMERCIAL"?"PC":
                             cat=="TRILHA"?"T":cat=="JINGLE"?"J":cat=="CHAMADA"?"H":
                             cat=="SPOT"?"S":cat=="LOCUCAO"?"L":cat=="HORA_CERTA"?"HC":"X";
    const int max=999999;
    std::uniform_int_distribution<int> distribution(0,max);
    for(int tries=0;tries<15000;++tries) {
        std::ostringstream s;
        s<<prefix<<std::setfill('0')<<std::setw(6)<<distribution(rng());
        if(byCode(s.str()).empty()) return s.str();
    }
    for(int k=0;k<=max;++k){
        std::ostringstream s;
        s<<prefix<<std::setfill('0')<<std::setw(6)<<k;
        if(byCode(s.str()).empty()) return s.str();
    }
    return {};
}
bool Catalog::validDate(const std::string& date) {
    if(date.empty())return true;
    if(date.size()!=10||date[4]!='-'||date[7]!='-')return false;
    for(size_t i=0;i<date.size();++i)if(i!=4&&i!=7&&(date[i]<'0'||date[i]>'9'))return false;
    const auto y=std::stoi(date.substr(0,4)),m=std::stoi(date.substr(5,2)),d=std::stoi(date.substr(8,2));
    if(y<1||m<1||m>12||d<1)return false;
    const int days[]={31,28,31,30,31,30,31,31,30,31,30,31};
    return d<=days[m-1]+(m==2&&y%4==0&&(y%100!=0||y%400==0)?1:0);
}
bool Catalog::validBoundary(const std::string& v){
    if(v.size()!=16)return validDate(v);
    if(v[10]!='T'||v[13]!=':'||!validDate(v.substr(0,10)))return false;
    for(auto i:{11,12,14,15})if(v[i]<'0'||v[i]>'9')return false;
    return std::stoi(v.substr(11,2))<24&&std::stoi(v.substr(14,2))<60;
}
bool Catalog::validRange(const std::string& from,const std::string& until){
    if(!validBoundary(from)||!validBoundary(until))return false;
    if(from.empty()||until.empty())return true;
    const auto start=from.size()==10?from+"T00:00":from;
    return until.size()==10?start.substr(0,10)<=until:start<until;
}
bool Catalog::inValidity(const Record& r,const std::string& day,int minute) {
    if(r.validFrom.empty()&&r.validUntil.empty())return true;
    if(day.empty()||!validDate(day)||minute<0||minute>=1440)return false;
    const auto hh=minute/60,mm=minute%60;
    const auto stamp=day+"T"+(hh<10?"0":"")+std::to_string(hh)+":"+(mm<10?"0":"")+std::to_string(mm);
    return (r.validFrom.empty()||stamp>=r.validFrom)&&
        (r.validUntil.empty()||(r.validUntil.size()==10?day<=r.validUntil:stamp<r.validUntil));
}
fs::path Catalog::validityFile(fs::path path){path += ".vigencias";return path;}
bool Catalog::setValidity(const std::string& id,const std::string& from,const std::string& until,std::string& error){
    error.clear();
    if(!validRange(from,until)){
        error="Datas invalidas ou inicio posterior ao fim.";return false;
    }
    for(auto& r:records_)if(r.id==id){r.validFrom=from;r.validUntil=until;return true;}
    error="Audio nao localizado.";return false;
}
bool Catalog::saveValidity(const fs::path& path,std::string& error)const{
    error.clear();
    const bool timed=std::any_of(records_.begin(),records_.end(),[](const auto& r){return r.validFrom.size()==16||r.validUntil.size()==16;});
    return writeAtomically(validityFile(path),timed?"CATARINA_VIGENCIAS_V2":"CATARINA_VIGENCIAS_V1",[&](std::ostream& out){
        for(const auto& r:records_)if(!r.validFrom.empty()||!r.validUntil.empty())
            out<<"V "<<std::quoted(r.id)<<' '<<std::quoted(r.validFrom)<<' '<<std::quoted(r.validUntil)<<'\n';
    },error);
}
bool Catalog::load(const fs::path& path,std::string& error) {
    error.clear();
    std::error_code ec;
    if(!fs::exists(path,ec)) return !ec;
    if(ec || fs::file_size(path,ec)>64*1024*1024 || ec){error="Cadastro indisponivel ou maior que 64 MB";return false;}
    std::ifstream f(path,std::ios::binary);
    std::string header;
    if(!f || !std::getline(f,header) || (header!="CATARINA_ACERVO_V2" && header!="CATARINA_ACERVO_PASTAS_V3")) {error="Formato do cadastro do acervo invalido. Original preservado.";return false;}
    std::vector<Record> staged;
    std::set<std::string> ids,paths;
    std::string line;
    int lineNo=1;
    while(std::getline(f,line)) {
        ++lineNo;
        if(line.empty())continue;
        Record r;
        int manual=0;
        std::istringstream ss(line);
        std::string tag,extra;
        if(!(ss>>tag>>std::quoted(r.id)) ||
            (header=="CATARINA_ACERVO_PASTAS_V3" && !(ss>>std::quoted(r.folderId))) ||
            !(ss>>std::quoted(r.code)>>std::quoted(r.category)>>
               std::quoted(r.filename)>>std::quoted(r.path)>>std::quoted(r.signature)>>manual) ||
            (ss>>extra) || tag!="A" || (manual!=0&&manual!=1) ||
            !safeValue(r.id)||!safeValue(r.folderId)||!safeValue(r.path)||!safeValue(r.filename)||!safeValue(r.signature)||
            !r.signature.starts_with("S1:") || r.signature.size()!=19 ||
            r.id.empty() || r.filename.empty() || r.path.empty() ||
            !validCode(r.code,r.category) ||
            std::find(categories().begin(),categories().end(),r.category)==categories().end() ||
            !ids.insert(r.id).second || !paths.insert(r.path).second) {
            error="Cadastro invalido na linha "+std::to_string(lineNo)+". Original preservado.";
            return false;
        }
        r.manualCode=manual==1;
        staged.push_back(std::move(r));
        if(staged.size()>100000){error="Cadastro ultrapassou 100 mil registros";return false;}
    }
    if(!f.eof()){error="Falha ao ler o cadastro do acervo";return false;}
    const auto dates=validityFile(path);
    if(fs::exists(dates,ec)){
        if(ec||fs::file_size(dates,ec)>16*1024*1024||ec){error="Vigencias indisponiveis.";return false;}
        std::ifstream vf(dates,std::ios::binary);std::string head;
        if(!vf||!std::getline(vf,head)||(head!="CATARINA_VIGENCIAS_V1"&&head!="CATARINA_VIGENCIAS_V2")){error="Formato de vigencias invalido; original preservado.";return false;}
        std::unordered_map<std::string,std::pair<std::string,std::string>> periods;
        while(std::getline(vf,line)){
            if(line.empty())continue;
            std::istringstream row(line);std::string tag,id,from,until,extra;
            if(!(row>>tag>>std::quoted(id)>>std::quoted(from)>>std::quoted(until))||
                (row>>extra)||tag!="V"||id.empty()||!safeValue(id)||!validRange(from,until)||
                (head=="CATARINA_VIGENCIAS_V1"&&(from.size()==16||until.size()==16))||!periods.emplace(id,std::make_pair(from,until)).second||
                periods.size()>100000){error="Linha de vigencia invalida; original preservado.";return false;}
        }
        if(!vf.eof()){error="Falha ao ler vigencias.";return false;}
        for(auto& record:staged)if(auto it=periods.find(record.id);it!=periods.end()){
            record.validFrom=it->second.first;record.validUntil=it->second.second;
        }
    }else if(ec){error="Falha ao verificar vigencias.";return false;}
    records_=std::move(staged);
    return true;
}
bool Catalog::save(const fs::path& path,std::string& error) const {
    error.clear();
    return writeAtomically(path,"CATARINA_ACERVO_PASTAS_V3",[&](std::ostream& out){
        for(const auto& r:records_) out<<"A "<<std::quoted(r.id)<<' '<<std::quoted(r.folderId)<<' '<<std::quoted(r.code)<<' '
            <<std::quoted(r.category)<<' '<<std::quoted(r.filename)<<' '
            <<std::quoted(r.path)<<' '<<std::quoted(r.signature)<<' '
            <<(r.manualCode?1:0)<<'\n';
    },error);
}
bool Catalog::publishPrepared(const fs::path& prepared,const fs::path& target,std::string& error){
    error.clear();return flushReplace(prepared,target,error);
}
bool Catalog::ensureRegisteredFile(const fs::path& file, const FolderRegistry& folders,
                                   bool& changed, std::string& error) {
    return ensureFile(file,folders,changed,error,nullptr);
}
bool Catalog::ensureMarkerFile(const fs::path& file, const FolderRegistry& folders,
                              std::string& recordId, bool& changed, std::string& error) {
    recordId.clear();
    return ensureFile(file,folders,changed,error,&recordId);
}
bool Catalog::ensureFile(const fs::path& file, const FolderRegistry& folders,
                         bool& changed, std::string& error, std::string* markerId) {
    changed=false;
    error.clear();
    std::error_code ec;
    if(fs::is_symlink(file,ec) || ec || !fs::is_regular_file(file,ec) || ec || !audioFile(file)) {
        error="Arquivo ausente ou formato de audio nao cadastravel"; return false;
    }
    const auto absolute=fs::weakly_canonical(file,ec);
    if(ec){error="Nao foi possivel resolver caminho do audio";return false;}
    auto canonicalEq=[](const fs::path& a,const fs::path& b) {
#ifdef _WIN32
        auto left=fs::path(a).make_preferred().wstring(),right=fs::path(b).make_preferred().wstring();
        return CompareStringOrdinal(left.c_str(),-1,right.c_str(),-1,TRUE)==CSTR_EQUAL;
#else
        return a==b;
#endif
    };
    // Use the existing ID for marker editing BEFORE consulting folder ownership.
    // A folder can be removed/recreated while the same physical file is still
    // used in GRADE, MAPA or a quick button. Never move/recode that record here.
    // Compare canonical and requested lexical paths without opening every file.
    const auto requested=fs::absolute(file,ec).lexically_normal();
    if(ec){error="Nao foi possivel resolver caminho do audio";return false;}
    const Record* existing=nullptr;
    for(const auto& record:records_){
        const auto stored=pathOf(record.path).lexically_normal();
        if(!canonicalEq(stored,absolute)&&!canonicalEq(stored,requested))continue;
        if(existing){error="Mais de um cadastro para o mesmo caminho; reconciliar Acervo antes de editar";return false;}
        existing=&record;
    }
    if(markerId&&existing){*markerId=existing->id;return true;}
    const FolderEntry* owner=nullptr;
    for(const auto& folder:folders.folders()){
        std::error_code rootError;
        auto root=fs::weakly_canonical(pathOf(folder.path),rootError);
        if(!rootError && canonicalEq(root,absolute.parent_path())){
            owner=&folder;break;
        }
    }
    if(!owner){error="Audio fora de uma pasta cadastrada (subpastas nao sao automaticas)";return false;}
    const std::string name=utf8(absolute.filename());
    if(existing){
        if(existing->folderId!=owner->id){error="Arquivo ja pertence a outro cadastro";return false;}
        return true; // ordinary registration still enforces folder ownership
    }
    std::string code;
    if(owner->category=="COMERCIAL"){
        const auto stem=upperAscii(utf8(absolute.stem()));
        if(stem.size()>=4 && stem.front()=='C' &&
           std::all_of(stem.begin()+1,stem.begin()+4,[](char x){return x>='0'&&x<='9';}) &&
           (stem.size()==4 || stem[4]==' ' || stem[4]=='_' || stem[4]=='-'))
            code=stem.substr(0,4);

    }
    const auto signature=fileSignature(absolute);
    if(signature.empty()){error="Nao foi possivel ler o audio para gerar cadastro seguro";return false;}
    // Reassociar o mesmo audio movido dentro da mesma pasta quando identidade for unica.
    std::vector<std::size_t> moved;
    for(std::size_t i=0;i<records_.size();++i){
        const auto& r=records_[i];
        if(r.folderId==owner->id && r.filename==name && r.signature==signature && !available(r))
            moved.push_back(i);
    }
    if(moved.size()==1){
        auto& record=records_[moved.front()];record.path=utf8(absolute);
        if(markerId)*markerId=record.id;
        changed=true;return true;
    }
    Record record;
    record.folderId=owner->id;
    record.id=generateId();record.filename=name;record.path=utf8(absolute);
    record.signature=signature;record.category=owner->category;
    record.code=code.empty()?generateFolderCode(owner->code,&folders):code;
    if(record.id.empty()||record.code.empty()||!validCode(record.code,record.category)){
        error="Falha na geracao de codigo individual";return false;
    }
    if(markerId)*markerId=record.id;
    records_.push_back(std::move(record));changed=true;return true;
}

ScanResult Catalog::scanRegistered(const FolderEntry& folder, const FolderRegistry* registry,
                                   bool transferExisting, bool onlyStableNew) {
    ScanResult result;
    std::error_code ec;
    const auto root=fs::weakly_canonical(pathOf(folder.path),ec);
    if(ec || !fs::is_directory(root,ec)){
        result.warnings.push_back("Pasta cadastrada indisponivel: "+folder.path+". Nenhum cadastro alterado.");
        return result;
    }
    // SOMENTE a pasta escolhida. NUNCA percorre subpastas nem infere categorias.
    std::vector<fs::path> files;
    const auto folderStamp=fs::last_write_time(root,ec);
    if(ec){result.warnings.push_back("Pasta indisponivel; cadastro preservado.");return result;}
    fs::directory_iterator it(root,fs::directory_options::none,ec),end;
    for(;it!=end;it.increment(ec)){
        if(ec)break;
        std::error_code le;
        const auto state=it->symlink_status(le);
        if(le){result.warnings.push_back("Leitura incompleta; cadastro preservado.");return result;}
        if(fs::is_regular_file(state)&&audioFile(it->path())){
            if(files.size()>=100000){result.warnings.push_back("Limite de 100 mil audios; nenhum cadastro alterado.");return result;}
            files.push_back(it->path());
        }
    }
    if(ec){result.warnings.push_back("Erro de leitura da pasta; cadastro preservado: "+ec.message());return result;}
    std::sort(files.begin(),files.end(),[](const auto& a,const auto& b){return utf8(a)<utf8(b);});
    result.foundFiles=static_cast<int>(files.size());
    Catalog staged=*this;
    struct Incoming{std::string path,name,signature,code;};
    std::vector<Incoming> incoming;
    std::set<std::string> visited;
    // Indexar caminhos uma vez, inclusive variantes de caixa no Windows.
    // Nunca transferir por nome isolado nem por coincidencia de codigo.
    auto pathKey=[](const fs::path& p){
        auto key=p.lexically_normal().native();
#ifdef _WIN32
        std::transform(key.begin(),key.end(),key.begin(),[](wchar_t c){return std::towupper(c);});
#endif
        return key;
    };
    std::map<fs::path::string_type,std::vector<std::size_t>> byPath;
    for(std::size_t i=0;i<staged.records_.size();++i)
        byPath[pathKey(pathOf(staged.records_[i].path))].push_back(i);
    for(const auto& p:files){
        const auto name=utf8(p.filename()), key=utf8(p);
        const auto found=byPath.find(pathKey(p));
        if(found!=byPath.end()){
            if(found->second.size()!=1){
                result.warnings.push_back("Caminho ambiguo no cadastro; revise manualmente: "+name);
                ++result.uncatalogued;continue;
            }
            auto& existing=staged.records_[found->second.front()];
            if(existing.folderId!=folder.id){
                if(!transferExisting){
                    result.warnings.push_back("Arquivo ja vinculado a outra pasta. Use RECUPERAR VINCULOS: "+name);
                    ++result.uncatalogued;continue;
                }
                // Preservar o contrato C000-C999 do MAPA e os codigos antigos.
                // Nao recodificar ao transferir: incompatibilidade fica pendente.
                const bool commercial=(existing.category=="COMERCIAL");
                if(commercial!=(folder.category=="COMERCIAL") ||
                   !validCode(existing.code,folder.category) ||
                   (registry && registry->byCode(existing.code)) ||
                   existing.filename!=name || existing.signature!=fileSignature(p)){
                    result.warnings.push_back("Vinculo preservado: codigo, categoria ou identidade do audio incompativel: "+name);
                    ++result.uncatalogued;continue;
                }
                existing.folderId=folder.id;
                existing.category=folder.category;
                existing.path=key;
                visited.insert(existing.id);
                ++result.transferred;continue;
            }
            visited.insert(existing.id);
            if(!onlyStableNew && (existing.filename!=name || !signatureMatches(existing))){
                const auto signature=fileSignature(p);
                if(signature.empty()){
                    result.warnings.push_back("Audio alterado ainda indisponivel: "+name);
                    ++result.uncatalogued;continue;
                }
                // Same physical pathname: preserve ID, manual code and period.
                existing.filename=name;existing.path=key;existing.signature=signature;
                ++result.updatedRecords;continue;
            }
            ++result.unchanged;continue;
        }
        if(onlyStableNew){
            std::error_code ageError;
            const auto modified=fs::last_write_time(p,ageError);
            if(ageError || fs::file_time_type::clock::now()-modified<std::chrono::seconds(5)){
                ++result.uncatalogued;continue;
            }
        }
        std::string code;
        if(folder.category=="COMERCIAL"){
            const auto stem=upperAscii(utf8(p.stem()));
            if(stem.size()>=4 && stem.front()=='C' &&
               std::all_of(stem.begin()+1,stem.begin()+4,[](char c){return c>='0'&&c<='9';}) &&
               (stem.size()==4 || stem[4]==' '||stem[4]=='_'||stem[4]=='-')) {
                code=stem.substr(0,4);
            }
            // No legacy prefix: allocate an ordinary individual folder code. 
        }
        const auto signature=fileSignature(p);
        if(signature.empty()){result.warnings.push_back("Nao foi possivel ler audio: "+name);++result.uncatalogued;continue;}
        incoming.push_back({key,name,signature,code});
    }
    // Todos os audios Cnnn registrados na pasta COMERCIAIS integram o mesmo
    // rodizio. Nao existe limite fixo por anunciante nem colisao por nomes distintos.
    // Reassociar arquivo movido SOMENTE no cadastro da mesma pasta, pelo
    // nome e assinatura iguais e com correspondencia 1:1, nunca por palpite.
    std::map<std::pair<std::string,std::string>,std::vector<std::size_t>> absent;
    for(std::size_t i=0;i<staged.records_.size();++i){
        const auto& r=staged.records_[i];
        if(r.folderId==folder.id&&!visited.count(r.id)&&!available(r))
            absent[{(!onlyStableNew&&!transferExisting)?std::string{}:r.filename,r.signature}].push_back(i);
    }
    std::map<std::pair<std::string,std::string>,int> incomingCount;
    for(const auto& n:incoming)++incomingCount[{(!onlyStableNew&&!transferExisting)?std::string{}:n.name,n.signature}];
    std::unordered_set<std::string> usedIds,usedCodes;
    for(const auto& rec:staged.records_){usedIds.insert(rec.id);usedCodes.insert(rec.code);}
    std::uniform_int_distribution<int> codeDraw(0,999999);
    auto nextId=[&](){for(int j=0;j<10000;++j){auto id="R"+hex64(rng()());if(usedIds.insert(id).second)return id;}return std::string{};};
    auto nextCode=[&](){for(int j=0;j<15000;++j){std::ostringstream o;o<<folder.code<<std::setfill('0')<<std::setw(6)<<codeDraw(rng());auto code=o.str();if((!registry||!registry->byCode(code))&&usedCodes.insert(code).second)return code;}return std::string{};};
    for(const auto& n:incoming){
        const auto key=std::make_pair((!onlyStableNew&&!transferExisting)?std::string{}:n.name,n.signature);
        const auto old=absent.find(key);
        if(old!=absent.end()&&old->second.size()==1&&incomingCount[key]==1){
            auto& r=staged.records_[old->second.front()];
            // Código comercial foi extraido do nome; nao importar codigo antigo
            // se o nome mudou ou se a identidade nao bate.
            r.path=n.path;r.filename=n.name;visited.insert(r.id);++result.movedFiles;continue;
        }
        Record r;r.folderId=folder.id;r.id=nextId();r.filename=n.name;
        r.path=n.path;r.signature=n.signature;r.category=folder.category;
        r.code=n.code.empty()?nextCode():n.code;
        if(r.id.empty()||r.code.empty()||!validCode(r.code,r.category)){
            result.warnings.push_back("Falha ao gerar codigo para "+n.name);++result.uncatalogued;continue;
        }
        staged.records_.push_back(std::move(r));++result.newRecords;
    }
    // Destructive reconciliation is explicit only. Automatic incremental
    // indexing and recovery retain their original conservative policy.
    // A failed enumeration or changed folder must not be treated as deletion.
    if(!onlyStableNew&&!transferExisting && result.warnings.empty()){
        std::error_code verify;
        const auto afterStamp=fs::last_write_time(root,verify);
        if(!verify && folderStamp==afterStamp && fs::is_directory(root,verify)&&!verify){
            std::set<fs::path::string_type> present;
            for(const auto& file:files)present.insert(pathKey(file));
            result.removedRecords=static_cast<int>(std::erase_if(staged.records_,[&](const Record& r){
                if(r.folderId!=folder.id)return false;
                const auto path=pathOf(r.path);
                // Old paths after a folder relocation are retained for explicit recovery.
                if(pathKey(path.parent_path())!=pathKey(root)||present.count(pathKey(path)))return false;
                std::error_code missing;
                const auto state=fs::symlink_status(path,missing);
                return state.type()==fs::file_type::not_found &&
                    (!missing||missing==std::errc::no_such_file_or_directory);
            }));
        }else result.warnings.push_back("Pasta mudou durante a leitura; limpeza adiada.");
    }
    records_=std::move(staged.records_);
    return result;
}

ScanResult Catalog::scan(const fs::path& rawRoot) {
    ScanResult result;
    std::error_code ec;
    const auto root=fs::weakly_canonical(rawRoot,ec);
    if(ec || !fs::is_directory(root,ec)) {
        result.warnings.push_back("Pasta do acervo indisponivel. Nenhum cadastro alterado.");
        return result;
    }
    std::vector<fs::path> files;
    fs::recursive_directory_iterator it(root,fs::directory_options::skip_permission_denied,ec),end;
    while(!ec && it!=end) {
        if(files.size()>=100000){result.warnings.push_back("Limite de 100 mil audios; escaneamento cancelado.");return result;}
        std::error_code local;
        const auto path=it->path();
        if(!it->is_symlink(local) && it->is_regular_file(local) && !local && audioFile(path)) files.push_back(path);
        it.increment(ec);
    }
    if(ec) {result.warnings.push_back("Falha ao ler acervo; nenhuma alteracao aplicada: "+ec.message());return result;}
    std::sort(files.begin(),files.end(),[](const auto& a,const auto& b){return utf8(a)<utf8(b);});
    result.foundFiles=static_cast<int>(files.size());
    // Tudo e aplicado numa copia: uma falha nunca deixa metade da varredura no cadastro.
    Catalog staged=*this;
    std::unordered_set<std::string> visited;
    struct NewFile {std::string path,name,category,signature;};
    std::vector<NewFile> incoming;
    for(const auto& p:files){
        const auto name=utf8(p.filename()), key=utf8(p);
        const auto existing=std::find_if(staged.records_.begin(),staged.records_.end(),[&](const Record& r){return r.path==key;});
        if(existing!=staged.records_.end()){
            visited.insert(existing->id);
            if(existing->filename!=name) {
                result.warnings.push_back("Nome alterado no mesmo caminho: "+key+". Requer revisao manual.");
            }
            ++result.unchanged;
        } else {
            const auto signature=fileSignature(p);
            if(signature.empty()) {
                result.warnings.push_back("Nao foi possivel ler assinatura do audio; nao cadastrado: "+key);
                ++result.uncatalogued;
                continue;
            }
            incoming.push_back({key,name,classify(root,p),signature});
        }
    }
    // Reassociacao somente quando um nome corresponde a um unico registro
    // antigo desaparecido E um unico novo caminho. Nunca adivinhar duplicatas.
    std::map<std::pair<std::string,std::string>,std::vector<std::size_t>> absent;
    for(std::size_t i=0;i<staged.records_.size();++i){
        const auto& r=staged.records_[i];
        if(!visited.count(r.id) && !available(r)) absent[{r.filename,r.category}].push_back(i);
    }
    std::map<std::pair<std::string,std::string>,int> newCount;
    for(const auto& n:incoming) ++newCount[{n.name,n.category}];
    for(const auto& n:incoming) {
        const auto key=std::make_pair(n.name,n.category);
        const auto found=absent.find(key);
        if(found!=absent.end() && found->second.size()==1 && newCount[key]==1){
            auto& old=staged.records_[found->second.front()];
            if(old.signature==n.signature) {
                old.path=n.path;
                visited.insert(old.id);
                ++result.movedFiles;
                continue;
            }
            result.warnings.push_back("Mesmo nome, conteudo diferente; codigo anterior nao foi reatribuido: "+n.name);
        }
        Record record;
        record.id=staged.generateId();
        record.category=n.category;
        record.filename=n.name;
        record.path=n.path;
        record.signature=n.signature;
        record.code=staged.generateCode(n.category);
        if(record.id.empty()||record.code.empty()){
            ++result.uncatalogued;
            result.warnings.push_back("Sem codigo livre; arquivo nao cadastrado: "+n.name);
            continue;
        }
        staged.records_.push_back(std::move(record));
        ++result.newRecords;
    }
    records_=std::move(staged.records_);
    return result;
}

bool SelectionJournal::load(const fs::path& path,std::string& error) {
    error.clear();
    std::error_code ec;
    if(!fs::exists(path,ec)) return !ec;
    if(ec || fs::file_size(path,ec)>32*1024*1024 || ec){error="Arquivo de fixacao indisponivel ou muito grande";return false;}
    std::ifstream f(path,std::ios::binary);
    std::string header;
    if(!f || !std::getline(f,header) || header!="CATARINA_SORTEIOS_FIXOS_V1") {
        error="Formato do arquivo de sorteios invalido. Arquivo preservado.";return false;
    }
    std::map<std::string,std::string> staged;
    std::map<std::string,std::vector<std::string>> rotations;
    std::string line;
    int number=1;
    while(std::getline(f,line)) {
        ++number;
        if(line.empty())continue;
        std::istringstream ss(line);
        std::string tag,key,id,extra;
        if(!(ss>>tag>>std::quoted(key)>>std::quoted(id)) || (ss>>extra) ||
           (tag!="P" && tag!="R")||key.empty()||id.empty()||!safeValue(key)||!safeValue(id)) {
            error="Sorteios invalidos na linha "+std::to_string(number)+"; original preservado.";return false;
        }
        if(tag=="P"){
            if(!staged.emplace(key,id).second){error="Fixacao duplicada na linha "+std::to_string(number);return false;}
        } else {
            // R code recordId : pertence ao historico da rodada comercial.
            if(key.size()!=4 || key[0]!='C' ||
               !std::all_of(key.begin()+1,key.end(),[](char c){return c>='0'&&c<='9';}) ||
               std::find(rotations[key].begin(),rotations[key].end(),id)!=rotations[key].end()) {
                error="Rodizio comercial invalido na linha "+std::to_string(number);return false;
            }
            rotations[key].push_back(id);
        }
    }
    if(!f.eof()){error="Erro de leitura dos sorteios";return false;}
    choices_=std::move(staged);commercialCycle_=std::move(rotations);lastGroup_.clear();dirty_=false;
    return true;
}
bool SelectionJournal::save(const fs::path& path,std::string& error) const {
    error.clear();
    return writeAtomically(path,"CATARINA_SORTEIOS_FIXOS_V1",[&](std::ostream& out){
        for(const auto& [key,id]:choices_)out<<"P "<<std::quoted(key)<<' '<<std::quoted(id)<<'\n';
        for(const auto& [code,ids]:commercialCycle_)
            for(const auto& id:ids)out<<"R "<<std::quoted(code)<<' '<<std::quoted(id)<<'\n';
    },error);
}
const std::string* SelectionJournal::find(const std::string& key) const {
    const auto it=choices_.find(key);
    return it==choices_.end()?nullptr:&it->second;
}
void SelectionJournal::pin(const std::string& key,const std::string& recordId){
    const auto [it,inserted]=choices_.emplace(key,recordId);
    if(inserted)dirty_=true;
}
void SelectionJournal::unpinForValidity(const std::string& key){
    if(choices_.erase(key))dirty_=true;
}
const std::string* SelectionJournal::selectCommercial(
    const std::string& key,const std::string& code,const std::vector<const Record*>& candidates) {
    // Nunca altera uma escolha que ja foi fixada em conferencia anterior.
    if(const auto* existing=find(key))return existing;
    if(candidates.empty())return nullptr;
    auto& used=commercialCycle_[code];
    std::set<std::string> eligible;
    for(const auto* r:candidates)eligible.insert(r->id);
    // Arquivos retirados deixam o rodizio sem reatribuir ocorrencias ja fixadas.
    std::erase_if(used,[&](const auto& id){return !eligible.count(id);});
    if(used.size()==eligible.size())used.clear(); // todas as pecas passaram pelo AR
    const Record* choice=nullptr;
    for(const auto* r:candidates){
        if(std::find(used.begin(),used.end(),r->id)==used.end()) {choice=r;break;}
    }
    if(!choice)return nullptr;
    pin(key,choice->id);
    used.push_back(choice->id);
    dirty_=true;
    return find(key);
}
const Record* SelectionJournal::selectGroup(const std::string& key,const std::string& code,
                                             const std::vector<const Record*>& candidates){
    if(candidates.empty())return nullptr;
    if(const auto* pinned=find(key)){
        for(const auto* r:candidates)if(r->id==*pinned){lastGroup_[code]=r->id;return r;}
        return nullptr; // jamais substituir uma escolha fixada silenciosamente
    }
    std::vector<const Record*> pool=candidates;
    if(pool.size()>1){const auto last=lastGroup_.find(code);
        if(last!=lastGroup_.end())std::erase_if(pool,[&](const Record* r){return r->id==last->second;});}
    std::uniform_int_distribution<std::size_t> draw(0,pool.size()-1);
    const auto* selected=pool[draw(rng())];
    pin(key,selected->id);lastGroup_[code]=selected->id;return selected;
}
std::string SelectionJournal::key(const std::string& blockId,std::size_t i,const std::string& token){
    return blockId+"#"+std::to_string(i)+"#"+upperAscii(token);
}

ResolutionIndex::ResolutionIndex(const Catalog& catalog){
    for(const auto& r:catalog.records()){
        ids_.emplace(r.id,&r);
        codes_[r.code].push_back(&r);
        const auto name=normalizeName(r.filename);
        const auto stem=normalizeName(utf8(pathOf(r.filename).stem()));
        names_[name].push_back(&r);
        if(stem!=name)names_[stem].push_back(&r);
        for(const auto* v:{&r.validFrom,&r.validUntil}){
            if(v->size()!=16)continue;
            boundaries_[v->substr(0,10)].push_back(std::stoi(v->substr(11,2))*60+std::stoi(v->substr(14,2)));
        }
    }
    for(auto& [date,minutes]:boundaries_){
        std::sort(minutes.begin(),minutes.end());
        minutes.erase(std::unique(minutes.begin(),minutes.end()),minutes.end());
    }
}
const Record* ResolutionIndex::byId(const std::string& id) const{
    const auto it=ids_.find(id);return it==ids_.end()?nullptr:it->second;
}
const std::vector<const Record*>& ResolutionIndex::byCode(const std::string& code) const{
    static const std::vector<const Record*> empty;
    const auto it=codes_.find(cleanedCode(code));return it==codes_.end()?empty:it->second;
}
const std::vector<const Record*>& ResolutionIndex::byName(const std::string& name) const{
    static const std::vector<const Record*> empty;
    const auto it=names_.find(normalizeName(name));return it==names_.end()?empty:it->second;
}
int ResolutionIndex::validityBoundary(const std::string& date,int minute) const{
    const auto it=boundaries_.find(date);if(it==boundaries_.end())return 0;
    const auto& values=it->second;
    const auto end=std::upper_bound(values.begin(),values.end(),minute);
    return end==values.begin()?0:*std::prev(end);
}
BlockResolution resolve(const txt::PlannedBlock& block, const Catalog& catalog,
                        SelectionJournal& journal, PoolCache* poolCache, const FolderRegistry* registry,
                        rules::SmartMusicDraw* smartDraw, const ResolutionIndex* index) {
    const auto byCode=[&](const std::string& code)->std::vector<const Record*>{
        return index?index->byCode(code):catalog.byCode(code);
    };
    const auto byId=[&](const std::string& id){return index?index->byId(id):catalog.byId(id);};
    if(smartDraw)smartDraw->begin(block);
    BlockResolution result;
    result.blockId=block.id;
    std::string token;
    std::vector<std::string> tokens;
    bool inName=false;
    auto push=[&]{if(!token.empty()){tokens.push_back(std::move(token));token.clear();}};
    for(unsigned char ch:block.codes){
        if(ch=='[' && !inName){push();inName=true;token.push_back('[');}
        else if(ch==']' && inName && !token.empty() && token.back()=='\\'){
            token.pop_back(); token.push_back(']'); // literal ] dentro do nome
        }
        else if(ch==']' && inName){token.push_back(']');inName=false;push();}
        else if(!inName && (std::isspace(ch) || ch==',' || ch==';' || ch=='|'))push();
        else token.push_back(static_cast<char>(ch));
    }
    push();
    std::set<std::string> used;
    const auto eligible=[&](const Record& r){return Catalog::inValidity(r,block.date,block.minuteOfDay)&&Catalog::available(r);};
    // Cache is per civil day: the same code may change at midnight.
    // A cache may be reused only between consecutive validity boundaries.
    // No per-minute cache explosion for large untimed music folders.
    int boundary=index?index->validityBoundary(block.date,block.minuteOfDay):0;
    if(!index)for(const auto& r:catalog.records()){
        for(const auto* v:{&r.validFrom,&r.validUntil}){
            if(v->size()!=16||v->compare(0,10,block.date)!=0)continue;
            const int m=std::stoi(v->substr(11,2))*60+std::stoi(v->substr(14,2));
            if(m<=block.minuteOfDay)boundary=std::max(boundary,m);
        }
    }
    const auto validitySuffix=":DAY:"+block.date+":PERIOD:"+std::to_string(boundary);
    const auto now=std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local,&now);
#else
    localtime_r(&now,&local);
#endif
    char todayBuffer[16]{};std::strftime(todayBuffer,sizeof(todayBuffer),"%Y-%m-%d",&local);
    const std::string today=todayBuffer;
    const bool futureOrCurrent=block.date>today||(block.date==today&&block.minuteOfDay>=local.tm_hour*60+local.tm_min);
    // Primeiro o nome REAL do arquivo (sem extensao), depois a grafia
    // equivalente sem acento/caixa. Isso evita falsos ambiguos quando so
    // UMA versao corresponde exatamente ao titulo escrito no TXT.
    // Dois arquivos diferentes com o MESMO nome seguem ambiguos por seguranca.
    auto matchesAudioName=[&](const std::string& requested){
        const auto cacheKey="NAME:"+block.source+":"+requested+validitySuffix;
        if(poolCache){auto it=poolCache->find(cacheKey);if(it!=poolCache->end())return it->second;}
        std::vector<const Record*> exact,folded;
        const auto wanted=normalizeName(requested);
        auto addUnique=[](std::vector<const Record*>& dst,const Record* rec){
            const auto it=std::find_if(dst.begin(),dst.end(),[&](const Record* prev){
                return prev->path==rec->path;
            });
            if(it==dst.end())dst.push_back(rec); // cadastro duplicado do mesmo arquivo
        };
        const auto examine=[&](const Record& r){
            if((r.category=="COMERCIAL")!=(block.source=="MAPA"))return;
            const auto stem=utf8(pathOf(r.filename).stem());
            const bool isExact=stem==requested||r.filename==requested;
            if(!isExact && normalizeName(stem)!=wanted &&
               normalizeName(r.filename)!=wanted)return;
            // Evitar consultar o disco para todos os nomes nao correspondentes.
            if((registry && (r.folderId.empty() || !registry->byId(r.folderId))) ||
               !eligible(r))return;
            if(isExact)addUnique(exact,&r);
            else addUnique(folded,&r);
        };
        if(index){for(const auto* candidate:index->byName(requested))examine(*candidate);}
        else for(const auto& record:catalog.records())examine(record);
        auto matches=exact.empty()?std::move(folded):std::move(exact);
        // Apenas a GRADE por nome, nunca codigo explicito nem rodizio MAPA.
        // Havendo uma VHT e copias VP/PONTES realmente iguais, preferir VHT.
        // Outros nomes duplicados ou versoes diferentes seguem AMBIGUO.
        if(block.source=="GRADE" && registry && matches.size()>1){
            const auto* primary=registry->byCode("VHT");
            const Record* chosen=nullptr;
            bool valid=primary && primary->category=="VINHETA";
            for(const auto* r:matches){
                if(!valid)break;
                const auto* owner=registry->byId(r->folderId);
                if(r->category!="VINHETA" || !owner || owner->category!="VINHETA") {valid=false;break;}
                if(r->folderId==primary->id){
                    if(chosen){valid=false;break;}
                    chosen=r;
                }else if(owner->code!="VP" && owner->code!="PONTES") {valid=false;break;}
            }
            if(valid && chosen && Catalog::signatureMatches(*chosen)){
                for(const auto* r:matches){
                    if(r==chosen)continue;
                    if(r->filename!=chosen->filename || !equalFileBytes(*chosen,*r)) {valid=false;break;}
                }
                if(valid)return std::vector<const Record*>{chosen};
            }
        }
        if(poolCache)poolCache->emplace(cacheKey,matches);
        return matches;
    };
    // Preserve known code sequences; otherwise an exact full commercial
    // filename (even ALL CAPS) can identify one recording.
    if(block.source=="MAPA"&&tokens.size()>1&&block.codes.find_first_of("[],;|")==std::string::npos){
        bool allKnown=true;
        for(const auto& word:tokens){
            const auto c=upperAscii(word);
            if(c=="PAUSA"||c=="HORA_CERTA"||(registry&&registry->byCode(c))||
               !byCode(c).empty())continue;
            allKnown=false;break;
        }
        if(!allKnown&&!matchesAudioName(block.codes).empty())tokens={"["+block.codes+"]"};
    }
    for(std::size_t i=0;i<tokens.size();++i){
        TokenResolution tr;
        tr.token=tokens[i];
        auto code=upperAscii(tr.token);
        const auto hasCommercial=[&](const std::string& value){
            const auto matches=byCode(value);
            return std::any_of(matches.begin(),matches.end(),[](const Record* r){
                return r->category=="COMERCIAL" && (!r->folderId.empty()||r->manualCode);
            });
        };
        if(block.source=="MAPA" && code.size()==6 && code[0]=='C' && code.ends_with("-A") &&
           std::all_of(code.begin()+1,code.begin()+4,[](char c){return c>='0'&&c<='9';}) &&
           !hasCommercial(code))
            code.resize(4);
        const bool commercialCode=block.source=="MAPA"&&hasCommercial(code);
        const auto* configured=(block.source=="MAPA"&&commercialCode)?nullptr:(registry?registry->byCode(code):nullptr);
        const auto selectionKey=SelectionJournal::key(block.id,i,tr.token);
        // REV6.12.5: a escolha ja fixada identifica o audio, nao a sua
        // organizacao visual nem a pasta que o possuia antes da recuperacao.
        // Apenas VINHETA na GRADE; nunca relaxar o rodizio comercial.
        const auto* previous=journal.find(selectionKey);
        const auto* pinnedRecord=previous?byId(*previous):nullptr;
        // Only a known date restriction may release a future pin. Missing files
        // still follow the existing strict policy; past occurrences are never repinned.
        if(futureOrCurrent&&pinnedRecord&&!Catalog::inValidity(*pinnedRecord,block.date,block.minuteOfDay)){
            journal.unpinForValidity(selectionKey);previous=nullptr;pinnedRecord=nullptr;
        }
        auto registeredVinheta=[&](const Record* r){
            if(!registry || !r || r->category!="VINHETA" || r->folderId.empty())return false;
            const auto* owner=registry->byId(r->folderId);
            return owner && owner->category=="VINHETA" && eligible(*r);
        };
        const bool retiredVinheta=block.source=="GRADE" && registry && !configured &&
            FolderRegistry::validPrefix(code) && previous && byCode(code).empty() &&
            registeredVinheta(pinnedRecord);
        // VHT e o comando historico conhecido. Se nao houver escolha fixada,
        // so recuperar o grupo por codigos automaticos inequivocos do prefixo.
        const bool legacyVht=block.source=="GRADE" && registry && !configured &&
            code=="VHT" && byCode(code).empty();
        // LEITURA/TXT e um comando operacional valido tanto no bloco
        // musical (GRADE) quanto no intervalo comercial (MAPA).
        if(tr.token.starts_with("[STREAM:")){
            tr.status="COMANDO_STREAMING"; // validado pelo staging, nunca procura arquivo local
        }else if(tr.token.starts_with("[TXT:") && tr.token.ends_with("]") &&
           (block.source=="GRADE" || block.source=="MAPA")){
            const auto input=pathOf(tr.token.substr(5,tr.token.size()-6));
            std::error_code fileError;
            const auto p=fs::weakly_canonical(input,fileError);
            if(fileError || !fs::is_regular_file(p,fileError) || fileError ||
               upperAscii(utf8(p.extension()))!=".TXT"){
                tr.status="NAO_ENCONTRADO";
                tr.details="Leitura/TXT indisponivel; arquivo nao encontrado";
            }else{
                tr.status="COMANDO_TXT";
                tr.path=utf8(p);
                tr.filename=utf8(p.filename());
                tr.code="TXT";
            }
        }else if(tr.token.starts_with("[") && tr.token.ends_with("]")){
            // O nome pode se repetir em posicoes diferentes da grade sem
            // gerar avisos. So eh ambiguo quando existem dois ARQUIVOS com o
            // mesmo nome, evitando escolher uma versao errada por adivinhacao.
            const auto matches=matchesAudioName(tr.token.substr(1,tr.token.size()-2));
            if(matches.empty()){
                tr.status="NAO_ENCONTRADO";
                tr.details="ITEM NAO ENCONTRADO - artista/titulo: "+tr.token;
            }else if(matches.size()>1){
                tr.status="AMBIGUO";
                tr.details="Nome igual em arquivos diferentes; escolha um arquivo no Acervo ou diferencie os titulos.";
            }else{
                tr.status="RESOLVIDO";tr.recordId=matches.front()->id;
                tr.code=matches.front()->code;tr.filename=matches.front()->filename;
                tr.path=matches.front()->path;
            }
        }else if((block.source=="GRADE" || block.source=="MAPA") &&
                 registry && hora_certa::isCommand(code,*registry)){
            tr.status="COMANDO_HORA_CERTA";
            tr.code=code;
            tr.filename=code=="HORA_CERTA"?"HORA CERTA (SORTEIO DE VOZ)":"HORA CERTA - "+code;
            tr.details="Hora real obtida na execucao, sem sortear MP3 na carga TXT.";
        }else if(code=="PAUSA" &&
                 (block.source=="GRADE" || block.source=="MAPA")){
            tr.status="COMANDO_PAUSA";
            tr.details="Pausa manual no ponto programado.";
        }else if(configured && configured->category=="COMERCIAL"){
            tr.status="COMANDO_PENDENTE";
            tr.details="Use o codigo individual cadastrado do comercial no MAPA.";
        } else if(configured || retiredVinheta || legacyVht || (!registry && (code=="MUSIC" || code=="VHT"))) {
            const std::string category=configured?configured->category:
                                       (code=="MUSIC"?"MUSICA":"VINHETA");
            const auto& key=selectionKey;
            const auto* pinned=previous;
            if(pinned){
                const auto* record=pinnedRecord;
                // O journal conserva o ID historico. O destino atual e resolvido
                // sem escolher outro audio, inclusive quando houve novo cadastro.
                if((block.source=="GRADE" || block.source=="MAPA") && registry &&
                   configured && category=="VINHETA" && record && !registry->byId(record->folderId)) {
                    const auto* relocated=catalog.relocatedVinheta(*record,*registry);
                    if(relocated && relocated->folderId==configured->id)record=relocated;
                }
                const bool normal=!legacyVht && !retiredVinheta && record && record->category==category &&
                    (!configured || record->folderId==configured->id) &&
                    (!registry || registry->byId(record->folderId)) && eligible(*record);
                const bool recovered=block.source=="GRADE" && registeredVinheta(record) &&
                    (retiredVinheta || legacyVht || (configured &&
                    (category=="VINHETA" || category=="GERAL")));
                if(!normal && !recovered) {
                    tr.status="FIXADO_AUSENTE";
                    tr.details="Sorteio anterior indisponivel. Nao sortear outro automaticamente.";
                } else {
                    tr.status="RESOLVIDO";
                    tr.recordId=record->id;tr.code=record->code;
                    tr.filename=record->filename;tr.path=record->path;
                    if(!normal)tr.details="Vinheta fixada recuperada pelo ID original; novo vinculo cadastral.";
                    used.insert(record->id);
                }
            } else {
                std::vector<const Record*> local;
                const std::vector<const Record*>* candidatesPtr=nullptr;
                const bool allowLegacyPrefix=block.source=="GRADE" && registry &&
                    (legacyVht || (configured && category=="VINHETA"));
                const std::string poolKey=(configured?("FOLDER:"+configured->id):category)+
                    (allowLegacyPrefix?":LEGACY_VINHETA:"+code:"")+validitySuffix;
                if(poolCache){
                    const auto it=poolCache->find(poolKey);
                    if(it!=poolCache->end()) candidatesPtr=&it->second;
                }
                if(!candidatesPtr){
                    local=configured?catalog.byFolder(configured->id):
                        (legacyVht?std::vector<const Record*>{}:catalog.byCategory(category));
                    // So quando nao existe NENHUM vinculo atual da pasta antiga.
                    // Se houver arquivos indisponiveis nela, nao mascarar a falha.
                    if(local.empty() && allowLegacyPrefix){
                        for(const auto* r:catalog.byCategory("VINHETA")){
                            if(r->manualCode || r->code.size()!=code.size()+6 ||
                               !r->code.starts_with(code) || !std::all_of(r->code.begin()+code.size(),
                               r->code.end(),[](char ch){return ch>='0'&&ch<='9';}) ||
                               !registeredVinheta(r))continue;
                            local.push_back(r);
                        }
                    }
                    local.erase(std::remove_if(local.begin(),local.end(),
                        [&](const Record* r){return !eligible(*r);}),local.end());
                    std::sort(local.begin(),local.end(),[](const Record* a,const Record* b){
                        if(a->code!=b->code)return a->code<b->code;
                        return a->id<b->id;
                    });
                    if(poolCache) candidatesPtr=&poolCache->emplace(poolKey,std::move(local)).first->second;
                    else candidatesPtr=&local;
                }
                const auto& candidates=*candidatesPtr;
                if(candidates.empty()){
                    tr.status="NAO_ENCONTRADO";
                    tr.details="Nenhum audio na pasta cadastrada para codigo "+code;
                } else {
                    const auto start=static_cast<std::size_t>(hash64(key)%candidates.size());
                    const Record* chosen=candidates[start];
                    for(std::size_t off=0;off<candidates.size();++off) {
                        auto* candidate=candidates[(start+off)%candidates.size()];
                        if(!used.count(candidate->id)){chosen=candidate;break;}
                    }
                    if(smartDraw && block.source=="GRADE" && category=="MUSICA")
                        chosen=smartDraw->choose(candidates,start,used);
                    journal.pin(key,chosen->id);
                    tr.status="RESOLVIDO";
                    tr.recordId=chosen->id;tr.code=chosen->code;
                    tr.filename=chosen->filename;tr.path=chosen->path;
                    used.insert(chosen->id);
                }
            }
        } else if((code.size()==4 && code[0]=='C' &&
                  std::all_of(code.begin()+1,code.end(),[](char c){return c>='0'&&c<='9';})) ||
                  (block.source=="MAPA" && commercialCode)) {
            // Cnnn e grupo comercial, nao um arquivo unico. A pasta COMERCIAIS
            // cadastrada manualmente e a unica fonte autorizada para o MAPA.
            if(block.source!="MAPA"){
                tr.status="FONTE_INCOMPATIVEL";
                tr.details="Comercial permitido somente no MAPA.";
            } else {
                std::vector<const Record*> candidates;
                const auto commercialKey="COMERCIAL:"+code+validitySuffix;
                const auto cached=poolCache?poolCache->find(commercialKey):PoolCache::iterator{};
                if(poolCache && cached!=poolCache->end())candidates=cached->second;
                else for(const auto* r:byCode(code)){
                    const auto* owner=registry?registry->byId(r->folderId):nullptr;
                    if(r->category=="COMERCIAL" && eligible(*r) &&
                       (!registry || (owner&&owner->category=="COMERCIAL")))
                        candidates.push_back(r);
                }
                std::sort(candidates.begin(),candidates.end(),[](const Record* a,const Record* b){
                    if(a->filename!=b->filename)return a->filename<b->filename;
                    return a->id<b->id;
                });
                if(poolCache && cached==poolCache->end())poolCache->emplace(commercialKey,candidates);
                const auto key=SelectionJournal::key(block.id,i,tr.token);
                const auto* chosenId=journal.find(key);
                if(chosenId){
                    // Se o audio fixado sumiu, NUNCA substituir silenciosamente.
                    const auto it=std::find_if(candidates.begin(),candidates.end(),
                        [&](const Record* r){return r->id==*chosenId;});
                    if(it==candidates.end()){
                        tr.status="FIXADO_AUSENTE";
                        tr.details="Comercial fixado do grupo "+code+" indisponivel; confirme o cadastro.";
                    } else {
                        const auto* r=*it;
                        tr.status="RESOLVIDO";tr.recordId=r->id;tr.code=r->code;
                        tr.filename=r->filename;tr.path=r->path;
                        tr.details="Rodizio "+code+" ("+std::to_string(candidates.size())+" audios).";
                    }
                } else if(candidates.empty()){
                    tr.status="NAO_ENCONTRADO";
                    tr.details="ITEM NAO ENCONTRADO: "+code+" na pasta COMERCIAIS cadastrada.";
                } else if(const auto* id=journal.selectCommercial(key,code,candidates)){
                    const auto it=std::find_if(candidates.begin(),candidates.end(),
                        [&](const Record* r){return r->id==*id;});
                    if(it!=candidates.end()){
                        const auto* r=*it;
                        tr.status="RESOLVIDO";tr.recordId=r->id;tr.code=r->code;
                        tr.filename=r->filename;tr.path=r->path;
                        tr.details="Rodizio "+code+" ("+std::to_string(candidates.size())+" audios).";
                    } else {tr.status="NAO_ENCONTRADO";}
                } else {tr.status="NAO_ENCONTRADO";}
            }
        } else if(code.starts_with("PC") && code.size()==8) {
            tr.status="CADASTRO_PENDENTE";
            tr.details="Codigo provisório; comercial nao vinculado ao MAPA C000-C999.";
        } else if(code.starts_with("+") || code=="PAUSA" || code=="TXT" || code=="TRILHA") {
            tr.status="COMANDO_PENDENTE";
            tr.details="Comando preservado. Execucao ainda nao implementada.";
        } else {
            const auto matches=byCode(code);
            std::vector<const Record*> present;
            for(const auto* record:matches)if(eligible(*record) &&
                (block.source!="GRADE"||record->category!="COMERCIAL") &&
                (!registry || (!record->folderId.empty() && registry->byId(record->folderId))))present.push_back(record);
            if(present.empty() && (block.source=="GRADE" || block.source=="MAPA") &&
               registry && matches.size()==1){
                if(const auto* relocated=catalog.relocatedVinheta(*matches.front(),*registry);relocated&&eligible(*relocated))
                    present.push_back(relocated);
            }
            if(matches.empty() && (block.source=="GRADE"||block.source=="MAPA")){
                // Nome de audio com uma unica palavra (ex.: "Abertura").
                // Codigos cadastrais sao resolvidos primeiro; o nome so e
                // aceito quando identifica EXATAMENTE um arquivo disponivel.
                const auto byName=matchesAudioName(tr.token);
                if(byName.size()==1){
                    const auto* record=byName.front();
                    tr.status="RESOLVIDO";tr.recordId=record->id;
                    tr.code=record->code;tr.filename=record->filename;tr.path=record->path;
                }else if(byName.size()>1){
                    tr.status="AMBIGUO";
                    tr.details="Nome igual em arquivos diferentes; diferencie os nomes ou escolha no Acervo.";
                }else{
                    tr.status="NAO_ENCONTRADO";
                    tr.details="ITEM NAO ENCONTRADO - nome ou codigo nao cadastrado.";
                }
            } else if(matches.empty()) {
                tr.status="NAO_ENCONTRADO";
                tr.details="ITEM NAO ENCONTRADO - codigo nao cadastrado.";
            } else if(present.empty()){
                tr.status="NAO_ENCONTRADO";
                tr.details="ITEM NAO ENCONTRADO - arquivo indisponivel.";
            } else {
                const Record* record=(matches.size()>1 || previous)
                    ?journal.selectGroup(selectionKey,code,present):present.front();
                if(!record){
                    tr.status="FIXADO_AUSENTE";
                    tr.details="Audio fixado do grupo indisponivel; revisar ocorrencia.";
                } else if(record->category=="COMERCIAL" && block.source!="MAPA") {
                    tr.status="FONTE_INCOMPATIVEL";
                    tr.details="Comercial registrado fora do MAPA; revisar antes de importar.";
                } else {
                    tr.status="RESOLVIDO";
                    tr.recordId=record->id;tr.code=record->code;
                    tr.filename=record->filename;tr.path=record->path;
                }
            }
        }
        if(smartDraw){if(tr.ok())smartDraw->observeResolved(catalog,tr.recordId);else smartDraw->observe(nullptr);}
        if(tr.ok())++result.resolved;
        else ++result.pending;
        result.tokens.push_back(std::move(tr));
    }
    return result;
}
} // namespace catarina::catalog
