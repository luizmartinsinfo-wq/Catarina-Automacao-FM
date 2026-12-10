#pragma once
#include "audio_catalog.hpp"
#include "registered_folders.hpp"
#include "catalog_snapshot.hpp"
#include <memory>
#include <exception>
#include <chrono>
#include <atomic>
namespace catarina::catalog {
struct PreparedScan {
    CatalogSnapshot base;
    Catalog catalog;
    ScanResult result;
    std::string error;
};
// No Qt widgets, no live catalog writes. The caller commits only if both files
// still match the exact bytes from which the scan was prepared.
inline std::shared_ptr<PreparedScan> prepareFolderScan(const std::filesystem::path& catalogFile,
    const std::filesystem::path& foldersFile,const std::string& id,bool transfer,bool onlyStableNew=false){
    auto out=std::make_shared<PreparedScan>();
    try {
        out->base=CatalogSnapshot::read(catalogFile,foldersFile);
        FolderRegistry registry;
        if(!out->base.valid()){out->error="Cadastro indisponivel para leitura segura.";return out;}
        if(!out->catalog.load(catalogFile,out->error)||!registry.load(foldersFile,out->error)){
            if(out->error.empty())out->error="Falha ao ler o cadastro.";
            return out;
        }
        const auto* folder=registry.byId(id);
        if(!folder){out->error="Pasta nao cadastrada.";return out;}
        if(!out->base.unchanged(catalogFile,foldersFile)){out->error="Cadastro alterado durante leitura. Tente novamente.";return out;}
        out->result=out->catalog.scanRegistered(*folder,&registry,transfer,onlyStableNew);
    }catch(const std::exception& e){out->error=e.what();}
    catch(...){out->error="Falha inesperada durante a leitura da pasta.";}
    return out;
}
// Stage code changes and serialize the new file off the GUI thread.
// The live catalog is never written by the worker, even after cancellation.
struct PreparedCodeEdit {
    CatalogSnapshot base;
    Catalog catalog;
    std::filesystem::path stagedFile;
    std::string error;
    ~PreparedCodeEdit(){if(!stagedFile.empty()){std::error_code ec;std::filesystem::remove(stagedFile,ec);}}
};
inline std::shared_ptr<PreparedCodeEdit> prepareCodeEdit(const std::filesystem::path& c,
    const std::filesystem::path& f,const std::vector<std::string>& ids,const std::string& code){
    auto out=std::make_shared<PreparedCodeEdit>();
    try{
        out->base=CatalogSnapshot::read(c,f);FolderRegistry registry;
        if(!out->base.valid()||!out->catalog.load(c,out->error)||!registry.load(f,out->error)||
           !out->base.unchanged(c,f)){
            if(out->error.empty())out->error="Cadastro alterado ou indisponivel; tente novamente.";
            return out;
        }
        if(registry.byCode(code)){out->error="Codigo reservado a uma pasta.";return out;}
        for(const auto& id:ids)if(!out->catalog.changeCode(id,code,out->error))return out;
        static std::atomic_uint64_t serial{0};
        out->stagedFile=c;out->stagedFile += ".code-stage."+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+"."+std::to_string(++serial);
        out->catalog.save(out->stagedFile,out->error);
    }catch(const std::exception& e){out->error=e.what();}catch(...){out->error="Falha ao preparar codigos.";}
    return out;
}
inline bool commitCodeEdit(PreparedCodeEdit& edit,const std::filesystem::path& c,const std::filesystem::path& f,std::string& error){
    if(!edit.error.empty()){error=edit.error;return false;}
    if(edit.stagedFile.empty()||!edit.base.unchanged(c,f)){error="Cadastro modificado durante a preparacao. Nenhuma alteracao aplicada; tente novamente.";return false;}
    return Catalog::publishPrepared(edit.stagedFile,c,error);
}
}
