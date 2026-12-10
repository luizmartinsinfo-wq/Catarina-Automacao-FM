#include "legacy_mirror_writer.hpp"
#include "dailyrepository.hpp"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QFile>
#include <QJsonDocument>
#include <iostream>
#include <cstdlib>
using namespace catarina;
static void check(bool ok,const char* msg){if(!ok){std::cerr<<msg<<'\n';std::exit(1);}}
int main(int argc,char** argv){
 QCoreApplication app(argc,argv);QTemporaryDir dir;check(dir.isValid(),"temp");
 Timeline t;Block b{"g","2026-12-02",720,BlockType::Musical,"GRADE",{}};
 b.items.push_back({"m","M1","Musica","C:/music.mp3",ItemType::Music,180});
 b.items.push_back({"v","V1","Vinheta","C:/v.mp3",ItemType::Vinheta,5});
 check(t.loadEmptySnapshot({b}),"load");QString first,second,error;QJsonArray blocks;
 check(DailyRepository::commit(dir.path(),t,{},{},{},false,{}, {},first,error,0,&blocks),"first commit");
 const auto path=dir.filePath("playlist_operacional.json");
 LegacyMirrorSnapshot old{path,first,{{"schema",2},{"dailyGeneration",first},{"blocks",blocks}}};
 check(writeLegacyMirror(old).ok,"initial mirror");
 check(t.deleteItem("v"),"delete");
 QList<QJsonArray> days;
 check(DailyRepository::commit(dir.path(),t,{},{},{},false,{},first,second,error,0,nullptr,nullptr,&days),"second commit");
 check(days.size()==1,"daily snapshot");
 check(!writeLegacyMirror(old).ok,"stale generation rejected");
 LegacyMirrorQueue queue(writeLegacyMirror);queue.submit({path,second,{{"schema",2},{"dailyGeneration",second},{"blocks",QJsonArray{}}},days});
 auto result=queue.flush();check(result&&result->result.ok,"mirror worker");
 QFile f(path);check(f.open(QIODevice::ReadOnly),"read mirror");auto obj=QJsonDocument::fromJson(f.readAll()).object();
 check(obj.value("dailyGeneration").toString()==second,"generation");
 check(obj.value("blocks").toArray().at(0).toObject().value("items").toArray().size()==1,"deleted item not resurrected");
 DailyRepository::State loaded;check(DailyRepository::load(dir.path(),loaded,error)==DailyRepository::Status::Loaded&&loaded.generation==second,"official unchanged");
 std::cout<<"Legacy mirror: stale rejected, latest persisted, official intact\n";
}
