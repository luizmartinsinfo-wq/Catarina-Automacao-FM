#pragma once
#include <filesystem>
#include <fstream>
#include <string>
#include <iterator>

// Guard for optimistic background catalog scans. No writes occur on worker.
// Compare exact bytes, including missing vs empty, before committing on UI thread.
namespace catarina::catalog {
struct FileSnapshot {
    bool valid=false, exists=false;
    std::string bytes;
    static FileSnapshot read(const std::filesystem::path& path) {
        FileSnapshot out;
        std::error_code ec;
        out.exists=std::filesystem::exists(path,ec);
        if(ec)return out;
        if(!out.exists){out.valid=true;return out;}
        const auto size=std::filesystem::file_size(path,ec);
        if(ec||size>64ULL*1024*1024)return out;
        std::ifstream f(path,std::ios::binary);
        if(!f)return out;
        out.bytes.resize(static_cast<std::size_t>(size));
        if(size && !f.read(out.bytes.data(),static_cast<std::streamsize>(size)))return out;
        if(f.peek()!=std::char_traits<char>::eof()||f.bad())return out;
        out.valid=true;return out;
    }
    bool matches(const FileSnapshot& other) const {
        return valid&&other.valid&&exists==other.exists&&bytes==other.bytes;
    }
    bool unchanged(const std::filesystem::path& path) const {return matches(read(path));}
};
struct CatalogSnapshot {
    FileSnapshot catalog, folders, validity;
    static std::filesystem::path validityPath(std::filesystem::path c){c += ".vigencias";return c;}
    static CatalogSnapshot read(const std::filesystem::path& c,const std::filesystem::path& f){
        return {FileSnapshot::read(c),FileSnapshot::read(f),FileSnapshot::read(validityPath(c))};
    }
    bool valid()const{return catalog.valid&&folders.valid&&validity.valid;}
    bool unchanged(const std::filesystem::path& c,const std::filesystem::path& f)const{
        return catalog.unchanged(c)&&folders.unchanged(f)&&validity.unchanged(validityPath(c));
    }
};
}
