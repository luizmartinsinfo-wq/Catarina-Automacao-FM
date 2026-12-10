#include "mixstore.hpp"
#include <QCoreApplication>
#include <QFile>
#include <QTemporaryDir>
#include <iostream>
#include <stdexcept>
void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
int main(int argc,char** argv){
    QCoreApplication app(argc,argv);
    try{
        QTemporaryDir dir;check(dir.isValid(),"temporary dir");
        const QString file=dir.filePath("mix.json");
        MixStore::State s;QString error;
        check(MixStore::load(file,s,error),"absent default loaded");
        check(s.globals.music.overlapMs==5000,"default 5 seconds");
        s.globals.vinheta.style=catarina::mix::Style::Bridge;
        s.globals.vinheta.overlapMs=10000;
        s.globals.vinheta.duckDb=9;
        s.globals.commercial.style=catarina::mix::Style::Crossfade;
        s.globals.commercial.overlapMs=3000;
        catarina::mix::Profile custom{catarina::mix::Style::Crossfade,4500,0,2000,2000};
        s.overrides.insert("audio-001",custom);
        check(MixStore::save(file,s,error),"save globals and override");
        MixStore::State loaded;check(MixStore::load(file,loaded,error),"reload");
        check(loaded.globals.vinheta.style==catarina::mix::Style::Bridge,"bridge persisted");
        check(loaded.globals.vinheta.overlapMs==10000,"vinheta 10 seconds");
        check(loaded.globals.commercial.overlapMs==3000,"commercials adjustable");
        check(MixStore::effective(loaded,"audio-001",catarina::ItemType::Music).overlapMs==4500,"per ID override");
        check(MixStore::effective(loaded,"other-id",catarina::ItemType::Music).overlapMs==5000,"global fallback");
        check(MixStore::effective(loaded,"audio-001",catarina::ItemType::Vinheta).overlapMs==4500,"ID independent of category");
        loaded.overrides.remove("audio-001");
        check(MixStore::save(file,loaded,error),"remove override");
        check(MixStore::load(file,loaded,error),"reload removal");
        check(!loaded.overrides.contains("audio-001"),"override removed");
        loaded.globals.music.overlapMs=-1;
        check(!MixStore::save(file,loaded,error),"reject invalid before touching disk");
        check(MixStore::load(file,loaded,error),"valid original kept");
        check(loaded.globals.music.overlapMs==5000,"original data preserved");
        QFile corrupt(file);check(corrupt.open(QIODevice::WriteOnly|QIODevice::Truncate),"corrupt fixture");
        check(corrupt.write("{BAD")>0,"write corrupt fixture");corrupt.close();
        check(!MixStore::load(file,loaded,error),"corruption recognized");
        check(!loaded.overrides.contains("audio-001"),"failed load no fabricated override");
        QFile checkFile(file);check(checkFile.open(QIODevice::ReadOnly),"verify original");
        check(checkFile.readAll()=="{BAD","corrupted file unmodified");
        std::cout<<"MixStore V0.12: 21 validations passed\n";return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<"\n";return 1;}
}
