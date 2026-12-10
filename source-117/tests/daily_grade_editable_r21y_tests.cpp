#include "direct_txt_plan.hpp"
#include "programacao_export.hpp"
#include "registered_folders.hpp"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
namespace fs=std::filesystem;
using namespace catarina;
static void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
static void write(const fs::path& p,const std::string& data){
    fs::create_directories(p.parent_path());std::ofstream out(p,std::ios::binary|std::ios::trunc);
    out<<data;if(!out)throw std::runtime_error("Falha de escrita TXT teste");
}
int main(){
 const auto root=fs::temp_directory_path()/(
     "catarina_daily_editable_r21y_"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
 try{
  write(root/"audios/musicas/Amado Batista - Folha Seca.mp3","mp3 fake A");
  write(root/"audios/musicas/Musica B.mp3","mp3 fake B");
  write(root/"audios/hora/Hora 15.mp3","mp3 fake Hora");
  write(root/"audios/vinheta/Abertura.mp3","vinheta");
  write(root/"audios/comerciais/C001 - Cliente.mp3","comercial");
  write(root/"leitura/Boletim Policial.txt","Texto da leitura");
  write(root/"GRADE/SABADO.txt","14:00 VHT MUSIC MUSIC\n");
  write(root/"MAPA/SABADO.txt","14:15 C001\n");
  catalog::Catalog cat;catalog::FolderRegistry folders;std::string error;
  check(folders.add("MUSIC","MUSICA",root/"audios/musicas",error),"pasta MUSIC");
  check(folders.add("VHT","VINHETA",root/"audios/vinheta",error),"pasta VINHETA");
  check(folders.add("HORA","HORA_CERTA",root/"audios/hora",error),"grupo HORA CERTA cadastravel");
  check(folders.add("COMERCIAIS","COMERCIAL",root/"audios/comerciais",error),"pasta MAPA");
  for(const auto& f:folders.folders())cat.scanRegistered(f,&folders);
  check(cat.byFolder(folders.byCode("HORA")->id).size()==1,"arquivo Hora Certa cadastrado");
  check(cat.save(root/"dados/acervo.txt",error),"gravar catalogo");
  check(folders.save(root/"dados/pastas.txt",error),"gravar pastas");
  direct::Request request{root/"GRADE",root/"MAPA",root/"dados/acervo.txt",
                          root/"dados/pastas.txt",root/"dados/selections.txt","2026-11-21",1};
  const auto before=direct::prepare(request);
  check(before.ready(),"modelo original continua valido");
  const auto exported=dailyEditableGradeTxt(before.prepared.timeline.blocks(),"2026-11-21");
  check(exported.starts_with("14:00 ") && exported.find(", ")!=std::string::npos &&
        exported.find("    ")==std::string::npos,
        "exporta grade compacta de nomes em linha unica");
  write(root/"GRADE/21-11-2026.txt",exported);
  const auto firstDay=direct::prepare(request);
  check(firstDay.ready(),"txt diario tem prioridade e pode ser reimportado sem alterar modelos");
  const auto* original=cat.byFolder(folders.byCode("MUSIC")->id).front();
  std::string specific;
  for(const auto* music:cat.byFolder(folders.byCode("MUSIC")->id))
      if(music->filename=="Amado Batista - Folha Seca.mp3")specific=music->code;
  check(!specific.empty(),"codigo individual Amado Batista encontrado");
  write(root/"GRADE/21-11-2026.txt",
        "# GRADE ESPECIFICA DO DIA\n"
        "14:00 # PROGRAMA: Tarde Especial\n"
        "    MUSIC\n"
        "    Amado Batista - Folha Seca\n"
        "    Amado Batista - Folha Seca\n"
        "    "+specific+"\n"
        "    HORA\n"
        "    PAUSA\n"
        "15:00\n"
        "    VHT\n");
  const auto edited=direct::prepare(request);
  check(edited.ready(),"mistura sorteio, nome, repeticao, codigo e pausa");
  const auto& grade=edited.prepared.timeline.blocks();
  const auto it=std::find_if(grade.begin(),grade.end(),[](const Block& b){return b.type==BlockType::Musical && b.minuteOfDay==840;});
  check(it!=grade.end() && it->items.size()==6,"6 itens do mesmo bloco mantidos na ordem");
  check(it->items[1].path==it->items[2].path,"mesma musica pode tocar duas vezes de proposito");
  check(it->items[3].code==specific,"codigo individual escolhe mesmo audio");
  check(it->items[4].code.starts_with("HORA"),"sorteio Hora Certa corresponde a grupo H");
  check(it->items[5].type==ItemType::Pause,"PAUSA no TXT diario cria barreira manual");
  const auto& mapa=std::find_if(grade.begin(),grade.end(),[](const Block& b){return b.type==BlockType::Commercial;});
  check(mapa!=grade.end()&&mapa->items.size()==1,"MAPA semanal permanece separado");
  write(root/"GRADE/21-11-2026.txt","14:00\n  Artista Inexistente - Teste\n");
  const auto missing=direct::prepare(request);
  check(missing.ready() && missing.prepared.missingCount==1,"titulo inexistente vira ITEM NAO ENCONTRADO sem travar");
  const auto missingGrade=std::find_if(missing.prepared.timeline.blocks().begin(),missing.prepared.timeline.blocks().end(),
      [](const Block& b){return b.type==BlockType::Musical;});
  check(missingGrade!=missing.prepared.timeline.blocks().end() &&
        missingGrade->items.front().path.empty(),"ausente nao toca outro audio");
  write(root/"GRADE/21-11-2026.txt",
        "14:00\n    [TXT:"+(root/"leitura/Boletim Policial.txt").string()+"]\n");
  const auto txt=direct::prepare(request);
  check(txt.ready(),"caminho de Leitura TXT esta documentado e reconhecido");
  const auto txtGrade=std::find_if(txt.prepared.timeline.blocks().begin(),txt.prepared.timeline.blocks().end(),
      [](const Block& b){return b.type==BlockType::Musical;});
  check(txtGrade!=txt.prepared.timeline.blocks().end() &&
        txtGrade->items.front().type==ItemType::Txt,"leitura fica na grade");
  write(root/"audios/segunda_pasta/Amado Batista - Folha Seca.mp3","outra gravacao com mesmo titulo");
  check(folders.add("MUSIC2","MUSICA",root/"audios/segunda_pasta",error),"segunda pasta musical");
  cat.scanRegistered(*folders.byCode("MUSIC2"),&folders);
  check(cat.save(root/"dados/acervo.txt",error)&&
        folders.save(root/"dados/pastas.txt",error),"novo catalogo de teste salvo");
  write(root/"GRADE/21-11-2026.txt","14:00\n  Amado Batista - Folha Seca\n");
  check(!direct::prepare(request).ready(),"duas gravacoes de mesmo nome nao sao escolhidas por adivinhacao");
  write(root/"GRADE/21-11-2026.txt","14:00\n  "+specific+"\n");
  check(direct::prepare(request).ready(),"codigo individual distingue gravacoes homonimas");
  check(fs::exists(root/"GRADE/SABADO.txt"),"modelo semanal intacto");
  check(!fs::exists(root/"dados/playlist.json"),"consulta nao escreve JSON");
  fs::remove_all(root);
  std::cout<<"R21Y: TXT diario editavel + Hora Certa + codigo/nome/sorteio + pausa + TXT OK\n";
 }catch(const std::exception& e){
  std::cerr<<"R21Y FAIL: "<<e.what()<<"\n";
  fs::remove_all(root);return 1;
 }
}
