#!/usr/bin/env python3
"""Candidate 1.0.15: A/B recorded voices; isolate directory traversal from GUI.
Do not change TTS generation or playback engine. Fail closed on unexpected source."""
from pathlib import Path
import sys
root=Path(sys.argv[1])
def edit(rel,pairs):
    p=root/rel
    s=p.read_text(encoding="utf-8")
    for a,b in pairs:
        if s.count(a)!=1:
            raise SystemExit(f"{rel}: expected one anchor, got {s.count(a)}: {a[:180]!r}")
        s=s.replace(a,b,1)
    p.write_text(s,encoding="utf-8")

edit("src/core/radio_programs.cpp",[
('''        // Bloco iniciou em alguma posicao, ou e historico: nao inserir nem
        // no final. Essa regra e mais rigorosa que isProtected por item.''',
'''        // Preserve every aired item. A can only enter a future block.
        // B may append to the current block while its end is still pending.
        // Timeline::insertItem also protects the already committed audio queue.'''),
('''                if(block.id==now->id){blocked=!reached||block.id==*current;break;}''',
'''                if(block.id==now->id){
                    blocked=!reached||(current&&block.id==*current&&c.spec.position!='B');
                    break;
                }'''),
('''        if(blocked){++report.protectedBlocks;continue;}
        Item fresh;''',
'''        if(blocked){++report.protectedBlocks;continue;}
        // Renaming a recording must not create a second A/B in an occupied slot.
        const bool slotOccupied=std::any_of(now->items.begin(),now->items.end(),[&](const Item& i){
            if(i.code!="AUTOLOC")return false;
            const auto previous=parseScheduledFilename(i.title);
            return previous&&previous->position==c.spec.position;
        });
        if(slotOccupied){
            ++report.conflicts;report.diagnostics.push_back("Slot A/B ja ocupado: "+c.file.filename);continue;
        }
        Item fresh;''')
])
edit("src/ui/mainwindow.hpp",[
('''    QTimer* automaticVoicesTimer_ = nullptr;''',
'''    QTimer* automaticVoicesTimer_ = nullptr;
    bool automaticVoiceScanRunning_ = false;
    QString automaticVoiceLastIssue_;''')
])
p=root/"src/ui/mainwindow.cpp"
s=p.read_text(encoding="utf-8")
# Do not silently route AUTOLOC through unrelated global TTS bed settings.
a=s.index("std::optional<catarina::radio::Program> MainWindow::radioProgramForItem")
b=s.index("int MainWindow::backgroundIntroForItem",a)
part=s[a:b]
old="        if(item.type==ItemType::Tts){"
assert part.count(old)==1
part=part.replace(old,'        if(item.type==ItemType::Tts && item.code!="AUTOLOC"){',1)
s=s[:a]+part+s[b:]
a=s.index("void MainWindow::scanAutomaticVoices(bool manual){")
b=s.index("void MainWindow::repairStoppedVinhetaReferences()",a)
old=s[a:b]
start=old.index("    // IDs ja importados")
tail=old[start:old.rfind("}")]
# Keep the existing save and queue reconciliation path. Allow only B in the active
# block through the sealed-block filter. All prior blocks remain protected.
anchor='''            const int month=std::stoi(block.date.substr(5,2));'''
assert tail.count(anchor)==1
tail=tail.replace(anchor,'''            const auto current=timeline_.currentBlockId();
            if(spec->position=='B' && timeline_.hasStarted() && current && block.id==*current)
                continue;
            const int month=std::stoi(block.date.substr(5,2));''',1)
# Make automatic rejection visible without filling the log every seven seconds.
anchor='''    if(result.conflicts || (manual && (result.unassigned || result.protectedBlocks))){'''
assert tail.count(anchor)==1
tail=tail.replace(anchor,'''    if(!manual){
        QStringList relevant;
        for(const auto& issue:result.diagnostics){
            if(relevant.size()>=8)break;
            relevant<<QString::fromStdString(issue);
        }
        const QString summary=(result.conflicts||result.unassigned||result.protectedBlocks)
            ?QString("Sem bloco=%1 | protegidas=%2 | conflitos=%3 | %4")
                .arg(result.unassigned).arg(result.protectedBlocks).arg(result.conflicts)
                .arg(relevant.join(" | ")):QString();
        if(!summary.isEmpty()&&summary!=automaticVoiceLastIssue_)
            appendOccurrence("LOCUCOES_DIAGNOSTICO",summary);
        automaticVoiceLastIssue_=summary;
    }
    if(result.conflicts || (manual && (result.unassigned || result.protectedBlocks))){''',1)
tail=tail.replace('''        else if(result.conflicts)appendOccurrence("LOCUCOES_CONFLITO",issues.join(" | "));''','''        // Automatic conflicts are recorded once above.''')
new='''void MainWindow::scanAutomaticVoices(bool manual){
    if(automaticVoiceScanRunning_ || loading_ || unsavedChanges_ || transitioning_ ||
       timeline_.blocks().empty()){
        if(manual)statusLabel_->setText("LOCUCOES A/B: verificacao ocupada; tente novamente.");
        return;
    }
    // Only copy lightweight settings on the UI thread. All filesystem traversal,
    // metadata reads and canonicalization run off-thread. One worker at a time.
    const QString folder=radioAutomaticVoiceFolder();
    const auto registryPath=registeredFoldersFile();
    const QString standard=QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("LOCUÇÕES"));
    const auto previous=automaticVoiceObservation_;
    struct VoiceScanResult {
        QHash<QString,QPair<qint64,QDateTime>> observed;
        std::vector<catarina::radio::VoiceFile> available;
        bool accessible=false;
    };
    automaticVoiceScanRunning_=true;
    auto* watcher=new QFutureWatcher<VoiceScanResult>(this);
    connect(watcher,&QFutureWatcherBase::finished,this,[this,watcher,manual,folder]{
        automaticVoiceScanRunning_=false;
        VoiceScanResult scan;
        try{scan=watcher->result();}
        catch(...){
            watcher->deleteLater();
            if(automaticVoiceLastIssue_!="FALHA DE LEITURA"){
                appendOccurrence("LOCUCOES_WORKER_FALHA","Leitura em segundo plano falhou; fila preservada.");
                automaticVoiceLastIssue_="FALHA DE LEITURA";
            }
            return;
        }
        watcher->deleteLater();
        if(folder!=radioAutomaticVoiceFolder())return;
        if(!scan.accessible){
            if(automaticVoiceLastIssue_!="PASTA INDISPONIVEL"){
                appendOccurrence("LOCUCOES_PASTA","Nenhuma pasta de locucoes acessivel.");
                automaticVoiceLastIssue_="PASTA INDISPONIVEL";
            }
            if(manual)statusLabel_->setText("LOCUCOES A/B: nenhuma pasta acessivel.");
            return;
        }
        automaticVoiceObservation_=std::move(scan.observed);
        if(loading_||unsavedChanges_||transitioning_||timeline_.blocks().empty())return;
        auto& available=scan.available;
        if(available.empty()){
            if(manual)statusLabel_->setText("LOCUCOES A/B: aguarde a segunda verificacao dos arquivos.");
            return;
        }
        catarina::performance::Scope monitorScope(performanceMonitor_,catarina::performance::Operation::Voices,!manual);
'''+ "\n".join("    "+line if line else line for line in tail.splitlines())+'''
    });
    watcher->setFuture(QtConcurrent::run([folder,registryPath,standard,previous]{
        VoiceScanResult scan;
        QStringList roots;
        if(!folder.isEmpty())roots<<folder;
        catarina::catalog::FolderRegistry registry;
        std::string error;
        if(registry.load(registryPath,error)){
            for(const auto& entry:registry.folders()){
                const QString category=QString::fromStdString(entry.category).toCaseFolded();
                if(category.contains("locu"))roots<<QString::fromStdString(entry.path);
            }
        }
        roots<<standard;
        QSet<QString> seenRoots;
        const auto now=QDateTime::currentDateTime();
        for(const auto& root:roots){
            const QFileInfo rootInfo(root);
            if(!rootInfo.isDir()||!rootInfo.isReadable())continue;
            const QString canonicalRoot=rootInfo.canonicalFilePath();
            if(canonicalRoot.isEmpty())continue;
            const QString rootKey=QDir::cleanPath(canonicalRoot).toCaseFolded();
            if(seenRoots.contains(rootKey))continue;
            seenRoots.insert(rootKey);
            scan.accessible=true;
            QDirIterator it(canonicalRoot,QDir::Files|QDir::NoDotAndDotDot,QDirIterator::Subdirectories);
            while(it.hasNext()){
                const QFileInfo info(it.next());
                if(!catarina::radio::parseScheduledFilename(info.fileName().toStdString()))continue;
                if(!info.isFile()||info.isSymLink()||!info.isReadable()||info.size()<=0||
                   info.size()>512LL*1024*1024)continue;
                const QString canonical=info.canonicalFilePath();
                if(canonical.isEmpty())continue;
                const QString key=QDir::cleanPath(canonical).toCaseFolded();
                if(scan.observed.contains(key))continue;
                const QPair<qint64,QDateTime> stamp{info.size(),info.lastModified()};
                scan.observed.insert(key,stamp);
                if(previous.contains(key)&&previous.value(key)==stamp&&
                   info.lastModified().msecsTo(now)>=3000)
                    scan.available.push_back({canonical.toStdString(),info.fileName().toStdString()});
            }
        }
        return scan;
    }));
}

'''
s=s[:a]+new+s[b:]
s=s.replace("Importa arquivos estaveis nos blocos ainda nao iniciados",
            "Importa A nos blocos futuros e B tambem no bloco atual, se ainda possivel")
p.write_text(s,encoding="utf-8")

# Keep original tests and add targeted regression for B while the block plays.
edit("tests/radio_programs_r21z16_tests.cpp",[
('''    check(t.current()->code=="001","NO AR preservado");''',
'''    check(t.current()->code=="001","NO AR preservado");
    const std::vector<VoiceFile> lateB={{"C:/LOC/22111440B.mp3","22111440B.mp3"}};
    const auto playingId=t.current()->id;
    r=insertScheduledVoices(t,lateB,"2026-11-22");
    check(r.inserted==1 && t.blocks()[0].items.back().title=="22111440B.mp3","B entra no bloco atual");
    check(t.current()->id==playingId,"B nao muda o NO AR");
    check(insertScheduledVoices(t,lateB,"2026-11-22").alreadyPresent==1,"B nao duplica");
    check(insertScheduledVoices(t,{{"C:/LOC/22111440B_Nova.mp3","22111440B_Nova.mp3"}},"2026-11-22").conflicts==1,"Nao duplica slot com outro nome");
    check(t.next(),"avanca para B");
    check(t.next(),"avanca para proximo bloco");
    check(!insertScheduledVoices(t,{{"C:/LOC/22111440A_Nova.mp3","22111440A_Nova.mp3"}},"2026-11-22").inserted,"historico intacto");''')
])
# Retain distinct evidence from watchdog restarts instead of only the last notice.
edit("src/ui/watchdog_main.cpp",[
('''OpenProcess(SYNCHRONIZE|PROCESS_TERMINATE,FALSE,''','''OpenProcess(SYNCHRONIZE|PROCESS_TERMINATE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,'''),
(''' QString reason;
 for(;;){''',
''' QString reason;
 DWORD exitCode=0;
 for(;;){'''),
('''   if(signal==WAIT_OBJECT_0){crashed=true;reason="encerramento inesperado";break;}''',
'''   if(signal==WAIT_OBJECT_0){
     GetExitCodeProcess(proc,&exitCode);
     crashed=true;reason="encerramento inesperado";break;
   }'''),
('''     crashed=true;reason="interface sem resposta por mais de 45 segundos";break;''',
'''     GetExitCodeProcess(proc,&exitCode);
     crashed=true;reason="interface sem resposta por mais de 45 segundos";break;'''),
(''' writeJson(failure,{{"quando",QDateTime::currentDateTime().toString(Qt::ISODate)},
    {"motivo",reason},{"checkpoint",checkpoint},
    {"reinicio_automatico",allowed}});''',
''' const QJsonObject report{{"quando",QDateTime::currentDateTime().toString(Qt::ISODate)},
    {"motivo",reason},{"checkpoint",checkpoint},
    {"codigo_saida",QString("0x%1").arg(static_cast<qulonglong>(exitCode),8,16,QLatin1Char('0'))},
    {"reinicio_automatico",allowed}};
 writeJson(failure,report);
 writeJson(QDir(stateDir).filePath("FALHA_"+QString::number(now)+".json"),report);
 // The startup notice may be consumed; retain dated evidence for diagnosis.
''')
])
for rel in ("CMakeLists.txt","src/ui/main.cpp","src/ui/mainwindow.cpp","src/ui/performance_monitor_dialog.hpp","src/ui/txtpreviewdialog.cpp","src/ui/acervodialog.cpp","src/ui/markerdialog.cpp"):
    p=root/rel
    if p.is_file():
        s=p.read_text(encoding="utf-8").replace("1.0.14","1.0.15")
        p.write_text(s,encoding="utf-8")
print("Patch 1.0.15: A/B, trilha por programa, scanner em worker e diagnostico persistente.")
