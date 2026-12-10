#pragma once
#include <filesystem>
#include <string>
#include <vector>

namespace catarina::catalog {
struct FolderEntry {
    std::string id;
    std::string code;     // Codigo exato usado no TXT (ex: MUSIC, VHT, V, JG)
    std::string category; // Tipo escolhido pelo operador; nao inferido do nome da pasta
    std::string path;     // Caminho da pasta escolhido pelo operador
};

class FolderRegistry final {
public:
    bool load(const std::filesystem::path& file,std::string& error);
    bool save(const std::filesystem::path& file,std::string& error) const;
    bool add(std::string code,std::string category,const std::filesystem::path& path,std::string& error);
    bool remove(const std::string& id,std::string& error);
    bool changePath(const std::string& id,const std::filesystem::path& path,std::string& error);
    bool changePrefix(const std::string& id,std::string code,std::string& error);
    const FolderEntry* byId(const std::string& id) const;
    const FolderEntry* byCode(const std::string& code) const;
    const std::vector<FolderEntry>& folders() const noexcept { return folders_; }
    static bool validPrefix(const std::string& code);
private:
    std::vector<FolderEntry> folders_;
};
}
