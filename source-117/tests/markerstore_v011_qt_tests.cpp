#include "markerstore.hpp"
#include <QCoreApplication>
#include <QFile>
#include <QTemporaryDir>
#include <iostream>
#include <stdexcept>

void check(bool ok,const char* reason){if(!ok)throw std::runtime_error(reason);}
int main(int argc,char** argv){
    QCoreApplication app(argc,argv);
    try {
        QTemporaryDir dir;check(dir.isValid(),"temp directory");
        const auto file=dir.filePath("marcadores.json");
        MarkerStore::Records records;
        QString error;
        check(MarkerStore::load(file,records,error),"missing file is empty");
        check(records.isEmpty(),"fresh store should be empty");
        catarina::AudioMarkers first;
        first.recordId="aud-01";first.usefulStartMs=1250;
        first.usefulEndMs=180000;first.mixPointMs=174000;
        first.mixInDurationMs=2000;first.introEndMs=30000;
        check(MarkerStore::update(file,first,error),"initial write");
        catarina::AudioMarkers second;
        second.recordId="aud-02";second.usefulStartMs=0;
        check(MarkerStore::update(file,second,error),"second insert");
        check(MarkerStore::load(file,records,error),"reload");
        check(records.size()==2,"preserve both identities");
        check(records.value("aud-01").usefulStartMs==1250,"start preserved");
        check(records.value("aud-01").mixPointMs==174000,"mix preserved");
        check(records.value("aud-01").mixInDurationMs==2000,"incoming mix persisted");
        check(records.value("aud-01").introEndMs==30000,"intro voice cue persisted");
        check(!records.value("aud-02").usefulEndMs,"absence must not create a cut");
        check(!records.value("aud-02").mixInDurationMs,"legacy/new defaults do not invent fades");
        first.usefulStartMs=2345;
        check(MarkerStore::update(file,first,error),"update same ID");
        check(MarkerStore::load(file,records,error),"reload update");
        check(records.size()==2&&records.value("aud-01").usefulStartMs==2345,"no duplicate");
        catarina::AudioMarkers invalid=first;invalid.usefulEndMs=100;
        check(!MarkerStore::update(file,invalid,error),"invalid cannot overwrite");
        check(MarkerStore::load(file,records,error),"reload after invalid");
        check(records.value("aud-01").usefulEndMs==180000,"original unchanged");
        QFile corrupt(file);check(corrupt.open(QIODevice::WriteOnly|QIODevice::Truncate),"prepare corruption");
        check(corrupt.write("{BAD JSON")>0,"write corruption");corrupt.close();
        check(!MarkerStore::update(file,second,error),"corrupted file must refuse update");
        check(!MarkerStore::load(file,records,error),"corrupted file refused");
        QFile verify(file);check(verify.open(QIODevice::ReadOnly),"read corruption");
        check(verify.readAll()=="{BAD JSON","corruption not silently erased");
        std::cout<<"MarkerStore Qt V0.11: 17 validations passed\n";return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<"\n";return 1;}
}
