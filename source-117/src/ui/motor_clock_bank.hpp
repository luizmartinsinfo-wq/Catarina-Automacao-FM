#pragma once
#include "hora_certa.hpp"
#include "audio_catalog.hpp"
#include "markerstore.hpp"
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QSet>
#include <memory>
namespace catarina::motor_clock {
struct Bank {
    catalog::FolderRegistry registry;
    hora_certa::BankIndexes indexes;
    QHash<QString,AudioMarkers> markers;
};
inline QString pathString(const std::filesystem::path& path){
#ifdef _WIN32
    return QString::fromStdWString(path.wstring());
#else
    const auto bytes=path.u8string();
    return QString::fromUtf8(reinterpret_cast<const char*>(bytes.data()),qsizetype(bytes.size()));
#endif
}
inline QString markerKey(const QString& path){return QDir::cleanPath(path).toCaseFolded();}
inline std::shared_ptr<Bank> load(const QString& registryPath,const QString& catalogPath,const QString& markerPath){
    try{
        auto bank=std::make_shared<Bank>();
        std::string why;
        if(!bank->registry.load(std::filesystem::u8path(registryPath.toStdString()),why))return {};
        bank->indexes=hora_certa::indexBanks(bank->registry);
        MarkerStore::Records saved;QString error;
        catalog::Catalog catalog;
        if(!MarkerStore::load(markerPath,saved,error))return {};
        if(catalog.load(std::filesystem::u8path(catalogPath.toStdString()),why)){
            QSet<QString> seen,ambiguous;
            for(const auto& record:catalog.records()){
                const auto key=markerKey(QString::fromStdString(record.path));
                if(seen.contains(key)){ambiguous.insert(key);bank->markers.remove(key);continue;}
                seen.insert(key);
                const auto id=QString::fromStdString(record.id);
                if(saved.contains(id))bank->markers.insert(key,saved.value(id));
            }
            for(const auto& key:ambiguous)bank->markers.remove(key);
        }else if(!saved.isEmpty())return {};
        return bank;
    }catch(...){return {};}
}
}
