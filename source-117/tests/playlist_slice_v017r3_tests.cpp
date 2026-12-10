#include "playlist_slice.hpp"
#include <stdexcept>
#define assert(x) do { if(!(x)) throw std::runtime_error("FALHA: " #x); } while(false)
#include <iostream>
using namespace catarina;
int main(){
  std::vector<Block> blocks;
  for(int day=17;day<=19;++day)for(int hour=0;hour<24;++hour){
    Block b; b.id=std::to_string(day)+"-"+std::to_string(hour);
    b.date="2026-11-"+std::to_string(day); b.minuteOfDay=hour*60;
    for(int n=0;n<10;++n){Item i;i.id=b.id+"-"+std::to_string(n);i.type=ItemType::Music;b.items.push_back(i);}
    blocks.push_back(b);
  }
  const std::string today="2026-11-18";
  // 3 dias em memoria, so dia atual visivel; 6 itens de historico.
  auto s=visiblePlaylistSlice(blocks,today,"18-12-5","",-1,6,72);
  assert(s.total==240 && s.focus==125 && s.first==119 && s.last==197);
  // Consulta das 22h a pedido, sem buscar a playlist inteira.
  s=visiblePlaylistSlice(blocks,today,"18-12-5","",22*60,0,48);
  assert(s.focus==220 && s.first==220 && s.last==240);
  // FIXO prevalece sobre posicao do AR.
  s=visiblePlaylistSlice(blocks,today,"18-12-5","18-20",-1,0,24);
  assert(s.focus==200 && s.last==224);
  // Nao atravessa para amanha nem para ontem.
  s=visiblePlaylistSlice(blocks,today,"18-23-9","",-1,6,72);
  assert(s.focus==239 && s.first==233 && s.last==240);
  s=visiblePlaylistSlice(blocks,"2026-11-20","", "",-1,6,72);
  assert(s.total==0 && s.first==0 && s.last==0);
  // Apenas 1 audio = janela valida.
  std::vector<Block> one(1);one[0].date=today;Item solo;solo.id="one";one[0].items.push_back(solo);
  s=visiblePlaylistSlice(one,today,"one","",-1,6,72);
  assert(s.first==0 && s.last==1);
  // Simula o tamanho da captura real (333 blocos, mais de 3.000 itens).
  std::vector<Block> massive;
  for(int b=0;b<333;++b){
    Block x;x.id="B"+std::to_string(b);x.date=today;x.minuteOfDay=(b*4)%1440;
    for(int n=0;n<10;++n){Item i;i.id=x.id+"-"+std::to_string(n);x.items.push_back(i);}
    massive.push_back(std::move(x));
  }
  s=visiblePlaylistSlice(massive,today,"B150-5","",-1,6,72);
  assert(s.total==3330 && s.focus==1505 && s.first==1499 && s.last==1577);
  assert(s.last-s.first==78); // a tabela nao deve criar 3.330 linhas!
  std::cout<<"Playlist 24h, historico e consulta sob demanda: OK\n";
}
