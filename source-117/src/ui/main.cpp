#include "mainwindow.hpp"
#include "motor_client.hpp"
#include "remote_airmixsession.hpp"
#include "stamp_audio.hpp"
#include "audio_processing.hpp"
#include "tts_production/batch_tts.h"
#include "dailyrepository.hpp"
#include "mixstore.hpp"
#include "default_layout.hpp"
#include "acervodialog.hpp"
#include <QApplication>
#include <QIcon>
#include <QCoreApplication>
#include <QStyleFactory>
#include <QFont>
#include <QSettings>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QStandardPaths>
#include <QStringList>
#include <QMessageBox>
#include <QLockFile>
#include <QJsonObject>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSaveFile>
#include <QProcess>
#include <QTimer>
#include <QUuid>
#include "useraccess.hpp"
#include "menuappearance.hpp"
#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {
// A V0.17.0 usa dados proprios e copia cadastros anteriores sem regravar a base.
// Preferir os dados da V0.16.2 e depois da V0.16.1.
// Nenhum original e regravado.
const QStringList kPreviousApps={
    "Catarina Automacao FM Qt R21Z18D PONTUALIDADE PREVISAO 72H",
    "Catarina Automacao FM Qt R21Z18B MIX LOCUCOES HORA CERTA",
    "Catarina Automacao FM Qt R21Z18A CORRECAO BACKUP WINDOWS",
    "Catarina Automacao FM Qt R21Z18 RECUPERACAO BACKUP SEGURA",
    "Catarina Automacao FM Qt R21Z17 PRE ESCUTA LOCUCOES GRADE",
    "Catarina Automacao FM Qt R21Z16 PROGRAMACAO DA RADIO",
    "Catarina Automacao FM Qt R21Z15 TXT 1225 SEM BLOQUEIO",
    "Catarina Automacao FM Qt R21Z14 DESFAZER BLOCO GRADE MAPA",
    "Catarina Automacao FM Qt R21Z13 SYNC SEM DUPLICACAO",
    "Catarina Automacao FM Qt R21Z12 SYNC SEM DUPLICACAO",
    "Catarina Automacao FM Qt R21Z11 SYNC AUDITAVEL",
    "Catarina Automacao FM Qt R21Z10 ORIGEM TXT E OPERADOR",
    "Catarina Automacao FM Qt R21Z9 HORA CERTA CONTADORES",
    "Catarina Automacao FM Qt R21Z8 GRADE FUTURA E PENDENCIAS",
    "Catarina Automacao FM Qt R21Z7 GRADE MESCLAGEM OPERADOR TXT",
    "Catarina Automacao FM Qt R21Z6 USUARIOS SEM SENHA",
    "Catarina Automacao FM Qt R21Z5 GRADE NOMES LINHA UNICA",
    "Catarina Automacao FM Qt R21Z4 TXT HORA CERTA MAPA",
    "Catarina Automacao FM Qt R21Z3 USUARIOS HORA CERTA",
    "Catarina Automacao FM Qt R21Z2 TEMPO E LUA",
    "Catarina Automacao FM Qt R21Z1 HORA CERTA RDS BACKUP SEGURANCA",
    "Catarina Automacao FM Qt R21Z HORA CERTA RDS BACKUP SEGURANCA",
    "Catarina Automacao FM Qt R21Y GRADE DIARIA ACERVO HORA CERTA",
    "Catarina Automacao FM Qt R21X MINI PLAYLIST BOTONEIRA LAYOUT",
    "Catarina Automacao FM Qt R21W TRILHA PAUSA PREVISTA LAYOUT",
    "Catarina Automacao FM Qt R21V HORARIOS E DURACOES PLAYLIST",
    "Catarina Automacao FM Qt R21U AJUSTES VISUAIS STUDIO",
    "Catarina Automacao FM Qt R21T CADASTRO ACERVO PREMIUM",
    "Catarina Automacao FM Qt R21S BARRA E ATALHOS",
    "Catarina Automacao FM Qt R21R DELETE PLAYLIST",
    "Catarina Automacao FM Qt R21Q BOTONEIRA PREMIUM TRES ABAS",
    "Catarina Automacao FM Qt R21P CONTADORES PAUSA BLOCO LAYOUT",
    "Catarina Automacao FM Qt R21N TOPO ONDA REFINADOS",
    "Catarina Automacao FM Qt R21M CARTOES CORES IMEDIATAS",
    "Catarina Automacao FM Qt R21L ESTUDIO REFINADO",
    "Catarina Automacao FM Qt R21K CARTOES MARCADORES DIRETO",
    "Catarina Automacao FM Qt R21J ESTUDIO PREMIUM WAVEFORM",
    "Catarina Automacao FM Qt R21I NOMES SEM EXTENSAO",
    "Catarina Automacao FM Qt R21H CORES PLAYLIST PERSONALIZAVEIS",
    "Catarina Automacao FM Qt R21G GRADE HISTORICO E PROXIMO SUAVE",
    "Catarina Automacao FM Qt R21F GRADE VISUAL MODERNA",
    "Catarina Automacao FM Qt R21E CENTRAL DE CONFIGURACOES",
    "Catarina Automacao FM Qt R21D TRILHA LOOP PAUSA GRADE MAPA",
    "Catarina Automacao FM Qt R21C MIXAGEM TOTAL SEM FADE",
    "Catarina Automacao FM Qt R21 BIBLIOTECA PREMIUM",
    "Catarina Automacao FM Qt V0170 R20 MODULOS E AJUSTES",
    "Catarina Automacao FM Qt V0170 R19 NOVA BIBLIOTECA BASE R18",
    "Catarina Automacao FM Qt V0170 R18 LEITURA TXT GRADE REAL",
    "Catarina Automacao FM Qt V0170 R17 BOTOES LEITURA BASE R16",
    "Catarina Automacao FM Qt V0170 R16 LAYOUT LIMPO BASE R15",
    "Catarina Automacao FM Qt V0170 R15 FILA EDITAVEL MAPA MIXAGEM",
    "Catarina Automacao FM Qt V0170 R12 VOLUME INTEGRAL SEM FADE",
    "Catarina Automacao FM Qt V0170 R11 MARCADORES CLAROS",
    "Catarina Automacao FM Qt V0170 R10 ENCAIXE SECO VINHETAS",
    "Catarina Automacao FM Qt V0170 R9 CROSSFADE RELOGIO AUDIO",
    "Catarina Automacao FM Qt V0170 R8 EDICAO FUTURA MIX SEGURA",
    "Catarina Automacao FM Qt V0170 R7 CROSSFADE TXT SUAVE",
    "Catarina Automacao FM Qt V0170 R6 PLAYLIST MOVEL INTEGRADA",
    "Catarina Automacao FM Qt V0170 R5 COMPROVACAO TXT AUTOMATICA",
    "Catarina Automacao FM Qt V0170 R4 JANELA MOVEL HORAS LEVE",
    "Catarina Automacao FM Qt V0170 R3 JANELA 24H LEVE",
    "Catarina Automacao FM Qt V0170 R2 CROSSFADE DIAGNOSTICO",
    "Catarina Automacao FM Qt V0170 PLAYLIST CONTINUA INTEGRADA",
    "Catarina Automacao FM Qt V0163 MIX ENTRADA INTRO LOCUCAO LAB",
    "Catarina Automacao FM Qt V0162 TEMPOS MARCADORES GRADE LAB",
    "Catarina Automacao FM Qt V0161 MIXAGEM NO PLAY LAB",
    "Catarina Automacao FM Qt V0160 MIXAGEM NO PLAY LAB",
    "Catarina Automacao FM Qt V0150 PLAYLIST MIXADA LAB",
    "Catarina Automacao FM Qt V0140 PREVIA TRANSICAO GRADE LAB",
    "Catarina Automacao FM Qt V0132 MIXAGEM VOLUME 100 LAB",
    "Catarina Automacao FM Qt V0131 MIXAGEM PRE COMPARTILHADA LAB",
    "Catarina Automacao FM Qt V0130 MIXAGEM REAL PRE LAB",
    "Catarina Automacao FM Qt V0120 MIXAGEM GLOBAL LAB",
    "Catarina Automacao FM Qt V0110 MARCADORES LAB",
    "Catarina Automacao FM Qt V0102 ARRASTAR LAB",
    "Catarina Automacao FM Qt V099 FIXO SEGURO LAB",
    "Catarina Automacao FM Qt V098 INDICADOR FIXO LAB",
    "Catarina Automacao FM Qt V097 FIXO LAB",
    "Catarina Automacao FM Qt V096 CENTRALIZAR LAB",
    "Catarina Automacao FM Qt V095 JSON DIARIO LAB",
    "Catarina Automacao FM Qt V094 DIARIA LAB",
    "Catarina Automacao FM Qt V093 SYNC PROTEGIDA LAB",
    "Catarina Automacao FM Qt V092 AUDIO AUSENTE LAB",
    "Catarina Automacao FM Qt V091 RODIZIO LAB",
    "Catarina Automacao FM Qt V09 CARGA DIRETA LAB",
    "Catarina Automacao FM Qt V08 PASTAS LAB"
};

void copyPreviousData(QStringList& warnings) {
    auto cloneIn=[&](QStandardPaths::StandardLocation location,const QStringList& files){
        const QString current=QStandardPaths::writableLocation(location);
        if(!QDir().mkpath(current)){
            warnings << "Nao foi possivel criar pasta de dados da V0.17.0.";
            return;
        }
        for(const auto& filename:files){
            const QString dest=QDir(current).filePath(filename);
            if(QFile::exists(dest))continue;
            for(const auto& appName:kPreviousApps){
                const QString previous=QDir::cleanPath(QDir(current).filePath("../"+appName));
                if(previous==QDir::cleanPath(current))continue;
                const QString source=QDir(previous).filePath(filename);
                if(!QFile::exists(source))continue;
                if(!QFile::copy(source,dest))
                    warnings << ("Nao foi possivel copiar "+filename+" de "+appName+". Original preservado.");
                break;
            }
        }
    };
    cloneIn(QStandardPaths::AppLocalDataLocation,
        {"acervo_pastas_v3.txt","pastas_cadastradas_v1.txt","sorteios_fixos_v1.txt",
         "marcadores_acervo_v1.json","mixagem_global_v1.json","usuarios_operadores_v1.json",
         "encaixe_seco_r10_inicializado.txt","mixagem_r21c_preparada.txt"});
    // Playlist da V0.16.1 somente por snapshot de manifesto e geracao validados.
}

void copyApprovedProgram(QStringList& warnings){
    // V0.17.0 usa pasta de dados propria. A grade anterior so
    // entra por copia validada, nunca por vinculo que possa sobrescrever a base.
    const QString destination=QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QString previous;
    // Preferir a programacao ja revisada na V0.16.2. Recuar para V0.16.1
    // apenas quando o manifesto da V0.16.2 ainda nao existir.
    for(const QString& appName:{QStringLiteral("Catarina Automacao FM Qt R21Z18D PONTUALIDADE PREVISAO 72H"),
                               QStringLiteral("Catarina Automacao FM Qt R21Z18B MIX LOCUCOES HORA CERTA"),
                               QStringLiteral("Catarina Automacao FM Qt R21Z18A CORRECAO BACKUP WINDOWS"),
                               QStringLiteral("Catarina Automacao FM Qt R21Z18 RECUPERACAO BACKUP SEGURA"),
                               QStringLiteral("Catarina Automacao FM Qt R21Z17 PRE ESCUTA LOCUCOES GRADE"),
                               QStringLiteral("Catarina Automacao FM Qt R21Z15 TXT 1225 SEM BLOQUEIO"),
                               QStringLiteral("Catarina Automacao FM Qt R21Z14 DESFAZER BLOCO GRADE MAPA"),
                               QStringLiteral("Catarina Automacao FM Qt R21Z13 SYNC SEM DUPLICACAO"),
                               QStringLiteral("Catarina Automacao FM Qt R21Z12 SYNC SEM DUPLICACAO"),
                               QStringLiteral("Catarina Automacao FM Qt R21Z11 SYNC AUDITAVEL"),
                               QStringLiteral("Catarina Automacao FM Qt R21Z10 ORIGEM TXT E OPERADOR"),
                               QStringLiteral("Catarina Automacao FM Qt R21Z9 HORA CERTA CONTADORES"),
                               QStringLiteral("Catarina Automacao FM Qt R21Z8 GRADE FUTURA E PENDENCIAS"),
                               QStringLiteral("Catarina Automacao FM Qt R21Z7 GRADE MESCLAGEM OPERADOR TXT"),
                               QStringLiteral("Catarina Automacao FM Qt R21Z6 USUARIOS SEM SENHA"),
                               QStringLiteral("Catarina Automacao FM Qt R21Z5 GRADE NOMES LINHA UNICA"),
                               QStringLiteral("Catarina Automacao FM Qt R21Z4 TXT HORA CERTA MAPA"),
                               QStringLiteral("Catarina Automacao FM Qt R21Z3 USUARIOS HORA CERTA"),
                               QStringLiteral("Catarina Automacao FM Qt R21Z2 TEMPO E LUA"),
                               QStringLiteral("Catarina Automacao FM Qt R21Z1 HORA CERTA RDS BACKUP SEGURANCA"),
                               QStringLiteral("Catarina Automacao FM Qt R21Z HORA CERTA RDS BACKUP SEGURANCA"),
                               QStringLiteral("Catarina Automacao FM Qt R21Y GRADE DIARIA ACERVO HORA CERTA"),
                               QStringLiteral("Catarina Automacao FM Qt R21X MINI PLAYLIST BOTONEIRA LAYOUT"),
                               QStringLiteral("Catarina Automacao FM Qt R21W TRILHA PAUSA PREVISTA LAYOUT"),
                               QStringLiteral("Catarina Automacao FM Qt R21V HORARIOS E DURACOES PLAYLIST"),
                               QStringLiteral("Catarina Automacao FM Qt R21U AJUSTES VISUAIS STUDIO"),
                               QStringLiteral("Catarina Automacao FM Qt R21T CADASTRO ACERVO PREMIUM"),
                               QStringLiteral("Catarina Automacao FM Qt R21S BARRA E ATALHOS"),
                               QStringLiteral("Catarina Automacao FM Qt R21R DELETE PLAYLIST"),
                               QStringLiteral("Catarina Automacao FM Qt R21Q BOTONEIRA PREMIUM TRES ABAS"),
                               QStringLiteral("Catarina Automacao FM Qt R21P CONTADORES PAUSA BLOCO LAYOUT"),
                               QStringLiteral("Catarina Automacao FM Qt R21N TOPO ONDA REFINADOS"),
                               QStringLiteral("Catarina Automacao FM Qt R21M CARTOES CORES IMEDIATAS"),
                               QStringLiteral("Catarina Automacao FM Qt R21L ESTUDIO REFINADO"),
                               QStringLiteral("Catarina Automacao FM Qt R21K CARTOES MARCADORES DIRETO"),
                               QStringLiteral("Catarina Automacao FM Qt R21J ESTUDIO PREMIUM WAVEFORM"),
                               QStringLiteral("Catarina Automacao FM Qt R21I NOMES SEM EXTENSAO"),
                               QStringLiteral("Catarina Automacao FM Qt R21H CORES PLAYLIST PERSONALIZAVEIS"),
                               QStringLiteral("Catarina Automacao FM Qt R21G GRADE HISTORICO E PROXIMO SUAVE"),
                               QStringLiteral("Catarina Automacao FM Qt R21F GRADE VISUAL MODERNA"),
                               QStringLiteral("Catarina Automacao FM Qt R21E CENTRAL DE CONFIGURACOES"),
                               QStringLiteral("Catarina Automacao FM Qt R21D TRILHA LOOP PAUSA GRADE MAPA"),
                               QStringLiteral("Catarina Automacao FM Qt R21C MIXAGEM TOTAL SEM FADE"),
                               QStringLiteral("Catarina Automacao FM Qt R21 BIBLIOTECA PREMIUM"),
                               QStringLiteral("Catarina Automacao FM Qt V0170 R20 MODULOS E AJUSTES"),
                               QStringLiteral("Catarina Automacao FM Qt V0170 R19 NOVA BIBLIOTECA BASE R18"),
                               QStringLiteral("Catarina Automacao FM Qt V0170 R18 LEITURA TXT GRADE REAL"),
                               QStringLiteral("Catarina Automacao FM Qt V0170 R17 BOTOES LEITURA BASE R16"),
                               QStringLiteral("Catarina Automacao FM Qt V0170 R16 LAYOUT LIMPO BASE R15"),
                               QStringLiteral("Catarina Automacao FM Qt V0170 R15 FILA EDITAVEL MAPA MIXAGEM"),
                               QStringLiteral("Catarina Automacao FM Qt V0170 R12 VOLUME INTEGRAL SEM FADE"),
                               QStringLiteral("Catarina Automacao FM Qt V0170 R11 MARCADORES CLAROS"),
                               QStringLiteral("Catarina Automacao FM Qt V0170 R10 ENCAIXE SECO VINHETAS"),
                               QStringLiteral("Catarina Automacao FM Qt V0170 R9 CROSSFADE RELOGIO AUDIO"),
                               QStringLiteral("Catarina Automacao FM Qt V0170 R8 EDICAO FUTURA MIX SEGURA"),
                               QStringLiteral("Catarina Automacao FM Qt V0170 R7 CROSSFADE TXT SUAVE"),
                               QStringLiteral("Catarina Automacao FM Qt V0170 R6 PLAYLIST MOVEL INTEGRADA"),
                               QStringLiteral("Catarina Automacao FM Qt V0170 R5 COMPROVACAO TXT AUTOMATICA"),
                               QStringLiteral("Catarina Automacao FM Qt V0170 R4 JANELA MOVEL HORAS LEVE"),
                               QStringLiteral("Catarina Automacao FM Qt V0170 R3 JANELA 24H LEVE"),
                               QStringLiteral("Catarina Automacao FM Qt V0170 R2 CROSSFADE DIAGNOSTICO"),
                               QStringLiteral("Catarina Automacao FM Qt V0170 PLAYLIST CONTINUA INTEGRADA"),
                               QStringLiteral("Catarina Automacao FM Qt V0163 MIX ENTRADA INTRO LOCUCAO LAB"),
                               QStringLiteral("Catarina Automacao FM Qt V0162 TEMPOS MARCADORES GRADE LAB"),
                               QStringLiteral("Catarina Automacao FM Qt V0161 MIXAGEM NO PLAY LAB")}){
        const QString candidate=QDir::cleanPath(QDir(destination).filePath("../"+appName));
        if(QFileInfo::exists(QDir(candidate).filePath("programacao_diaria/manifest.json"))){
            previous=candidate;break;
        }
    }
    if(previous.isEmpty())return;
    const QString oldRoot=QDir(previous).filePath("programacao_diaria");
    const QString newRoot=QDir(destination).filePath("programacao_diaria");
    if(QFileInfo::exists(QDir(newRoot).filePath("manifest.json")))return;
    if(!QFileInfo::exists(QDir(oldRoot).filePath("manifest.json")))return;
    DailyRepository::State old;
    QString error;
    if(DailyRepository::load(previous,old,error)!=DailyRepository::Status::Loaded){
        warnings<<"A programacao anterior nao passou na validacao: "+error;return;
    }
    // Recria uma transacao independente; schema 5 pode referenciar varios diretorios.
    QString imported;
    if(!DailyRepository::commit(destination,old.timeline,old.manualBlocks,old.sealedBlocks,
            old.sourceBaselines,old.syncManaged,old.sourceFingerprint,{},imported,error)){
        warnings<<"Falha ao importar programacao anterior; origem intocada. "+error;return;
    }
    const QString newManifest=QDir(newRoot).filePath("manifest.json");
    DailyRepository::State proof;
    if(DailyRepository::load(destination,proof,error)!=DailyRepository::Status::Loaded){
        QFile::remove(newManifest);
        warnings<<"Snapshot V0.17.0 invalido; manifesto temporario descartado. "+error;
        return;
    }
    const auto oldFixed=QDir(previous).filePath("fixos_executados_v1.json");
    const auto newFixed=QDir(destination).filePath("fixos_executados_v1.json");
    if(QFileInfo::exists(oldFixed)&&!QFileInfo::exists(newFixed)&&!QFile::copy(oldFixed,newFixed))
        warnings<<"Registro FIXO nao copiado. Nao realizar testes no AR.";
}

// Migracao unica: atualiza SOMENTE a copia de configuracao da R10.
// A R9 nao e alterada e futuras preferencias sequenciais da R10 sao respeitadas.
void configureDryOverlapR10(QStringList& warnings){
    const auto saved=MixStore::path();
    const auto marker=QDir(QFileInfo(saved).absolutePath()).filePath("encaixe_seco_r10_inicializado.txt");
    if(QFileInfo::exists(marker))return;
    MixStore::State state;QString error;
    if(!MixStore::load(saved,state,error)){
        warnings << "Mixagem anterior invalida; original preservado: "+error;return;
    }
    if(state.globals.music.style==catarina::mix::Style::Crossfade){
        state.globals.music.style=catarina::mix::Style::DryOverlap;
        state.globals.music.fadeInMs=0;state.globals.music.fadeOutMs=0;
    }
    if(state.globals.vinheta.style==catarina::mix::Style::Sequential &&
       state.globals.vinheta.overlapMs==0){
        state.globals.vinheta.style=catarina::mix::Style::DryOverlap;
        state.globals.vinheta.overlapMs=1500;
        state.globals.vinheta.fadeInMs=0;state.globals.vinheta.fadeOutMs=0;
    }
    for(auto it=state.overrides.begin();it!=state.overrides.end();++it){
        if(it.value().style==catarina::mix::Style::Crossfade){
            it.value().style=catarina::mix::Style::DryOverlap;
            it.value().fadeInMs=0;it.value().fadeOutMs=0;
        }
    }
    if(!MixStore::save(saved,state,error)){
        warnings << "Nao foi possivel preparar ENCAIXE SECO: "+error;return;
    }
    QFile flag(marker);
    if(flag.open(QIODevice::WriteOnly)){flag.write("Encaixe seco R10 ativado; R9 preservada.\n");flag.close();}
    else warnings << "Aviso: nao foi possivel criar marcador da migracao de mixagem R10.";
}

// R21C cria perfil exclusivamente na NOVA pasta de dados. A R21B permanece
// intocada e pode ser aberta novamente. Copia de seguranca do JSON antes da
// primeira transformacao, que preserva os tempos individuais preexistentes.
void configureMixagemR21C(QStringList& warnings){
    const auto path=MixStore::path();
    const auto marker=QDir(QFileInfo(path).absolutePath()).filePath("mixagem_r21c_preparada.txt");
    if(QFileInfo::exists(marker))return;
    MixStore::State state;QString error;
    if(!MixStore::load(path,state,error)){
        warnings << "Mixagem R21C: JSON invalido; original preservado: "+error;return;
    }
    if(QFileInfo::exists(path)){
        const auto backup=path+".antes_da_R21C.bak";
        if(!QFileInfo::exists(backup) && !QFile::copy(path,backup)){
            warnings << "Nao foi possivel guardar a copia da configuracao anterior; migracao adiada.";
            return;
        }
    }
    const auto dry=[](catarina::mix::Profile& p){
        p.style=catarina::mix::Style::DryOverlap;
        p.duckDb=0;p.fadeInMs=0;p.fadeOutMs=0;
    };
    auto defaults=catarina::mix::Globals{};
    auto setGlobal=[&](catarina::mix::Profile& p,const catarina::mix::Profile& d){
        // Perfil sequencial antigo sem tempo recebe novo tempo padrao;
        // todos os tempos positivos ja configurados sao preservados.
        if(p.overlapMs==0 && p.style==catarina::mix::Style::Sequential)
            p.overlapMs=d.overlapMs;
        dry(p);
    };
    setGlobal(state.globals.music,defaults.music);
    setGlobal(state.globals.vinheta,defaults.vinheta);
    setGlobal(state.globals.commercial,defaults.commercial);
    setGlobal(state.globals.other,defaults.other);
    for(auto it=state.overrides.begin();it!=state.overrides.end();++it)
        dry(it.value()); // override de zero segundos continua sendo zero
    if(!MixStore::save(path,state,error)){
        warnings << "Nao foi possivel configurar as passagens R21C: "+error;return;
    }
    QFile flag(marker);
    if(flag.open(QIODevice::WriteOnly)){
        flag.write("Mixer R21C: encaixes secos; perfis anteriores preservados em copia.\n");flag.close();
    }else warnings << "Nao foi possivel gravar marcador R21C; configurações salvas.";
}

void importPreviousSettings() {
    QSettings current;
    QSettings previous("Radio Catarina FM",kPreviousApps[0]);
    QSettings fallback("Radio Catarina FM", "Catarina Automacao FM Qt R21D TRILHA LOOP PAUSA GRADE MAPA");
    QSettings approvedR21B("Radio Catarina FM", "Catarina Automacao FM Qt R21 BIBLIOTECA PREMIUM");
    QSettings oldTxt("Radio Catarina FM","Catarina Automacao FM Qt V07 STAGING LAB");
    // R21B e base HOMOLOGADA: copiar TODAS as preferencias ainda ausentes
    // (biblioteca, layout, mixer de dispositivos, botoes etc.). A R21B
    // nao recebe gravacoes da R21C; somente leitura por QSettings antigo.
    for(const auto& key:previous.allKeys())
        if(!current.contains(key))current.setValue(key,previous.value(key));
    // Com a R21E, as preferencias da R21D sao prioritarias; R21C e R21B sao fallback.
    for(const auto& key:approvedR21B.allKeys())
        if(!current.contains(key))current.setValue(key,approvedR21B.value(key));
    // As importacoes R20/R19 abaixo servem apenas como fallback.
    // Preferencias visuais anteriores importadas apenas UMA VEZ; originais intactos.
    QSettings previousR20("Radio Catarina FM","Catarina Automacao FM Qt V0170 R20 MODULOS E AJUSTES");
    for(const auto& key:previousR20.allKeys()){
        if((key.startsWith("studio/")&&key!="studio/painel_estado")||
           key.startsWith("biblioteca/pastas/")||
           key.startsWith("biblioteca/refrains/")||key=="studio/painel_travado"){
            if(!current.contains(key))current.setValue(key,previousR20.value(key));
        }
    }
    for(const auto& key:{QStringLiteral("txt/gradeFolder"),
                         QStringLiteral("txt/mapaFolder"),
                         QStringLiteral("acervo/pasta")}) {
        if(current.contains(key))continue;
        if(previous.contains(key))current.setValue(key,previous.value(key));
        else if(fallback.contains(key))current.setValue(key,fallback.value(key));
        else if(oldTxt.contains(key))current.setValue(key,oldTxt.value(key));
    }
    // Importa configuracoes dos botoes e perfis LEITURA apenas uma vez.
    // A R16 nao tem estes campos novos, mas os caminhos buttons/0..11
    // ja eram usados. Nunca sobrescrever ajustes feitos na R17.
    for(const QString& key:previous.allKeys()) {
        if(!key.startsWith("buttons/") && !key.startsWith("leitura/"))continue;
        if(!current.contains(key))current.setValue(key,previous.value(key));
    }
    for(const QString& key:fallback.allKeys()) {
        if(!key.startsWith("buttons/") && !key.startsWith("leitura/"))continue;
        if(!current.contains(key))current.setValue(key,fallback.value(key));
    }
    current.sync();
}
}

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    app.setWindowIcon(QIcon(":/icons/catarina_app.png"));
    QCoreApplication::setOrganizationName("Radio Catarina FM");
    QCoreApplication::setApplicationName("Catarina Automacao FM Qt R21Z18F TTS UNIFICADO");
    QCoreApplication::setApplicationVersion("1.0.17");
    // Geracao assíncrona da GRADE executa o MESMO .exe em processo separado,
    // antes de obter o lock de instancia do AR. Nenhum segundo TTS.exe.
    if(app.arguments().size()>=3 && app.arguments().at(1)=="--catarina-job")
        return runCatarinaTtsJob(app.arguments().at(2));
    if(app.arguments().size()>=3 && app.arguments().at(1)=="--catarina-check")
        return runCatarinaTtsJob(app.arguments().at(2),true);
    // Non-audio integration check from the real GUI executable, before touching
    // operator data or acquiring the on-air lock.
    if(app.arguments().size()==4 && app.arguments().at(1)=="--motor-ipc-check"){
        MotorClient client(app.arguments().at(2),&app);
        const auto path=QFileInfo(app.arguments().at(3)).absoluteFilePath();
        const std::vector<catarina::Item> items{
            {"ipc-check-1","TESTE","Teste de transporte",path.toStdString(),catarina::ItemType::Music,0}};
        const std::vector<catarina::mix::Profile> profiles{
            {catarina::mix::Style::DryOverlap,2000,0,0,0,false}};
        catarina::AudioMarkers m;m.recordId="ipc-check";m.usefulStartMs=0;
        const std::vector<std::optional<catarina::AudioMarkers>> markers{m};
        const auto batch=motorMixBatch("mix_validate",items,profiles,markers,{"GRADE-IPC-CHECK"});
        QTimer::singleShot(10000,&app,[&app]{app.exit(25);});
        QTimer::singleShot(0,&app,[&]{
            if(!client.send(batch,[&](const QJsonObject& result,const QString& error){
                if(!error.isEmpty()||!result.value("ok").toBool()||result.value("count").toInt()!=1){app.exit(21);return;}
                if(!client.send({{"op","mix_status"}},[&](const QJsonObject& status,const QString& issue){
                    app.exit(issue.isEmpty()&&status.value("ok").toBool()&&
                        status.value("pid").toInteger()>0&&!status.value("active").toBool()?0:22);
                }))app.exit(23);
            }))app.exit(24);
        });
        return app.exec();
    }
    // CI verifies the exact production process wrapper can be destroyed
    // without terminating its detached worker. No audio or user data touched.
    if(app.arguments().size()==5&&app.arguments().at(1)=="--motor-detach-check"){
        MotorOwnedProcess worker;
        if(!worker.start(app.arguments().at(2),{"--serve",app.arguments().at(3),app.arguments().at(4)}))
            return 26;
        return worker.processId()>0?0:27;
    }
    const QString lockFolder=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if(!QDir().mkpath(lockFolder)){
        QMessageBox::critical(nullptr,"Protecao de instancia","Nao foi possivel criar pasta de controle do Catarina.");
        return 2;
    }
    QLockFile single(QDir(lockFolder).filePath("CATARINA_R21Z18F_INSTANCIA.lock"));
    single.setStaleLockTime(0);
    const int restartArg=app.arguments().indexOf("--reiniciar-interface");
    const bool interfaceRestart=restartArg>=0;
    if(interfaceRestart&&(restartArg+1>=app.arguments().size()||
       app.arguments().contains("--motor-local")))return 4;
    if(!single.tryLock(interfaceRestart?20000:0)){
        QMessageBox::critical(nullptr,"Catarina ja aberto",
            "Ja existe um Catarina aberto nesta configuracao. Duas instancias nao podem usar o mesmo AR.");
        return 3;
    }
    QStringList warnings;
    copyPreviousData(warnings);
    copyApprovedProgram(warnings);
    configureDryOverlapR10(warnings);
    configureMixagemR21C(warnings);
    importPreviousSettings();
    // Mesmo identificador do aplicativo: preservar QSettings e dados da 1.0.
    // A raiz e a pasta onde o EXE foi instalado (C:\Catarina Automação FM por padrao).
    {
        QSettings settings;
        const QDir root(QCoreApplication::applicationDirPath());
        const auto path=catarinaPathFromQt(root.absolutePath());
        if(!catarina::defaults::createDirectories(path))
            warnings<<"Algumas pastas padrão não puderam ser criadas; confira permissões.";
        auto setDefault=[&](const QString& key,const QString& name){
            if(settings.value(key).toString().trimmed().isEmpty())settings.setValue(key,root.filePath(name));
        };
        setDefault("txt/gradeFolder","GRADES");setDefault("txt/mapaFolder","MAPAS");
        setDefault("leitura/pasta","LEITURAS");setDefault("tts_bridge/pasta_audios","TTS");
        // Seed only once: never re-add folders deliberately removed later.
        if(!settings.value("instalacao/pastas_padrao_101",false).toBool()){
            catarina::catalog::FolderRegistry registry;
            catarina::catalog::Catalog catalog;
            std::string error;
            if(registry.load(registeredFoldersFile(),error)&&catalog.load(catalogDataFile(),error)){
                const bool changed=catarina::defaults::seedRegistry(path,registry,catalog);
                const bool foldersSaved=(!changed && std::filesystem::exists(registeredFoldersFile())) || registry.save(registeredFoldersFile(),error);
                const bool catalogSaved=std::filesystem::exists(catalogDataFile()) || catalog.save(catalogDataFile(),error);
                if(foldersSaved&&catalogSaved)settings.setValue("instalacao/pastas_padrao_101",true);
                else warnings<<"Cadastro padrão pendente: "+catarinaText(error);
            }else warnings<<"Cadastro anterior preservado: "+catarinaText(error);
        }
        settings.sync();
    }
    catarina::stampaudio::cleanObsolete();
    catarina::processing::cleanCacheBeforePlayback();
    QApplication::setStyle(QStyleFactory::create("Fusion"));
    app.setFont(QFont("Segoe UI", 10));
    if(!warnings.isEmpty())QMessageBox::warning(nullptr,"Dados anteriores",
        warnings.join("\n")+"\n\nOs cadastros das versoes anteriores nao foram alterados.");
    const QString stateFolder=QDir(lockFolder).filePath("Supervisao");
    QDir().mkpath(stateFolder);
    QJsonObject restartCheckpoint;
    if(interfaceRestart){
        const QFileInfo ticket(app.arguments().at(restartArg+1));
        if(ticket.absolutePath()==QDir(stateFolder).absolutePath()&&
           ticket.fileName().startsWith("REINICIO_INTERFACE_")&&ticket.suffix()=="json"&&!ticket.isSymLink()){
            QFile file(ticket.absoluteFilePath());
            if(file.open(QIODevice::ReadOnly)){
                const auto doc=QJsonDocument::fromJson(file.readAll());file.close();
                QFile::remove(ticket.absoluteFilePath());
                const auto cp=doc.object();
                const auto age=QDateTime::currentMSecsSinceEpoch()-cp.value("unix_ms").toInteger();
                if(doc.isObject()&&age>=0&&age<60000&&cp.value("continuar").toBool()){
                    RemoteAirMixSession probe;
                    const auto name=probe.consumeRestartOperator(cp.value("motor_session").toString(),
                                                               cp.value("operator_grant").toString());
                    restartCheckpoint=cp;
                    restartCheckpoint.remove("operator_grant");restartCheckpoint.remove("operator_proof");
                    if(!name.isEmpty())CatarinaUsers::resumeOperator(name,cp.value("operator_grant").toString(),cp.value("operator_proof").toString());
                }
            }
        }
    }
    CatarinaMenuAppearance menus(&app);
    app.installEventFilter(&menus);
    MainWindow window;
    // Detached Windows processes may inherit an initial show state from
    // the previous process. Apply maximization again after the HWND is shown
    // and the Qt event loop is running, not only before app.exec().
    const auto foreground=[&window]{
        window.setWindowState((window.windowState()&~Qt::WindowMinimized)|Qt::WindowMaximized);
        window.showMaximized();window.raise();window.activateWindow();
#ifdef Q_OS_WIN
        const HWND hwnd=reinterpret_cast<HWND>(window.winId());
        if(IsIconic(hwnd))ShowWindow(hwnd,SW_RESTORE);
        if(!IsZoomed(hwnd))ShowWindow(hwnd,SW_MAXIMIZE);
        SetForegroundWindow(hwnd);
#endif
    };
    const auto reopenMaximized=[&window,foreground]{
        foreground();
        QTimer::singleShot(0,&window,foreground);
        // Bounded retries: check the actual native state rather than stealing
        // focus repeatedly. Never leave an always-on-top window behind.
        const auto retry=[&window,foreground]{
#ifdef Q_OS_WIN
            const HWND hwnd=reinterpret_cast<HWND>(window.winId());
            if(!IsWindowVisible(hwnd)||IsIconic(hwnd)||!IsZoomed(hwnd))foreground();
#else
            if(!window.isVisible()||window.isMinimized()||!window.isMaximized())foreground();
#endif
        };
        QTimer::singleShot(250,&window,retry);
        QTimer::singleShot(750,&window,retry);
    };
    if(interfaceRestart)reopenMaximized();else window.show();
    // Checkpoint atomico para recuperacao supervisionada da execucao.
    // O processo externo so observa o PID e o pulso do event-loop Qt.
    const QString session=QDir(stateFolder).filePath("sessao_"+
        QUuid::createUuid().toString(QUuid::WithoutBraces)+".json");
    const auto writeCheckpoint=[&window,session](const QString& phase){
        QJsonObject data=window.recoveryCheckpoint();
        data.insert("fase",phase);
        data.insert("unix_ms",static_cast<double>(QDateTime::currentMSecsSinceEpoch()));
        QSaveFile file(session);
        if(file.open(QIODevice::WriteOnly)){
            const auto bytes=QJsonDocument(data).toJson(QJsonDocument::Compact);
            if(file.write(bytes)==bytes.size())file.commit();
        }
    };
    window.setInterfaceRestartHandler([&app,stateFolder](const QJsonObject& checkpoint,QString& why){
        const auto ticket=QDir(stateFolder).filePath("REINICIO_INTERFACE_"+
            QUuid::createUuid().toString(QUuid::WithoutBraces)+".json");
        auto cp=checkpoint;cp.insert("fase","ativo");
        cp.insert("unix_ms",static_cast<double>(QDateTime::currentMSecsSinceEpoch()));
        QSaveFile file(ticket);
        if(!file.open(QIODevice::WriteOnly)){why=file.errorString();return false;}
        const auto bytes=QJsonDocument(cp).toJson(QJsonDocument::Compact);
        if(file.write(bytes)!=bytes.size()||!file.commit()){why="Falha ao salvar checkpoint de reinicio";return false;}
        qint64 replacementPid=0;
        QProcess replacement;
        replacement.setProgram(app.applicationFilePath());
        replacement.setArguments({"--motor-ar","--reiniciar-interface",ticket});
        replacement.setWorkingDirectory(QCoreApplication::applicationDirPath());
#ifdef Q_OS_WIN
        replacement.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments* args){
            args->startupInfo->dwFlags|=STARTF_USESHOWWINDOW;
            args->startupInfo->wShowWindow=SW_SHOWMAXIMIZED;
        });
#endif
        if(!replacement.startDetached(&replacementPid)){
            QFile::remove(ticket);why="Falha ao reabrir a interface";return false;
        }
#ifdef Q_OS_WIN
        if(replacementPid>0)AllowSetForegroundWindow(static_cast<DWORD>(replacementPid));
#endif
        return true;
    });
    window.setRecoveryCheckpointWriter([writeCheckpoint]{writeCheckpoint("ativo");});
    writeCheckpoint("ativo");
    QTimer heartbeat;
    heartbeat.setInterval(1000);
    QObject::connect(&heartbeat,&QTimer::timeout,&app,[&]{writeCheckpoint("ativo");});
    heartbeat.start();
    const QString watchdog=QDir(QCoreApplication::applicationDirPath()).filePath("CatarinaSupervisor.exe");
    if(QSettings().value("recuperacao/monitor_ativo",true).toBool() && QFileInfo::exists(watchdog)){
        qint64 watcherPid=0;
        QStringList watchdogArgs{"--watch",QString::number(app.applicationPid()),session,app.applicationFilePath()};
        watchdogArgs<<(app.arguments().contains("--motor-local")?"--motor-local":"--motor-ar");
        if(!QProcess::startDetached(watchdog,watchdogArgs,QCoreApplication::applicationDirPath(),&watcherPid)){
            QMessageBox::warning(&window,"Monitor externo indisponivel",
                "O Catarina abriu normalmente, mas o monitor de recuperacao nao foi iniciado.");
        }
    }
    QObject::connect(&app,&QCoreApplication::aboutToQuit,&app,[&]{
        heartbeat.stop();window.setRecoveryCheckpointWriter({});writeCheckpoint("encerrado");
    });
    QTimer::singleShot(1000,&window,[&window,stateFolder,interfaceRestart,restartCheckpoint,reopenMaximized]{
        if(interfaceRestart){
            if(!restartCheckpoint.isEmpty()){
                // Normally already authenticated. If the grant expired or the
                // password changed, wait for normal login before reattaching.
                auto* resume=new QTimer(&window);resume->setInterval(100);
                QObject::connect(resume,&QTimer::timeout,&window,[&window,resume,restartCheckpoint,reopenMaximized]{
                    if(CatarinaUsers::name().isEmpty())return;
                    resume->stop();resume->deleteLater();
                    window.offerRecoveryCheckpoint(restartCheckpoint,"Reinicio solicitado pelo operador");
                    reopenMaximized();
                });resume->start();
            }
            return;
        }
        const QString failure=QDir(stateFolder).filePath("RECUPERACAO_ULTIMA_FALHA.json");
        QFile file(failure);
        if(file.open(QIODevice::ReadOnly)){
            const auto doc=QJsonDocument::fromJson(file.readAll());
            file.close();
            QFile::remove(failure);
            if(doc.isObject()){
                const auto notice=doc.object();
                const auto cp=notice.value("checkpoint").toObject();
                window.offerRecoveryCheckpoint(cp,notice.value("motivo").toString());
            }
        }
        if(QSettings().value("recuperacao/precisa_conferir_audio",false).toBool()){
            QMessageBox::warning(&window,"Apos recuperacao de backup",
                "Os dados foram restaurados. Verifique as pastas do Acervo, as placas AR,"
                " PRÉ e botoes, os volumes e os marcadores ANTES de transmitir.");
            QSettings().setValue("recuperacao/precisa_conferir_audio",false);
        }
    });
    return app.exec();
}
