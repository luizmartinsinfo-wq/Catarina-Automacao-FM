#include "direct_txt_plan.hpp"
#include "programacao_export.hpp"
#include "registered_folders.hpp"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
namespace fs=std::filesystem;
using namespace catarina;
static void check(bool b,const char* m){if(!b)throw std::runtime_error(m);}
static void write(const fs::path& p,const std::string& data){
    fs::create_directories(p.parent_path());std::ofstream out(p,std::ios::binary);
    out<<data;if(!out)throw std::runtime_error("write failed");
}
int main(){
    const auto root=fs::temp_directory_path() / ("catarina_r21z5_"+std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count()));
    try{
        write(root/"audio/music/Leonardo - Amanha.mp3","mp3 Leonardo");
        write(root/"audio/music/Bruno e Marrone - Transito Parado.mp3","mp3 Bruno");
        write(root/"audio/music/Ze Felipe - Meu grito de amor.mp3","mp3 Ze");
        write(root/"audio/music/Abertura.mp3","mp3 titulo uma palavra");
        write(root/"audio/music/Artista - Mix [Ao Vivo].mp3","mp3 brackets");
        write(root/"audio/music/Artista - Hit #1.mp3","mp3 hash");
        write(root/"audio/music/Artista - Amor, meu amor.mp3","mp3 com virgula");
        write(root/"audio/vht/VHT - Institucional.mp3","mp3 vinheta");
        write(root/"audio/comerciais/C001 - Anunciante.mp3","mp3 comercial");
        write(root/"GRADE/SABADO.txt","00:00 MUSIC VHT MUSIC VHT\n00:25 VHT MUSIC VHT\n");
        write(root/"MAPA/SABADO.txt","00:15 C001\n");
        catalog::Catalog catalog;catalog::FolderRegistry folders;std::string error;
        check(folders.add("MUSIC","MUSICA",root/"audio/music",error),"MUSIC");
        check(folders.add("VHT","VINHETA",root/"audio/vht",error),"VHT");
        check(folders.add("COMERCIAIS","COMERCIAL",root/"audio/comerciais",error),"COMERCIAL");
        for(const auto& f:folders.folders())catalog.scanRegistered(f,&folders);
        check(catalog.save(root/"data/catalog.txt",error),"catalog");
        check(folders.save(root/"data/folders.txt",error),"folders");
        direct::Request req{root/"GRADE",root/"MAPA",root/"data/catalog.txt",root/"data/folders.txt",
            root/"data/pins.txt","2026-11-21",1};
        auto base=direct::prepare(req);
        check(base.ready(),"initial load");
        const auto first=dailyEditableGradeTxt(base.prepared.timeline.blocks(),"2026-11-21");
        check(first.find("00:00 ")==0,"one line per time");
        check(first.find("\n    ")==std::string::npos,"no indented code list");
        check(first.find("MUSIC")==std::string::npos && first.find("VHT - Institucional")!=std::string::npos,
            "title instead of folder code");
        check(first.find(".mp3")==std::string::npos,"no audio extension");
        check(std::count(first.begin(),first.end(),'\n')==2,"two blocks two lines");
        write(root/"GRADE/21-11-2026.txt",first);
        check(direct::prepare(req).ready(),"export roundtrip");
        write(root/"GRADE/21-11-2026.txt",
              "00:00 Leonardo - Amanha, VHT, Bruno e Marrone - Transito Parado, VHT\n"
              "00:25 vht, Abertura, Ze Felipe - Meu grito de amor, VHT\n");
        auto requested=direct::prepare(req);
        check(requested.ready(),"new user format loads");
        const auto& b=requested.prepared.timeline.blocks();
        const auto firstBlock=std::find_if(b.begin(),b.end(),[](const Block& item){
            return item.type==BlockType::Musical && item.minuteOfDay==0;
        });
        check(firstBlock!=b.end() && firstBlock->items.size()==4,"00:00 has four entries");
        check(firstBlock->items.front().title=="Leonardo - Amanha.mp3","artist name resolved");
        check(firstBlock->items[2].title=="Bruno e Marrone - Transito Parado.mp3","second artist resolved");
        const auto secondBlock=std::find_if(b.begin(),b.end(),[](const Block& item){
            return item.type==BlockType::Musical && item.minuteOfDay==25;
        });
        check(secondBlock!=b.end() && secondBlock->items.size()==4,"00:25 has four entries");
        check(secondBlock->items[1].title=="Abertura.mp3","one-word audio name resolved");
        write(root/"GRADE/21-11-2026.txt","00:00 \"Artista - Amor, meu amor\", VHT\n");
        auto comma=direct::prepare(req);
        check(comma.ready(),"quoted comma in audio title");
        const auto title=std::find_if(comma.prepared.timeline.blocks().begin(),
             comma.prepared.timeline.blocks().end(),[](const Block& item){return item.type==BlockType::Musical;});
        check(title!=comma.prepared.timeline.blocks().end() &&
              title->items.front().title=="Artista - Amor, meu amor.mp3","literal comma preserved");
        write(root/"GRADE/21-11-2026.txt",
             "00:00 \"Artista - Mix [Ao Vivo]\", \"Artista - Hit #1\"\n");
        check(direct::prepare(req).ready(),"brackets and hash in quoted audio names");
        write(root/"GRADE/21-11-2026.txt","00:00 VHT MUSIC VHT\n");
        check(direct::prepare(req).ready(),"classic inline code-list still works");
        write(root/"GRADE/21-11-2026.txt","00:00 Leonardo - Amanha, VHT, Leonardo - Amanha\n");
        auto repeat=direct::prepare(req);
        check(repeat.ready(),"repeat intentionally allowed");
        auto rb=std::find_if(repeat.prepared.timeline.blocks().begin(),
           repeat.prepared.timeline.blocks().end(),[](const Block& item){return item.type==BlockType::Musical;});
        check(rb!=repeat.prepared.timeline.blocks().end() && rb->items.size()==3 &&
              rb->items[0].path==rb->items[2].path,"repeat exact music twice");
        write(root/"GRADE/21-11-2026.txt","00:00 Artista Inexistente - Teste, VHT\n");
        auto missing=direct::prepare(req);
        check(missing.ready() && missing.prepared.missingCount==1,"missing song is visible and silent");
        check(fs::exists(root/"GRADE/SABADO.txt"),"weekly model preserved");
        check(!fs::exists(root/"data/playlist.json"),"no JSON touched");
        fs::remove_all(root);
        std::cout<<"R21Z5: nomes + CSV diario + round-trip + modelos + repeticao OK\n";
    }catch(const std::exception& e){
        std::cerr<<"R21Z5 FAIL: "<<e.what()<<"\n";fs::remove_all(root);return 1;
    }
}
