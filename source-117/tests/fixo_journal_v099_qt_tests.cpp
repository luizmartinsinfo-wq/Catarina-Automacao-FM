#include "fixojournal.hpp"
#include "motor_prepared_tts.hpp"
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
    const QString wav=temp.path()+"/voice.wav",date="2026-11-18";
    const QByteArray audio=QByteArray("RIFFxxxxWAVE")+QByteArray(128,'a');
    const auto sha=QString::fromLatin1(QCryptographicHash::hash(audio,QCryptographicHash::Sha256).toHex());
    const QString signature(64,'a');
    auto write=[&](const QString& path,const QByteArray& data){
        QFile f(path);return f.open(QIODevice::WriteOnly|QIODevice::Truncate)&&f.write(data)==data.size();
    };
    check(catarina::motor_tts::generatorExecutable(temp.path()).isEmpty(),"nao procura TTS fora da instalacao");
    check(write(temp.path()+"/CatarinaFM_1_0_16.exe","old"),"executavel antigo");
    check(catarina::motor_tts::generatorExecutable(temp.path()).isEmpty(),"nao executa versao anterior");
    check(write(temp.path()+"/CatarinaAutomacaoFM.exe","dev"),"executavel de compilacao");
    check(catarina::motor_tts::generatorExecutable(temp.path()).endsWith("CatarinaAutomacaoFM.exe"),"nome de compilacao");
    check(write(temp.path()+"/CatarinaFM_1_0_17.exe","installed"),"executavel instalado");
    check(catarina::motor_tts::generatorExecutable(temp.path()).endsWith("CatarinaFM_1_0_17.exe"),"nome da instalacao tem prioridade");
    QJsonObject job{{"occurrenceId","tts1"},{"commandId","cmd"},{"code","TTS_AVISO"},{"outputPath",wav},
        {"dataReferencia",date},{"validadeAudio","diario"},{"signature",signature},{"isHour",false}};
    QJsonObject meta{{"occurrenceId","tts1"},{"commandId","cmd"},{"signature",signature},{"audioSha256",sha},{"dataReferencia",date}};
    check(write(wav,audio)&&write(wav+".job.json",QJsonDocument(job).toJson())&&
        write(wav+".json",QJsonDocument(meta).toJson()),"TTS fixture");
    job.insert("catalogPath",temp.path()+"/catalog.json");
    check(write(wav+".job.json",QJsonDocument(job).toJson()),"pedido com cadastro");
    check(catarina::motor_tts::jobMatches(wav,"tts1","TTS_AVISO",date,signature),"pedido ordinario exato");
    check(!catarina::motor_tts::jobMatches(wav,"tts1","TTS_AVISO","2026-11-19",signature),"pedido de outro dia bloqueado");
    check(!catarina::motor_tts::jobMatches(wav,"tts2","TTS_AVISO",date,signature),"pedido de outro ID bloqueado");
    const auto p=catarina::motor_tts::proof(wav,"tts1","TTS_AVISO",date,true);
    check(!p.isEmpty()&&catarina::motor_tts::matches(p,date,true),"TTS pronto e autentico");
    check(!catarina::motor_tts::matches(p,"2026-11-19",true),"TTS de outro dia bloqueado");
    check(catarina::motor_tts::proof(wav,"tts2","TTS_AVISO",date,true).isEmpty(),"outra ocorrencia bloqueada");
    job.insert("isHour",true);
    check(write(wav+".job.json",QJsonDocument(job).toJson()),"hora dinamica");
    check(!catarina::motor_tts::matches(p,date,true),"hora certa fora da reserva");
    job.insert("isHour",false);
    check(write(wav+".job.json",QJsonDocument(job).toJson()),"restaurar locucao");
    check(write(wav,audio+"x"),"alterar WAV");
    check(!catarina::motor_tts::matches(p,date,true),"WAV alterado bloqueado");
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
