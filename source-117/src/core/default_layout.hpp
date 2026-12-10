#pragma once
#include "audio_catalog.hpp"
#include <array>
#include <filesystem>
#include <string>
#include <string_view>
namespace catarina::defaults {
struct Folder {const char* name; const char* code; const char* category;};
inline constexpr std::array<Folder,15> audioFolders={{
 {"MÚSICAS","MUSIC","MUSICA"},{"COMERCIAIS","COMERCIAIS","COMERCIAL"},
 {"HORA CERTA","HC","HORA_CERTA"},{"CHAMADAS","CHAMADAS","CHAMADA"},
 {"SPOTS","SPOTS","SPOT"},{"LOCUÇÕES","LOCUCOES","LOCUCAO"},
 {"NOTÍCIAS","NOTICIAS","LOCUCAO"},{"VINHETAS","V","VINHETA"},
 {"VINHETAS GERAIS","VHT","VINHETA"},{"VINHETAS CANTADAS","VHTCANTADA","VINHETA"},
 {"VINHETAS PROGRAMAS","VPROG","VINHETA"},{"PROGRAMAS","PROGRAMAS","LOCUCAO"},
 {"TRILHAS","TRILHAS","TRILHA"},{"TRILHAS GERAIS","TRILHAGER","TRILHA"},
 {"TRILHAS PROGRAMAS","TRILHAPROG","TRILHA"}
}};
inline constexpr std::array<const char*,7> otherFolders={"GRADES","MAPAS","LEITURAS","TTS","RDS","BACKUP","LOGS"};
inline std::filesystem::path fromUtf8(const char* name) {return std::filesystem::u8path(name);}
inline bool createDirectories(const std::filesystem::path& root){
    bool ok=true;std::error_code ec;
    for(const auto& f:audioFolders){ec.clear();std::filesystem::create_directories(root/fromUtf8(f.name),ec);if(ec)ok=false;}
    for(const auto* name:otherFolders){ec.clear();std::filesystem::create_directories(root/fromUtf8(name),ec);if(ec)ok=false;}
    ec.clear();std::filesystem::create_directories(root/"CACHE",ec);return ok&&!ec;
}
inline bool seedRegistry(const std::filesystem::path& root,catalog::FolderRegistry& registry,
                         const catalog::Catalog& catalog){
    bool changed=false;
    for(const auto& f:audioFolders){
        if(registry.byCode(f.code)||!catalog.byCode(f.code).empty())continue;
        const auto path=root/fromUtf8(f.name);
        std::error_code ec;bool already=false;
        for(const auto& entry:registry.folders()){
            ec.clear();if(std::filesystem::equivalent(path,std::filesystem::u8path(entry.path),ec)&&!ec){already=true;break;}
        }
        if(already)continue;
        std::string error;if(registry.add(f.code,f.category,path,error))changed=true;
    }
    return changed;
}
} // namespace catarina::defaults
