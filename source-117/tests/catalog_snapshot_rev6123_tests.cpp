#include "../src/ui/catalog_scan_worker.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace catarina::catalog;
namespace fs=std::filesystem;
void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
int main(){
 const auto dir=fs::temp_directory_path()/("cat613-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
 fs::create_directories(dir/"audio");
 try{
    const auto c=dir/"catalog.txt", f=dir/"folders.txt", a=dir/"audio"/"vinheta.mp3";
    auto missing=FileSnapshot::read(c);check(missing.valid&&!missing.exists,"missing snapshot");
    {std::ofstream o(c);}check(!missing.unchanged(c),"missing is not empty");fs::remove(c);
    {std::ofstream o(a,std::ios::binary);o<<std::string(4096,'x');}
    FolderRegistry r;std::string error;check(r.add("VHT","VINHETA",dir/"audio",error),"add folder");check(r.save(f,error),"save folders");
    const auto id=r.folders().front().id;
    auto prep=prepareFolderScan(c,f,id,false);
    check(prep->error.empty(),"prepare scan");check(prep->result.newRecords==1,"found audio");check(!fs::exists(c),"worker must not write live catalog");
    check(prep->base.unchanged(c,f),"unchanged baseline");
    check(prep->catalog.save(c,error),"commit");
    check(!prep->base.unchanged(c,f),"reject stale catalog");
    auto second=prepareFolderScan(c,f,id,false);
    check(second->error.empty()&&second->result.newRecords==0&&second->result.unchanged==1,"repeat stable");
    check(second->catalog.records().front().id==prep->catalog.records().front().id,"stable id");
    auto t=fs::last_write_time(f);{std::fstream o(f,std::ios::in|std::ios::out|std::ios::binary);o.put('X');}fs::last_write_time(f,t);
    check(!second->base.unchanged(c,f),"reject registry change even same timestamp and size");
    auto invalid=prepareFolderScan(c,f,id,false);check(!invalid->error.empty(),"reject invalid registry");
    fs::remove_all(dir);std::cout<<"REV6.12.3 staged scan and stale-write protection OK\n";return 0;
 }catch(const std::exception& e){fs::remove_all(dir);std::cerr<<e.what()<<'\n';return 1;}
}
