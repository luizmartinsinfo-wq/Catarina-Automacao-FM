#include "smart_music_draw.hpp"
#include "plan_staging.hpp"
#include "block_serialization_cache.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace catarina;using namespace catarina::catalog;using namespace catarina::rules;
#define CHECK(x) do{if(!(x))throw std::runtime_error(std::to_string(__LINE__)+": " #x);}while(false)
int main(){namespace fs=std::filesystem;const auto root=fs::temp_directory_path()/("cat_6138_"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
try{
 fs::create_directories(root/"music");fs::create_directories(root/"commercial");
 std::ofstream(root/"music"/"A - 1.mp3")<<"audio one";std::ofstream(root/"music"/"A - 2.mp3")<<"audio two";std::ofstream(root/"music"/"B - 1.mp3")<<"audio three";std::ofstream(root/"commercial"/"C001.mp3")<<"ad";
 FolderRegistry f;Catalog c;std::string error;CHECK(f.add("MUSIC","MUSICA",root/"music",error));CHECK(f.add("COMERCIAIS","COMERCIAL",root/"commercial",error));for(const auto& folder:f.folders())c.scanRegistered(folder,&f);
 const Record *a=nullptr,*b=nullptr;for(const auto& r:c.records())if(r.filename=="A - 1.mp3")a=&r;else if(r.filename=="B - 1.mp3")b=&r;CHECK(a&&b);
 auto keys=[](const Record& r){return std::vector<Key>{{Kind::Track,r.id},{Kind::Artist,r.filename.substr(0,1)},{Kind::Folder,r.folderId}};};
 Policy p;SmartMusicDraw smart(p,keys);SelectionJournal journal;txt::ReadResult src;src.blocks={{"G1","2026-12-01",480,"GRADE",a->code+" MUSIC MUSIC MUSIC","","",false},{"M1","2026-12-01",485,"MAPA","C001","","",false}};
 auto result=staging::prepare(src,c,journal,&f,false,{},&smart);CHECK(result.ready());const auto& music=result.timeline.blocks()[0].items;CHECK(music.size()==4);CHECK(music[0].code==a->code);CHECK(music[1].code==b->code);CHECK(music[2].code!=music[0].code&&music[2].code!=music[1].code);CHECK(result.timeline.blocks()[1].items[0].code=="C001");
 SmartMusicDraw again(p,keys);auto repeat=staging::prepare(src,c,journal,&f,false,{},&again);CHECK(repeat.ready());for(size_t i=0;i<music.size();++i)CHECK(repeat.timeline.blocks()[0].items[i].code==music[i].code);
 SmartMusicDraw fresh(p,keys);SelectionJournal j2;auto deterministic=staging::prepare(src,c,j2,&f,false,{},&fresh);CHECK(deterministic.ready());for(size_t i=0;i<music.size();++i)CHECK(deterministic.timeline.blocks()[0].items[i].code==music[i].code);
 SmartMusicDraw cross(p,keys);cross.begin(src.blocks[0]);cross.observe(a);txt::PlannedBlock later{"G2","2026-12-01",490,"GRADE","MUSIC","","",false};cross.begin(later);auto pool=c.byFolder(f.byCode("MUSIC")->id);CHECK(cross.choose(pool,0,{})->id==b->id);CHECK(cross.choose({a},0,{})->id==a->id);
 BlockSerializationCache<int> cache;std::vector<Block> blocks=result.timeline.blocks();int calls=0;auto encode=[&](const Block&){return ++calls;};cache.begin(blocks);CHECK(cache.get(blocks[0],encode)==1);CHECK(cache.get(blocks[1],encode)==2);cache.end();cache.begin(blocks);CHECK(cache.get(blocks[0],encode)==1);CHECK(cache.get(blocks[1],encode)==2);cache.end();blocks[0].items[0].durationSeconds=180;cache.begin(blocks);CHECK(cache.get(blocks[0],encode)==3);CHECK(cache.get(blocks[1],encode)==2);cache.end();std::swap(blocks[0].items[0],blocks[0].items[1]);cache.begin(blocks);CHECK(cache.get(blocks[0],encode)==4);cache.end();blocks[0].label="New label";cache.begin(blocks);CHECK(cache.get(blocks[0],encode)==5);CHECK(cache.get(blocks[1],encode)==6);cache.end();blocks[0].hardStart=true;cache.begin(blocks);CHECK(cache.get(blocks[0],encode)==7);cache.end();
 fs::remove_all(root);std::cout<<"Smart draw, pinned choices, commercial, fallback, deterministic selection and block cache OK\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';fs::remove_all(root);return 1;}}
