#!/usr/bin/env python3
"""1.0.17 incremental implementation: supervised restart and MAPA TTS insertion.
Apply after 107..116 patches. Not a complete independent engine or a release.
Fail closed if expected code differs.
"""
from pathlib import Path
import sys
import re

root = Path(sys.argv[1])
changes = {}

def load(rel):
    return changes.get(rel, (root / rel).read_text(encoding="utf-8"))

def replace_once(s, before, after):
    if s.count(before) != 1:
        raise RuntimeError("Unexpected anchor: " + before[:160])
    return s.replace(before, after, 1)

def section(s, start, end, transform):
    i = s.index(start)
    j = s.index(end, i + len(start))
    return s[:i] + transform(s[i:j]) + s[j:]

h = "src/ui/mainwindow.hpp"
s = load(h)
s = replace_once(s, "QJsonObject recoveryCheckpoint() const;",
    """QJsonObject recoveryCheckpoint() const;
    void setRecoveryCheckpointWriter(std::function<void()> writer) {
        recoveryCheckpointWriter_ = writer;
    }""")
s = replace_once(s, "bool recoveryReady_ = false;",
    """bool recoveryReady_ = false;
    bool recoveryHold_ = false;
    std::function<void()> recoveryCheckpointWriter_;""")
s = "#include <functional>\n" + s
changes[h] = s

p = "src/ui/mainwindow.cpp"
s = load(p)
s = replace_once(s, 'return QJsonObject{{"em_ar",playing},',
    '''return QJsonObject{{"em_ar",playing},
        {"continuar",timeline_.hasStarted() && !recoveryHold_ &&
                     !manuallyPaused_ && !programmedPause_},''')

# The old recovery UI deliberately stopped before playback and required two
# confirmations. Use the verified successor (never replay a possibly aired ad
# in this first increment). Preserve the old generation/date/adjacency checks.
start = "void MainWindow::offerRecoveryCheckpoint("
end = "void MainWindow::positionAndPlay("
s = section(s, start, end, lambda old: r'''void MainWindow::offerRecoveryCheckpoint(const QJsonObject& checkpoint,const QString& reason){
    if(!QCoreApplication::arguments().contains("--apos-falha-supervisionada") ||
       checkpoint.value("fase").toString()!="ativo" ||
       !checkpoint.value("continuar").toBool(false) || timeline_.hasStarted())return;

    const QString previous=checkpoint.value("item_atual").toString();
    const QString next=checkpoint.value("proximo_item").toString();
    const QString generation=checkpoint.value("geracao").toString();
    const auto today=toStd(QDate::currentDate().toString("yyyy-MM-dd"));
    const auto nextId=toStd(next);
    const auto rejected=[&](const QString& why){
        appendOccurrence("RECUPERACAO_BLOQUEADA",reason+" | "+why);
        statusLabel_->setText("RECUPERACAO: "+why);
    };
    if(!arRouteReady()){
        rejected("saida AR indisponivel ou nao confirmada");return;
    }
    const bool nextToday=!next.isEmpty() && std::any_of(timeline_.blocks().begin(),
        timeline_.blocks().end(),[&](const auto& b){
            return b.date==today && std::any_of(b.items.begin(),b.items.end(),
                [&](const auto& i){return i.id==nextId;});
        });
    const bool valid=nextToday && generation==dailyGeneration_ &&
        catarina::recovery::verifiedFollowingItem(timeline_,toStd(previous),nextId);
    if(!valid||!timeline_.startFromBeginning()){
        rejected("checkpoint nao corresponde a programacao de hoje");return;
    }
    int count=0;
    while(timeline_.current() && toQt(timeline_.current()->id)!=next && count++<100000){
        if(!timeline_.next())break;
    }
    if(!timeline_.current()||toQt(timeline_.current()->id)!=next){
        timeline_.stop();refreshPlaylist();refreshNowPlaying();
        rejected("nao foi possivel posicionar o proximo item");return;
    }
    recoveryReady_=false;
    recoveryHold_=false;
    if(scanningDurations_)finishDurationScan("recuperacao supervisionada do AR");
    appendOccurrence("RECUPERACAO_AUTOMATICA",reason+" | "+previous+" -> "+next);
    refreshPlaylist();refreshNowPlaying();
    // Uses the existing playback path, including date and hard-start checks.
    playCurrentOrSkip(QDate::currentDate().toString("yyyy-MM-dd"));
}

''')
s = replace_once(s, "void MainWindow::stopOnAir() {",
    """void MainWindow::stopOnAir() {
    // Commit the deliberate STOP before touching the decoder: if stopping
    // itself triggers a crash, a stale playing checkpoint must not restart AR.
    recoveryHold_=true;
    if(recoveryCheckpointWriter_)recoveryCheckpointWriter_();""")
s = replace_once(s, "void MainWindow::playCurrentOrSkip(const QString& initialDate) {",
    "void MainWindow::playCurrentOrSkip(const QString& initialDate) {")
# Clear stop hold only after the existing device guard, and write the new
# intention before asynchronous playback begins. Fixed and programmed-pause
# logic below is unchanged.
def play_section(part):
    anchor = '    manuallyPaused_ = false;'
    return replace_once(part, anchor, anchor + """
    recoveryHold_=false;
    if(recoveryCheckpointWriter_)recoveryCheckpointWriter_();""")
s = section(s, "void MainWindow::playCurrentOrSkip(", "void MainWindow::stopOnAir(", play_section)

# The normal PLAY path may choose the mix engine directly instead of
# playCurrentOrSkip, so clear the hold after existing permission/device guards.
def position_section(part):
    anchor = '    if(scanningDurations_)finishDurationScan("varredura cancelada para iniciar o AR");'
    return replace_once(part, anchor, "    recoveryHold_=false;\n" + anchor)
# Replace a globally unique anchor within positionAndPlay.
s = replace_once(s, '    if(scanningDurations_)finishDurationScan("varredura cancelada para iniciar o AR");',
    '    recoveryHold_=false;\n    if(scanningDurations_)finishDurationScan("varredura cancelada para iniciar o AR");')
# Every explicit pause/resume assignment in togglePause also updates the disk
# checkpoint immediately, rather than waiting for the periodic pulse.
i = s.index("void MainWindow::togglePause() {")
j = s.index("\nvoid MainWindow::", i + 1)
part = s[i:j]
part, count = re.subn(r'\bmanuallyPaused_\s*=\s*(true|false);',
    lambda m: m.group(0) + 'if(recoveryCheckpointWriter_)recoveryCheckpointWriter_();', part)
if count < 2:
    raise RuntimeError("Pause anchors not found")
s = s[:i] + part + s[j:]

# Direct insertion already uses stable occurrence IDs, generation modes,
# savePlan(), and the generic TTS scan. Remove only its explicit MAPA rejection.
def insert_map(part):
    part, n = re.subn(
        r'if\(block==timeline_\.blocks\(\)\.end\(\)\|\|block->type!=BlockType::Musical\)\s*\{\s*'
        r'QMessageBox::warning\(this,"GRADE TTS","Insira comandos TTS nos blocos MUSICAIS da GRADE\."\);return;\s*\}',
        '''if(block==timeline_.blocks().end() ||
       (block->type!=BlockType::Musical && block->type!=BlockType::Commercial)){
        QMessageBox::warning(this,"TTS","Selecione um bloco da GRADE ou do MAPA.");return;
    }
    const QString destination=block->type==BlockType::Commercial?"MAPA":"GRADE";''', part)
    if n != 1:
        raise RuntimeError("TTS MAPA restriction not found")
    part = replace_once(part, 'choice.setWindowTitle("Comando TTS na GRADE");',
        'choice.setWindowTitle("Comando TTS no bloco "+destination);')
    part = replace_once(part, '"Automatico gera a voz assim que o atalho entrar na GRADE. Manual espera seu comando."',
        '"Automatico gera a voz assim que o atalho entrar na programacao. Manual espera seu comando."')
    part = replace_once(part, '"Falha ao salvar a GRADE. Insercao revertida."',
        '"Falha ao salvar a programacao. Insercao revertida."')
    return part
i=s.index("void MainWindow::insertTtsCommand(")
j=s.index("\nvoid MainWindow::",i+1)
s=s[:i]+insert_map(s[i:j])+s[j:]
changes[p] = s

p = "src/ui/main.cpp"
s=load(p)
s=replace_once(s, '    // Checkpoint de observacao: nunca reinicia audio automaticamente.',
    '    // Checkpoint atomico para recuperacao supervisionada da execucao.')
s=replace_once(s, '    writeCheckpoint("ativo");\n    QTimer heartbeat;',
    '''    window.setRecoveryCheckpointWriter([writeCheckpoint]{writeCheckpoint("ativo");});
    writeCheckpoint("ativo");
    QTimer heartbeat;''')
# Patch 1.0.12 already reduces the heartbeat to 1000 ms.
if s.count('    heartbeat.setInterval(1000);') == 1 and '    heartbeat.setInterval(5000);' not in s:
    pass
else:
    s=replace_once(s, '    heartbeat.setInterval(5000);', '    heartbeat.setInterval(1000);')
s=replace_once(s, '        heartbeat.stop();writeCheckpoint("encerrado");',
    '        heartbeat.stop();window.setRecoveryCheckpointWriter({});writeCheckpoint("encerrado");')
s=replace_once(s, '    QTimer::singleShot(9000,&window,[&window,stateFolder]{',
    '    QTimer::singleShot(1000,&window,[&window,stateFolder]{')
changes[p]=s

# TXT MAPA: reuse the same stable per-occurrence TTS path as GRADE.
# Commercial codes keep precedence, including unavailable/out-of-validity
# pieces, so a collision cannot silently replace a commercial with speech.
p = "src/core/plan_staging.cpp"
s = load(p)
s = replace_once(s, '''            if(block.source=="GRADE" && !ttsAudioFolder.empty() &&
               catarina::ttsbridge::validCode(token.token)){''',
'''            bool commercialTtsCollision=false;
            if(block.source=="MAPA" && catarina::ttsbridge::validCode(token.token)){
                for(const auto* record:catalog.byCode(token.token))
                    if(record->category=="COMERCIAL"){commercialTtsCollision=true;break;}
                if(registry){
                    if(const auto* folder=registry->byCode(token.token))
                        commercialTtsCollision= commercialTtsCollision || folder->category=="COMERCIAL";
                }
            }
            if((block.source=="GRADE" || (block.source=="MAPA" && !commercialTtsCollision)) &&
               !ttsAudioFolder.empty() && catarina::ttsbridge::validCode(token.token)){''')
changes[p]=s

p = "tests/tts_staging_test.cpp"
s = load(p)
s = replace_once(s, '''    txt.blocks[0].source="MAPA";
    auto notMapped=catarina::staging::prepare(txt,catalog,journal,nullptr,false,"/tmp/tts_bridge");
    assert(notMapped.ready() && notMapped.timeline.blocks()[0].items[0].type!=catarina::ItemType::Tts);
    std::cout<<"OK: token de TXT gera ocorrencia TTS valida sem audio falso, MAPA isolado''',
'''    auto mapa=b;
    mapa.source="MAPA";mapa.id="MAPA|2026-11-24|300";
    mapa.codes="C001 TTS_AC_01 TTS_AC_01 C002";
    txt.blocks.push_back(mapa);
    const auto both=catarina::staging::prepare(txt,catalog,journal,nullptr,false,"/tmp/tts_bridge");
    assert(both.ready() && both.itemCount==5);
    const auto& mapBlock=both.timeline.blocks()[0];
    assert(mapBlock.type==catarina::BlockType::Commercial);
    assert(mapBlock.items[0].code=="C001" && mapBlock.items[3].code=="C002");
    assert(mapBlock.items[1].type==catarina::ItemType::Tts);
    assert(mapBlock.items[2].type==catarina::ItemType::Tts);
    assert(mapBlock.items[1].id!=mapBlock.items[2].id);
    assert(mapBlock.items[1].path!=mapBlock.items[2].path);
    assert(mapBlock.items[1].path!=i.path);
    const auto again=catarina::staging::prepare(txt,catalog,journal,nullptr,false,"/tmp/tts_bridge");
    assert(again.ready() && again.timeline.blocks()[0].items[1].path==mapBlock.items[1].path);
    std::cout<<"OK: token TTS na GRADE e MAPA, ordem comercial e identidade por ocorrencia''')
changes[p]=s

# Write only after all expected anchors are validated.
for rel, content in changes.items():
    (root/rel).write_text(content,encoding="utf-8")
print("1.0.17 incremento aplicado: retomada supervisionada pelo sucessor verificado + insercao TTS no MAPA. Inclui staging TXT MAPA; motor independente e homologacao ainda pendentes.")
