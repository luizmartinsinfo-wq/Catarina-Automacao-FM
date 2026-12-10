#include "mixstore.hpp"
#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <iostream>
using namespace catarina::mix;
#define CHECK(x) do {if(!(x)){std::cerr<<"FALHA linha "<<__LINE__<<": "<<#x<<"\n";return 1;}}while(false)
int main(int argc,char** argv){
    QCoreApplication app(argc,argv);
    QTemporaryDir dir;CHECK(dir.isValid());
    const auto path=dir.filePath("mix.json");
    MixStore::State state;
    state.globals.music=Profile{Style::Crossfade,5000,0,1500,1500};
    state.overrides.insert("locucao",Profile{Style::Crossfade,2500,0,1200,1200});
    QString error;
    CHECK(MixStore::save(path,state,error)); // gravado como schema2, opt-in explicito
    MixStore::State read;CHECK(MixStore::load(path,read,error));
    CHECK(read.globals.music.style==Style::Crossfade);
    CHECK(read.globals.music.fadeInMs==1500);
    CHECK(read.overrides.value("locucao").style==Style::Crossfade);
    CHECK(read.globals.horaCerta.overlapMs==2000);
    CHECK(read.globals.locucao.overlapMs==1800);
    QFile stored(path);CHECK(stored.open(QIODevice::ReadOnly));
    auto json=stored.readAll();stored.close();
    CHECK(json.contains("\"schema\": 2"));
    CHECK(json.contains("\"horaCerta\""));
    CHECK(json.contains("\"locucao\""));
    const auto schema2Original=json;
    auto oldRoot=QJsonDocument::fromJson(schema2Original).object();
    auto oldProfiles=oldRoot.value("profiles").toObject();
    oldProfiles.remove("locucao");oldProfiles.remove("horaCerta");
    oldRoot.insert("profiles",oldProfiles);
    const auto oldJson=QJsonDocument(oldRoot).toJson();
    const auto oldPath=dir.filePath("old_R21Z18A.json");
    QFile oldFile(oldPath);CHECK(oldFile.open(QIODevice::WriteOnly));
    CHECK(oldFile.write(oldJson)==oldJson.size());oldFile.close();
    MixStore::State migrated;
    CHECK(MixStore::load(oldPath,migrated,error));
    CHECK(migrated.globals.locucao.overlapMs==1800);
    CHECK(migrated.globals.horaCerta.overlapMs==2000);
    QFile originalCheck(oldPath);CHECK(originalCheck.open(QIODevice::ReadOnly));
    CHECK(originalCheck.readAll()==oldJson); // nao regrava dados do operador
    // Fonte antiga: mode=1 podia ser heranca automatica sem opt-in do locutor.
    CHECK(json.replace("\"schema\": 2","\"schema\": 1").contains("\"schema\": 1"));
    QFile legacy(path);CHECK(legacy.open(QIODevice::WriteOnly|QIODevice::Truncate));
    CHECK(legacy.write(json)==json.size());legacy.close();
    CHECK(MixStore::load(path,read,error));
    CHECK(read.globals.music.style==Style::DryOverlap);
    CHECK(read.globals.music.fadeInMs==0&&read.globals.music.fadeOutMs==0);
    CHECK(read.globals.music.overlapMs==5000);
    CHECK(read.overrides.value("locucao").style==Style::DryOverlap);
    CHECK(read.overrides.value("locucao").fadeOutMs==0);
    QFile verify(path);CHECK(verify.open(QIODevice::ReadOnly));
    CHECK(verify.readAll()==json); // nao modifica arquivo herdado ao ler
    std::cout<<"R12: schema1 sem fades automaticos; schema2 opt-in preservado OK\n";
    return 0;
}
