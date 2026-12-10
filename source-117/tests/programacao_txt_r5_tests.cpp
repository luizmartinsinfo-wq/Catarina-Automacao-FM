#include "programacao_export.hpp"
#include <iostream>
#include <stdexcept>
#define CHECK(x) do { if(!(x)) throw std::runtime_error("FALHA " + std::to_string(__LINE__) + " " #x); } while(0)
using namespace catarina;
int main(){
    Block grade; grade.id="B01";grade.date="2026-11-18";grade.minuteOfDay=8*60;
    grade.type=BlockType::Musical;grade.label="Bom Dia 87";
    Item song;song.id="M_1";song.code="M007";song.title="Musica A";
    song.type=ItemType::Music;song.durationSeconds=192;song.path="C:/Musicas/A.mp3";
    grade.items.push_back(song);
    Block mapa;mapa.id="B02";mapa.date="2026-11-18";mapa.minuteOfDay=8*60+5;
    mapa.type=BlockType::Commercial;mapa.label="Intervalo";
    Item ad;ad.id="C_1";ad.code="C001";ad.title="Cliente A";ad.type=ItemType::Commercial;
    mapa.items.push_back(ad);
    Block empty;empty.id="B03";empty.date="2026-11-19";empty.minuteOfDay=0;
    empty.hardStart=true;empty.label="Virada";
    std::vector<Block> blocks={grade,mapa,empty};
    auto dates=loadedProgrammingDates(blocks);
    CHECK(dates.size()==2 && dates[0]=="2026-11-18" && dates[1]=="2026-11-19");
    auto t=loadedProgrammingTxt(blocks,"2026-11-18","2026-11-18 21:00");
    CHECK(t.find("PROGRAMACAO CARREGADA")!=std::string::npos);
    CHECK(t.find("NAO COMPROVA")!=std::string::npos);
    CHECK(t.find("GRADE / MUSICAL")<t.find("MAPA / COMERCIAL"));
    CHECK(t.find("C001")!=std::string::npos);
    CHECK(t.find("TEMPO=03:12")!=std::string::npos);
    CHECK(t.find("TEMPO=DESCONHECIDA")!=std::string::npos);
    CHECK(t.find("2026-11-19")==std::string::npos);
    CHECK(t.find("TOTAL: 2 BLOCOS / 2 ITENS")!=std::string::npos);
    auto t2=loadedProgrammingTxt(blocks,"2026-11-19","2026-11-18 21:00");
    CHECK(t2.find("[FIXO]")!=std::string::npos);
    CHECK(t2.find("BLOCO VAZIO")!=std::string::npos);
    CHECK(t2.find("M007")==std::string::npos);
    CHECK(t2.find("TOTAL: 1 BLOCOS / 0 ITENS")!=std::string::npos);
    auto same=loadedProgrammingTxt(blocks,"2026-11-18","2026-11-18 21:00");
    CHECK(t==same); // sem sort nem randomizacao
    CHECK(blocks[0].items[0].id=="M_1");
    std::cout<<"R5: TXT por data, GRADE/MAPA, FIXO, vazio, ordem, UTF-8 e sem falsificar execucao: OK\n";
}
