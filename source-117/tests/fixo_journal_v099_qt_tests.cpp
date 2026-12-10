#include "fixojournal.hpp"
#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QTemporaryDir>
#include <iostream>
#include <set>
#include <string>
static int checks=0;
static void check(bool good,const char* message) {
    ++checks;
    if(!good) {std::cerr<<"FIXO JOURNAL ERRO: "<<message<<'\n';std::exit(1);}
}
int main(int argc,char** argv) {
    QCoreApplication app(argc,argv);
    QTemporaryDir temp;
    check(temp.isValid(),"pasta temporaria");
    const QString file=temp.path()+"/fixos.json";
    QString error;
    std::set<std::string> registeredSlots;
    check(FixoJournal::load(file,registeredSlots,error),"primeiro acesso: vazio");
    check(registeredSlots.empty(),"sem eventos");
    check(FixoJournal::reserve(file,"2026-11-17|570","MAPA|0930","SALTO_FIXO",registeredSlots,error),
          "reserva comercial");
    check(registeredSlots.contains("2026-11-17|570"),"memoriza evento");
    check(FixoJournal::matchesReservation(file,"2026-11-17|570","MAPA|0930","SALTO_FIXO",error),"confirma reserva exata");
    check(!FixoJournal::matchesReservation(file,"2026-11-17|570","GRADE|0930","SALTO_FIXO",error),"rejeita bloco diferente");
    check(!FixoJournal::matchesReservation(file,"2026-11-17|570","MAPA|0930","MOTOR_FIXO_STREAM",error),"rejeita origem diferente");
    check(!FixoJournal::matchesReservation(file,"2026-11-17|571","MAPA|0930","SALTO_FIXO",error),"rejeita horario sem reserva");
    std::set<std::string> reloaded;
    check(FixoJournal::load(file,reloaded,error),"reload apos reinicio");
    check(reloaded.contains("2026-11-17|570"),"persistencia real");
    check(!FixoJournal::reserve(file,"2026-11-17|570","GRADE|0930","SALTO_FIXO",reloaded,error),
          "mesmo minuto nao pode ser reservado de novo");
    check(FixoJournal::reserve(file,"2026-11-18|570","MAPA|0930","SALTO_FIXO",reloaded,error),
          "mesmo minuto em outra data permitido");
    check(!FixoJournal::reserve(file,"2026-11-17|1440","MAPA","INVALID",reloaded,error),
          "minuto invalido bloqueado");
    check(FixoJournal::reserve(file,"2026-11-18|1260","VOZ","MOTOR_FIXO_STREAM",reloaded,error),"reserva feita pelo motor");
    check(FixoJournal::matchesReservation(file,"2026-11-18|1260","VOZ","MOTOR_FIXO_STREAM",error),"interface confirma reserva do motor");
    check(!FixoJournal::reserve(file,"2026-11-18|1260","VOZ","SALTO_FIXO",registeredSlots,error),"interface nao dispara novamente");
    QFile corrupt(file);check(corrupt.open(QIODevice::WriteOnly | QIODevice::Truncate),"corromper em teste");
    corrupt.write("{ INVALID JSON");corrupt.close();
    std::set<std::string> failed;
    check(!FixoJournal::load(file,failed,error),"registro corrompido nao e ignorado");
    check(!FixoJournal::reserve(file,"2026-11-19|570","MAPA","SALTO_FIXO",failed,error),
          "registro corrompido nao e sobrescrito");
    check(corrupt.open(QIODevice::ReadOnly),"reabrir registro");
    check(corrupt.readAll()=="{ INVALID JSON","dados originais preservados");
    std::cout << "FIXO Journal Qt V0.9.9: " << checks << " verificacoes OK\n";
}
