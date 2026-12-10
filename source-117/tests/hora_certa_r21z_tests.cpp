#include "hora_certa.hpp"
#include "registered_folders.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace fs=std::filesystem;
static void write(const fs::path& p){ fs::create_directories(p.parent_path());std::ofstream f(p,std::ios::binary);f<<"clip"; }
int main(){
 auto check=[](bool ok,const char* why){if(!ok)throw std::runtime_error(why);};
 const auto root=fs::temp_directory_path()/"catarina_hora_certa_r21z_tests";
 fs::remove_all(root);
 try {
  fs::create_directories(root/"carlos");fs::create_directories(root/"julia");
  catarina::catalog::FolderRegistry registry;std::string error;
  check(registry.add("HC_CARLOS","HORA_CERTA",root/"carlos",error),"cadastrar carlos");
  check(registry.add("HC_JULIA","HORA_CERTA",root/"julia",error),"cadastrar julia");
  write(root/"carlos"/"HORAS"/"HORA_23.mp3");
  auto result=catarina::hora_certa::resolve(registry,"HC_CARLOS",23,0,"","");
  check(result.ok && !result.hasIntro && result.clips.size()==1 && result.clips.front().stem()=="HORA_23","sem FR e sem MIN_00 anuncia 23 horas");
  write(root/"carlos"/"MINUTOS"/"MIN_00.mp3");
  result=catarina::hora_certa::resolve(registry,"HC_CARLOS",23,0,"","");
  check(result.ok && !result.hasIntro && result.clips.size()==2,"sem FR com MIN_00 toca hora em ponto");
  write(root/"carlos"/"MINUTOS"/"MIN_15.mp3");
  result=catarina::hora_certa::resolve(registry,"HC_CARLOS",23,15,"","");
  check(result.ok && !result.hasIntro && result.clips.size()==2 && result.clips[1].stem()=="MIN_15","sem FR anuncia 23:15");
  write(root/"carlos"/"FRASES"/"FR_NOITE_01.mp3");
  result=catarina::hora_certa::resolve(registry,"HC_CARLOS",23,15,"","");
  check(result.ok && result.hasIntro && result.clips.size()==3 && result.clips[0].stem()=="FR_NOITE_01","FR existe precede a hora");
  // Regressao R21Z18E: o comando predefinido usa uma unica voz cadastrada,
  // SEM exigir segunda pasta, mesmo quando a voz anterior era a mesma.
  catarina::catalog::FolderRegistry singleVoice;std::string singleError;
  check(singleVoice.add("HC_CARLOS","HORA_CERTA",root/"carlos",singleError),
      "cadastrar unica voz");
  auto one=catarina::hora_certa::resolve(singleVoice,"HORA_CERTA",23,15,
                                         "HC_CARLOS","");
  check(one.ok&&one.voiceCode=="HC_CARLOS"&&one.clips.size()==3,
      "comando automatico funciona com apenas uma voz cadastrada");
  fs::remove(root/"carlos"/"HORAS"/"HORA_23.mp3");
  result=catarina::hora_certa::resolve(registry,"HC_CARLOS",23,15,"","");
  check(!result.ok && result.clips.empty(),"sem HORA obrigatoria nao anunciar hora incorreta");
  std::cout<<"HORA CERTA R21Z: fallback sem frase, 23:00, 23:15, frase presente, hora ausente OK\n";
 }catch(const std::exception& e){std::cerr<<"ERRO: "<<e.what()<<"\n";fs::remove_all(root);return 1;}
 fs::remove_all(root);return 0;
}
