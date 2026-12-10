#include "registered_folders.hpp"
#include "audio_catalog.hpp"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <iomanip>
#include <random>
#include <sstream>
#include <set>
#include <system_error>
#ifdef _WIN32
# include <windows.h>
#endif
namespace catarina::catalog {
namespace {
namespace fs=std::filesystem;
std::string utf8(const fs::path& p){const auto u=p.u8string();return {reinterpret_cast<const char*>(u.data()),u.size()};}
fs::path pathOf(const std::string& u){return fs::path(std::u8string(reinterpret_cast<const char8_t*>(u.data()),u.size()));}
std::string clean(std::string s){auto a=s.find_first_not_of(" \t\r\n");if(a==std::string::npos)return {};s=s.substr(a,s.find_last_not_of(" \t\r\n")-a+1);for(auto& c:s)c=static_cast<char>(std::toupper(static_cast<unsigned char>(c)));return s;}
bool safe(const std::string& s){return s.size()<32768&&s.find_first_of("\r\n\0",0,3)==std::string::npos;}
std::string newId(){static std::mt19937_64 r(std::random_device{}());std::ostringstream o;o<<"FP"<<std::hex<<std::setfill('0')<<std::setw(16)<<r();return o.str();}
bool normalizePath(const fs::path& p,std::string& out,std::string& error){std::error_code ec;const auto canon=fs::canonical(p,ec);if(ec||!fs::is_directory(canon,ec)){error="Pasta nao encontrada / sem acesso";return false;}out=utf8(canon);return true;}
bool atomicSave(const fs::path& target,const std::vector<FolderEntry>& folders,std::string& error){
 std::error_code ec;if(!target.parent_path().empty())fs::create_directories(target.parent_path(),ec);
 if(ec){error="Pasta de dados indisponivel";return false;}
 const auto tmp=pathOf(utf8(target)+".tmp."+newId());
 {std::ofstream f(tmp,std::ios::binary|std::ios::trunc);if(!f){error="Falha ao criar arquivo temporario";return false;}
 f<<"CATARINA_PASTAS_MANUAIS_V1\n";
 for(const auto& x:folders)f<<"F "<<std::quoted(x.id)<<' '<<std::quoted(x.code)<<' '<<std::quoted(x.category)<<' '<<std::quoted(x.path)<<'\n';
 f.flush();if(!f){f.close();fs::remove(tmp,ec);error="Falha ao salvar pastas";return false;}}
#ifdef _WIN32
 if(!MoveFileExW(tmp.c_str(),target.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){error="Falha ao substituir cadastro de pastas no Windows";fs::remove(tmp,ec);return false;}
#else
 fs::rename(tmp,target,ec);if(ec){error="Falha ao gravar pastas: "+ec.message();fs::remove(tmp,ec);return false;}
#endif
 return true;
}
}
bool FolderRegistry::validPrefix(const std::string& s){
 if(s.empty()||s.size()>10)return false;
 const auto first=s.front();
 if(!((first>='A'&&first<='Z')||(first>='0'&&first<='9')))return false;
 for(const unsigned char c:s)if(!((c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'))return false;
 if(s.back()=='_' || s.find("__")!=std::string::npos)return false;
 // C000-C999 pertence ao MAPA, nunca pode virar codigo de pasta.
 if(s.size()==4&&s.front()=='C'&&std::all_of(s.begin()+1,s.end(),[](char c){return c>='0'&&c<='9';}))return false;
 if(s=="PAUSA"||s=="TXT"||s=="TRILHA"||s=="GRADE"||s=="MAPA")return false;
 return true;
}
const FolderEntry* FolderRegistry::byId(const std::string& id) const {auto it=std::find_if(folders_.begin(),folders_.end(),[&](const auto& f){return f.id==id;});return it==folders_.end()?nullptr:&*it;}
const FolderEntry* FolderRegistry::byCode(const std::string& c) const {const auto code=clean(c);auto it=std::find_if(folders_.begin(),folders_.end(),[&](const auto& f){return f.code==code;});return it==folders_.end()?nullptr:&*it;}
bool FolderRegistry::add(std::string code,std::string category,const fs::path& path,std::string& error){
 error.clear();code=clean(code);category=clean(category);
 if(!validPrefix(code)){error="Codigo de pasta invalido (letras/numeros, ate 10 caracteres)";return false;}
 if(std::find(Catalog::categories().begin(),Catalog::categories().end(),category)==Catalog::categories().end()||category=="OUTRO"){error="Escolha o tipo de pasta";return false;}
 if(category=="COMERCIAL" && code!="COMERCIAIS"){error="Para comerciais utilize codigo da pasta COMERCIAIS; cada audio usa C000-C999";return false;}
 if(category!="COMERCIAL" && code=="COMERCIAIS"){error="COMERCIAIS reservado ao MAPA";return false;}
 if(byCode(code)){error="Codigo de pasta ja cadastrado";return false;}
 std::string folderPath;if(!normalizePath(path,folderPath,error))return false;
 for(const auto& f:folders_)if(f.path==folderPath){error="Esta pasta ja foi cadastrada. Edite o codigo da pasta existente.";return false;}
 if(folders_.size()>=2000){error="Limite de 2000 pastas";return false;}
 FolderEntry f;do{f.id=newId();}while(byId(f.id));f.code=code;f.category=category;f.path=folderPath;folders_.push_back(std::move(f));return true;
}
bool FolderRegistry::changePrefix(const std::string& id,std::string code,std::string& error){
 code=clean(code);auto* f=const_cast<FolderEntry*>(byId(id));if(!f){error="Pasta nao cadastrada";return false;}
 if(!validPrefix(code)){error="Codigo de pasta invalido";return false;}
 if(f->category=="COMERCIAL" && code!="COMERCIAIS"){error="Codigo da pasta de comerciais permanece COMERCIAIS";return false;}
 if(f->category!="COMERCIAL" && code=="COMERCIAIS"){error="Codigo reservado ao MAPA";return false;}
 const auto* occupied=byCode(code);if(occupied&&occupied->id!=id){error="Codigo de pasta ja utilizado";return false;}
 f->code=code;return true;
}
bool FolderRegistry::remove(const std::string& id,std::string& error){const auto old=folders_.size();std::erase_if(folders_,[&](const auto& f){return f.id==id;});if(old==folders_.size()){error="Pasta nao cadastrada";return false;}return true;}
bool FolderRegistry::changePath(const std::string& id,const fs::path& path,std::string& error){
 auto* f=const_cast<FolderEntry*>(byId(id));if(!f){error="Pasta nao cadastrada";return false;}
 std::string newPath;if(!normalizePath(path,newPath,error))return false;
 for(const auto& e:folders_)if(e.id!=id&&e.path==newPath){error="Destino ja cadastrado em outra pasta";return false;}
 f->path=newPath;return true;
}
bool FolderRegistry::load(const fs::path& file,std::string& error){
 error.clear();std::error_code ec;if(!fs::exists(file,ec))return !ec;
 if(ec||fs::file_size(file,ec)>2*1024*1024||ec){error="Cadastro de pastas indisponivel";return false;}
 std::ifstream in(file,std::ios::binary);std::string header;if(!std::getline(in,header)||header!="CATARINA_PASTAS_MANUAIS_V1"){error="Formato do cadastro de pastas invalido; original preservado";return false;}
 FolderRegistry staged;std::string line;int n=1;std::set<std::string> ids,paths,codes;
 while(std::getline(in,line)){++n;if(line.empty())continue;FolderEntry f;std::istringstream ss(line);std::string tag,extra;
 if(!(ss>>tag>>std::quoted(f.id)>>std::quoted(f.code)>>std::quoted(f.category)>>std::quoted(f.path))||(ss>>extra)||tag!="F"||f.id.empty()||!safe(f.id)||!safe(f.code)||!safe(f.category)||!safe(f.path)||!validPrefix(f.code)||
 std::find(Catalog::categories().begin(),Catalog::categories().end(),f.category)==Catalog::categories().end()||f.category=="OUTRO"||
 (f.category=="COMERCIAL"&&f.code!="COMERCIAIS")||(f.category!="COMERCIAL"&&f.code=="COMERCIAIS")||!ids.insert(f.id).second||!codes.insert(f.code).second||!paths.insert(f.path).second){error="Cadastro de pastas invalido na linha "+std::to_string(n)+"; original preservado";return false;}
 staged.folders_.push_back(std::move(f));if(staged.folders_.size()>2000){error="Cadastro de pastas grande demais";return false;}}
 if(!in.eof()){error="Falha ao ler cadastro de pastas";return false;}folders_=std::move(staged.folders_);return true;
}
bool FolderRegistry::save(const fs::path& file,std::string& error) const {error.clear();return atomicSave(file,folders_,error);}
}
