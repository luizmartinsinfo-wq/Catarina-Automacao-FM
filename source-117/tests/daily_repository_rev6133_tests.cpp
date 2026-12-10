#include "dailyrepository.hpp"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QCryptographicHash>
#include "daily_manifest_refs.hpp"
#include <cstdlib>
#include <iostream>
using namespace catarina;
static void check(bool ok,const char* what){if(!ok){std::cerr<<what<<'\n';std::exit(1);}}
static QByteArray read(const QString& path){QFile f(path);check(f.open(QIODevice::ReadOnly),"read file");return f.readAll();}
static void write(const QString& path,const QByteArray& bytes){QFile f(path);check(f.open(QIODevice::WriteOnly|QIODevice::Truncate),"write file");check(f.write(bytes)==bytes.size(),"complete write");}
static QString hash(const QByteArray& bytes){return QString::fromLatin1(QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex());}
int main(int argc,char** argv){
    QCoreApplication app(argc,argv);
    QTemporaryDir dir;check(dir.isValid(),"temp dir");
    Timeline t;
    Block grade{"grade","2026-11-30",720,BlockType::Musical,"GRADE",{}};
    grade.items.push_back({"onair","M1","Musica","C:/audio/music.mp3",ItemType::Music,180});
    grade.items.push_back({"v1","VHT1","Vinheta","C:/audio/v1.mp3",ItemType::Vinheta,7});
    Block map{"map","2026-11-30",725,BlockType::Commercial,"MAPA",{}};
    map.items.push_back({"c1","C001","Comercial","C:/audio/c1.mp3",ItemType::Commercial,30});
    map.items.push_back({"v2","VHT2","Vinheta","C:/audio/v2.mp3",ItemType::Vinheta,6});
    Block tomorrow{"tomorrow","2026-12-01",0,BlockType::Musical,"GRADE",{}};
    tomorrow.items.push_back({"m2","M2","Musica 2","C:/audio/m2.mp3",ItemType::Music,200});
    check(t.loadEmptySnapshot({grade,map,tomorrow}),"initial");
    const QSet<QString> manual{QStringLiteral("grade"),QStringLiteral("tomorrow")}, sealed{};
    Timeline::SourceBaselines baselines;baselines["map"]={"0123456789abcdef"};baselines["tomorrow"]={"fedcba9876543210"};
    QString first,second,same,error;
    check(DailyRepository::commit(dir.path(),t,manual,sealed,baselines,true,QByteArray("test"),{},first,error,0),"commit 1");
    const auto root=dir.filePath("programacao_diaria");
    const auto manifestPath=root+"/manifest.json";
    // Simula um manifesto schema 4 real da revisao anterior usando os mesmos
    // documentos diarios, que mantiveram seu formato.
    auto oldManifest=QJsonDocument::fromJson(read(manifestPath)).object();
    check(oldManifest.value("schema").toInt()==5,"initial schema 5");
    QJsonArray canonical;
    for(const auto& date:oldManifest.value("dates").toArray()){
        auto day=QJsonDocument::fromJson(read(root+"/geracoes/"+first+"/"+date.toString()+".json")).object();
        day.remove("schema");day.remove("generation");canonical.append(day);
    }
    oldManifest["schema"]=4;oldManifest.remove("dayGenerations");
    oldManifest["stateHash"]=hash(QJsonDocument(QJsonObject{{"days",canonical},{"syncManaged",true},{"sourceFingerprint",QString::fromLatin1(QByteArray("test").toHex())}}).toJson(QJsonDocument::Compact));
    const auto oldBytes=QJsonDocument(oldManifest).toJson(QJsonDocument::Indented);write(manifestPath,oldBytes);
    DailyRepository::State loaded;
    check(DailyRepository::load(dir.path(),loaded,error)==DailyRepository::Status::Loaded,"compact load");
    check(loaded.generation==first && loaded.manualBlocks==manual && loaded.sourceBaselines==baselines,"metadata");
    check(t.startFromBeginning(),"start");
    check(!t.deleteItem("onair"),"protect AR");
    check(t.deleteItem("v1"),"delete GRADE");
    check(t.moveItem("v2","grade"),"move MAPA to GRADE");
    DailyRepository::CommitTimings incremental;
    check(DailyRepository::commit(dir.path(),t,manual,sealed,baselines,true,QByteArray("test"),first,second,error,0,nullptr,&incremental),"commit 2");
    check(incremental.daysWritten==1&&incremental.daysReused==1,"only modified day written");
    check(incremental.daysPrepared==1&&incremental.daysCached==1,"unchanged day prepared from cache");
    const auto newManifest=QJsonDocument::fromJson(read(manifestPath)).object();
    check(CatarinaDailyRefs::forDay(newManifest,"2026-12-01")==first,"old immutable day referenced");
    check(CatarinaDailyRefs::forDay(newManifest,"2026-11-30")==second,"new day referenced");
    check(read(root+"/manifest.pre_rev6143.json")==oldBytes,"old format recovery pointer preserved");
    check(read(root+"/manifest.anterior.json")==oldBytes,"previous pointer preserved");
    check(first!=second,"new generation");
    check(DailyRepository::load(dir.path(),loaded,error)==DailyRepository::Status::Loaded,"reload edits");
    check(loaded.timeline.blocks()[0].items.size()==2 && loaded.timeline.blocks()[0].items[0].id=="onair" && loaded.timeline.blocks()[0].items[1].id=="v2","order and IDs");
    check(loaded.timeline.blocks()[1].items.size()==1 && loaded.timeline.blocks()[1].items[0].id=="c1","MAPA commercial intact");
    DailyRepository::CommitTimings timings;
    check(DailyRepository::commit(dir.path(),t,manual,sealed,baselines,true,QByteArray("test"),second,same,error,0,nullptr,&timings)&&same==second&&timings.unchanged,"unchanged generation");
    check(timings.daysCached==2&&timings.daysPrepared==0,"both cached on unchanged commit");
    check(loaded.timeline.blocks().size()==3&&loaded.timeline.blocks()[2].items[0].id=="m2"&&loaded.sourceBaselines==baselines,"next day intact");
    check(!DailyRepository::commit(dir.path(),t,manual,sealed,baselines,true,QByteArray("test"),first,same,error,0),"conflict rejected");
    QFile tampered(dir.path()+"/programacao_diaria/geracoes/"+first+"/2026-12-01.json");
    check(tampered.open(QIODevice::Append),"open tamper test");tampered.write(" ");tampered.close();
    check(!DailyRepository::commit(dir.path(),t,manual,sealed,baselines,true,QByteArray("test"),second,same,error,0),"corrupt prior rejected even when cached");
    check(DailyRepository::load(dir.path(),loaded,error)==DailyRepository::Status::Invalid,"tamper detected");
    // 18 days exercise both verification lanes. Same-size corruption must fail.
    QTemporaryDir manyDir;check(manyDir.isValid(),"many temp dir");
    Timeline many;std::vector<Block> days;
    for(int i=1;i<=18;++i){
        auto date=QString("2026-12-%1").arg(i,2,10,QChar('0')).toStdString();
        auto id=std::to_string(i);
        Block b{"b"+id,date,720,BlockType::Musical,"GRADE",{}};
        b.items.push_back({"item"+id,"M"+id,"Musica","C:/audio/music.mp3",ItemType::Music,180});
        days.push_back(std::move(b));
    }
    check(many.loadEmptySnapshot(days),"many snapshot");
    QString generation,next;
    check(DailyRepository::commit(manyDir.path(),many,{},{},{},false,{},{},generation,error,0),"many initial commit");
    const auto manyRoot=manyDir.filePath("programacao_diaria");
    const auto manyManifest=manyRoot+"/manifest.json";
    const auto before=read(manyManifest);
    check(DailyRepository::commit(manyDir.path(),many,{},{},{},false,{},generation,next,error,0)&&next==generation,"many unchanged verification");
    for(const auto& date:{QStringLiteral("2026-12-03"),QStringLiteral("2026-12-04")}){
        const auto file=manyRoot+"/geracoes/"+generation+"/"+date+".json";
        const auto original=read(file);auto changed=original;
        const auto pos=changed.indexOf("Musica");check(pos>=0,"find mutation");changed[pos]='X';
        write(file,changed);
        check(!DailyRepository::commit(manyDir.path(),many,{},{},{},false,{},generation,next,error,0),"same size corruption rejected");
        check(read(manyManifest)==before,"official pointer unchanged after rejection");
        write(file,original);
        check(DailyRepository::commit(manyDir.path(),many,{},{},{},false,{},generation,next,error,0),"restore valid generation");
    }
    std::cout<<"REV6.14.3: schema 4 migration, incremental reuse, conflict and reused-day integrity verified\n";
}
