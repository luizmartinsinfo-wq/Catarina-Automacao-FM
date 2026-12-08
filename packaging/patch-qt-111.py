#!/usr/bin/env python3
# Apply only after patches 107-110. Fail closed on an unexpected source.
from pathlib import Path
import sys
root=Path(sys.argv[1])
def edit(rel, pairs):
    p=root/rel
    t=p.read_text(encoding="utf-8")
    for a,b in pairs:
        if t.count(a)!=1:
            raise SystemExit(f"{rel}: expected exactly one anchor: {a[:100]!r} ({t.count(a)})")
        t=t.replace(a,b,1)
    p.write_text(t,encoding="utf-8")

edit("src/core/timeline.hpp",[
("    bool updateItemDuration(const std::string& itemId, int seconds);",
"""    bool updateItemDuration(const std::string& itemId, int seconds);
    bool publishFutureTtsPath(const std::string& itemId,const std::string& previousPath,
                              const std::string& newPath,int seconds);""")])
edit("src/core/timeline.cpp",[
("bool Timeline::updateItemDuration(const std::string& id, int seconds) {",
"""bool Timeline::publishFutureTtsPath(const std::string& id,const std::string& previousPath,
                                    const std::string& newPath,int seconds) {
    const auto pos=itemPosition(id);
    if(!pos||isProtected(*pos)||newPath.empty()||seconds<0)return false;
    const auto& old=blocks_[pos->block].items[pos->item];
    if(old.type!=ItemType::Tts||old.path!=previousPath)return false;
    auto items=blocks_[pos->block].items;
    items[pos->item].path=newPath;
    items[pos->item].durationSeconds=seconds;
    return commitLocalItems(pos->block,std::move(items));
}

bool Timeline::updateItemDuration(const std::string& id, int seconds) {""")])
edit("src/ui/mainwindow.hpp",[
("    void showTtsDetails(const std::string& occurrenceId);",
"""    void showTtsDetails(const std::string& occurrenceId);
    void importTtsAudio(const std::string& occurrenceId);
    bool publishTtsRevision(const catarina::Item& staged,const QString& originalPath);""")])
edit("src/ui/mainwindow.cpp",[
('    const bool permanent=jobObject.value("validadeAudio").toString("diario")=="permanente";',
'''    const bool permanent=jobObject.value("validadeAudio").toString("diario")=="permanente";
    const bool dynamicHour=jobObject.value("isHour").toBool();
    if(jobObject.value("occurrenceId").toString()!=toQt(item.id) ||
       QDir::cleanPath(jobObject.value("outputPath").toString())!=QDir::cleanPath(path))
        return "Pedido TTS pertence a outra ocorrencia ou destino.";
    if(metaObject.value("commandId").toString()!=jobObject.value("commandId").toString())
        return "Manifesto pertence a outro comando.";
    if(metaObject.contains("occurrenceId") && metaObject.value("occurrenceId").toString()!=toQt(item.id))
        return "Manifesto pertence a outra ocorrencia.";
    if(jobObject.contains("code") && jobObject.value("code").toString()!=toQt(item.code))
        return "Pedido pertence a outro codigo TTS.";
    QString scheduledDay;
    for(const auto& block:timeline_.blocks()){
        for(const auto& candidate:block.items)if(candidate.id==item.id){scheduledDay=toQt(block.date);break;}
        if(!scheduledDay.isEmpty())break;
    }
    if(!permanent&&!dynamicHour){
        if(scheduledDay.isEmpty()||jobObject.value("dataReferencia").toString()!=scheduledDay)
            return "Locucao pertence a outra data da GRADE.";
        const auto target=QDate::fromString(scheduledDay,"yyyy-MM-dd");
        const auto correct=QLocale(QLocale::Portuguese,QLocale::Brazil)
            .toString(target,"dddd, d 'de' MMMM 'de' yyyy");
        if(!target.isValid()||jobObject.value("context").toObject().value("DATA_ATUAL").toString()!=correct)
            return "Data usada na geracao anterior incorreta. Atualize ou substitua manualmente.";
    }
    if(metaObject.contains("dataReferencia")&&
       metaObject.value("dataReferencia")!=jobObject.value("dataReferencia"))
        return "Manifesto pertence a outra data.";
    // A locucao comum publicada e imutavel. O cadastro atual so interessa
    // para uma nova geracao. Hora Certa continua sendo dinamica.'''),
('    if(!ttsShortcuts_)return "Botoneira TTS ainda nao carregada.";',
'''    const QString expected=jobObject.value("signature").toString();
    if(expected.size()!=64)return "Pedido TTS sem assinatura de 64 caracteres.";
    if(dynamicHour){
    if(!ttsShortcuts_)return "Botoneira TTS ainda nao carregada.";'''),
('    const QString expected=jobObject.value("signature").toString();\n    if(expected.size()!=64)return "Pedido TTS sem assinatura de 64 caracteres.";\n    if(expected!=currentSignature)return "Atalho, locutor, programa ou modelo mudou desde o ultimo pedido. Gere novamente."; ',
'    if(expected!=currentSignature)return "Atalho, locutor, programa ou modelo mudou desde o ultimo pedido. Gere novamente.";\n    }') if False else
('    const QString expected=jobObject.value("signature").toString();\n    if(expected.size()!=64)return "Pedido TTS sem assinatura de 64 caracteres.";\n    if(expected!=currentSignature)return "Atalho, locutor, programa ou modelo mudou desde o ultimo pedido. Gere novamente.";',
'''    if(expected!=currentSignature)return "Atalho, locutor, programa ou modelo mudou desde o ultimo pedido. Gere novamente.";
    }'''),
("void MainWindow::showTtsDetails(const std::string& occurrenceId){",
'''// Every operator replacement is a new immutable WAV/job/manifest trio.
static QString newTtsRevisionPath(const catarina::Item& item){
    const auto old=toQt(item.path);
    const auto base=QString::fromStdString(catarina::ttsbridge::hashUid(item.id));
    return QDir(QFileInfo(old).absolutePath()).filePath(
        "TTS_"+base+"_"+QUuid::createUuid().toString(QUuid::WithoutBraces)+
        (old.endsWith(".manual.wav",Qt::CaseInsensitive)?".manual.wav":".wav"));
}

// WAV PCM import: verify actual RIFF chunks, format and length, not just the suffix.
static int ttsPcmSeconds(const QByteArray& bytes){
    if(bytes.size()<44||bytes.left(4)!="RIFF"||bytes.mid(8,4)!="WAVE")return 0;
    auto u=[&](qsizetype p,int n)->quint32{
        quint32 v=0;for(int i=0;i<n;++i)v|=quint32(static_cast<unsigned char>(bytes.at(p+i)))<<(8*i);
        return v;
    };
    if(quint64(u(4,4))+8!=quint64(bytes.size()))return 0;
    quint32 rate=0,frame=0,data=0;bool fmt=false,foundData=false;
    for(qsizetype p=12;p+8<=bytes.size();){
        const auto tag=bytes.mid(p,4);
        const quint32 len=u(p+4,4);
        const quint64 next=quint64(p)+8+len+(len&1);
        if(next>quint64(bytes.size()))return 0;
        if(tag=="fmt "){
            if(fmt||len<16||u(p+8,2)!=1)return 0;
            const auto channels=u(p+10,2),hz=u(p+12,4),bits=u(p+22,2);
            rate=u(p+16,4);frame=u(p+20,2);
            if(channels<1||channels>2||hz<8000||hz>192000||
               (bits!=8&&bits!=16&&bits!=24&&bits!=32)||
               frame!=channels*bits/8||rate!=hz*frame)return 0;
            fmt=true;
        }else if(tag=="data"){
            if(foundData)return 0;data=len;foundData=true;
        }
        p=qsizetype(next);
    }
    if(!fmt||!foundData||!data||!frame||data%frame||!rate)return 0;
    return int((quint64(data)+rate-1)/rate);
}
static bool saveTtsRevisionFile(const QString& path,const QByteArray& bytes){
    QSaveFile f(path);
    if(!f.open(QIODevice::WriteOnly))return false;
    if(f.write(bytes)!=bytes.size()){f.cancelWriting();return false;}
    return f.commit();
}

bool MainWindow::publishTtsRevision(const catarina::Item& staged,const QString& originalPath){
    if(loading_||unsavedChanges_||!ttsItemReady(staged,false))return false;
    const auto previous=timeline_;
    if(!timeline_.publishFutureTtsPath(staged.id,toStd(originalPath),staged.path,staged.durationSeconds))return false;
    if(!savePlan(true)){timeline_=previous;return false;}
    if(airMix_&&airMix_->active()){
        QString issue;if(!airMix_->refreshFuture(issue))appendOccurrence("TTS_PRE_CARGA",issue);
    }
    refreshPlaylist();
    return true;
}

void MainWindow::importTtsAudio(const std::string& occurrenceId){
    if(!CatarinaUsers::mayTts()||!requireAdmin()||!ttsShortcuts_||!ttsWorker_||
       ttsWorker_->running(toQt(occurrenceId)))return;
    const QString source=QFileDialog::getOpenFileName(this,"Substituir locucao por WAV PCM",QDir::homePath(),"WAV PCM (*.wav)");
    if(source.isEmpty())return;
    QFile f(source);
    if(!f.open(QIODevice::ReadOnly)||f.size()>100*1024*1024){
        QMessageBox::warning(this,"TTS","WAV inacessivel ou maior que 100 MB.");return;
    }
    const auto bytes=f.readAll();f.close();
    const int seconds=ttsPcmSeconds(bytes);
    if(seconds<=0){
        QMessageBox::warning(this,"TTS","WAV PCM invalido ou incompleto. Exporte em WAV PCM mono ou estereo.");return;
    }
    for(const auto& block:timeline_.blocks())for(const auto& item:block.items){
        if(item.id!=occurrenceId||item.type!=ItemType::Tts)continue;
        const auto date=QDate::fromString(toQt(block.date),"yyyy-MM-dd");
        TtsShortcuts::Entry entry;
        if(!date.isValid()||date<QDate::currentDate()||
           !ttsShortcuts_->byCode(toQt(item.code),entry)||entry.isHour||
           ttsWorker_->running(toQt(occurrenceId))){
            QMessageBox::warning(this,"TTS","Somente locucao comum futura, sem geracao ativa.");return;
        }
        const QString original=toQt(item.path),out=newTtsRevisionPath(item);
        const auto day=date.toString("yyyy-MM-dd");
        const QString signature=QString::fromLatin1(QCryptographicHash::hash(
            out.toUtf8(),QCryptographicHash::Sha256).toHex());
        const auto spokenDay=QLocale(QLocale::Portuguese,QLocale::Brazil).toString(date,"dddd, d 'de' MMMM 'de' yyyy");
        const QJsonObject context{{"DATA_ISO",day},{"DATA_ATUAL",spokenDay}};
        const QJsonObject job{{"commandId",entry.id},{"occurrenceId",toQt(item.id)},{"code",toQt(item.code)},
            {"outputPath",out},{"signature",signature},{"context",context},{"validadeAudio","diario"},
            {"dataReferencia",day},{"isHour",false},{"manualImport",true}};
        const QJsonObject manifest{{"commandId",entry.id},{"occurrenceId",toQt(item.id)},{"dataReferencia",day},
            {"signature",signature},{"generatedAt",QDateTime::currentDateTimeUtc().toString(Qt::ISODate)},
            {"text",""},{"manualImport",true},{"sourceFile",QFileInfo(source).fileName()},
            {"audioSha256",QString::fromLatin1(QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex())}};
        catarina::Item staged=item;staged.path=toStd(out);staged.durationSeconds=seconds;
        if(!QDir().mkpath(QFileInfo(out).absolutePath())||
           !saveTtsRevisionFile(out,bytes)||
           !saveTtsRevisionFile(out+".job.json",QJsonDocument(job).toJson(QJsonDocument::Compact))||
           !saveTtsRevisionFile(out+".json",QJsonDocument(manifest).toJson(QJsonDocument::Compact))||
           !publishTtsRevision(staged,original)){
            QMessageBox::warning(this,"TTS","Substituicao nao publicada. A ocorrencia anterior foi preservada.");return;
        }
        ttsRetryAfter_.remove(toQt(occurrenceId));ttsLastError_.remove(toQt(occurrenceId));
        appendOccurrence("TTS_SUBSTITUIDO",toQt(occurrenceId)+" | "+day+" | "+QFileInfo(source).fileName());
        return;
    }
}

void MainWindow::showTtsDetails(const std::string& occurrenceId){'''),
('        const QString status=error.isEmpty()?"PRONTO PARA TOCAR":active?"GERANDO":"NAO LIBERADO";',
'''        const QString status=error.isEmpty()?(job.value("isHour").toBool()?"PRONTO PARA TOCAR":"PRONTO / PROTEGIDO"):active?"GERANDO":"NAO LIBERADO";'''),
('        auto* directory=new QPushButton("ABRIR PASTA",&dialog);',
'''        auto* replace=new QPushButton("SUBSTITUIR WAV",&dialog);
        replace->setEnabled(known&&!entry.isHour&&!active);
        auto* directory=new QPushButton("ABRIR PASTA",&dialog);'''),
('        actions->addWidget(listen);actions->addWidget(generate);actions->addWidget(directory);actions->addWidget(close);',
'''        actions->addWidget(listen);actions->addWidget(generate);actions->addWidget(replace);actions->addWidget(directory);actions->addWidget(close);
        connect(replace,&QPushButton::clicked,&dialog,[this,occurrenceId,&dialog]{
            importTtsAudio(occurrenceId);dialog.accept();
        });'''),
('    const QDate lastDay=now.date().addDays(2);','    const QDate lastDay=now.date().addDays(6);'),
('            if(!date.isValid()||date<now.date()||date>lastDay)continue;',
'            if(!date.isValid()||date<now.date()||(date>lastDay&&onlyOccurrenceId.isEmpty()))continue;'),
('            const QString id=toQt(item.id),out=toQt(item.path);',
'''            const QString id=toQt(item.id),originalOut=toQt(item.path);
            QString out=originalOut;'''),
('            const bool explicitRefresh=manual && onlyOccurrenceId==id;',
'''            const bool explicitRefresh=manual && onlyOccurrenceId==id;
            if(!e.isHour&&!explicitRefresh){
                if(ttsItemReady(item,false)){
                    ttsRefrainManualArmed_.remove(id);ttsRetryAfter_.remove(id);ttsLastError_.remove(id);
                    continue;
                }
                // An already published file must not be overwritten automatically.
                // If externally modified or inconsistent, require operator review.
                if(QFileInfo(originalOut+".json").isFile()){
                    ttsLastError_.insert(id,ttsValidationIssue(item,false));
                    ttsRetryAfter_.insert(id,now.addSecs(900));
                    continue;
                }
            }
            if(explicitRefresh&&!e.isHour)out=newTtsRevisionPath(item);
            if(!explicitRefresh&&!e.isHour&&ttsRetryAfter_.value(id)>now)continue;'''),
('                .toString(now.date(),"dddd, d \'de\' MMMM \'de\' yyyy");',
'                .toString(date,"dddd, d \'de\' MMMM \'de\' yyyy");'),
('            QString currentTimeForSpeech=now.time().toString("HH:mm");',
'''            QString currentTimeForSpeech=QTime(block.minuteOfDay/60,block.minuteOfDay%60).toString("HH:mm");'''),
('            QJsonObject job{{"commandId",e.id},{"occurrenceId",id},{"outputPath",out},',
'            QJsonObject job{{"commandId",e.id},{"occurrenceId",id},{"code",toQt(item.code)},{"outputPath",out},'),
('            const Item insertedItem=item;\n            ttsWorker_->start(exe,jobFile,id,[this,id,code=e.code,hour=e.isHour,insertedItem](bool processOk,const QString& detail){',
'''            Item insertedItem=item;
            insertedItem.path=toStd(out);
            const bool revision=out!=originalOut;
            ttsWorker_->start(exe,jobFile,id,[this,id,code=e.code,hour=e.isHour,insertedItem,originalOut,revision](bool processOk,const QString& detail){'''),
('                const bool ok=processOk && (hour || ttsItemReady(insertedItem));',
'''                bool ok=processOk && (hour || ttsItemReady(insertedItem,false));
                if(ok&&revision){
                    auto staged=insertedItem;
                    QFile audio(toQt(staged.path));
                    if(audio.open(QIODevice::ReadOnly)&&audio.size()<=100*1024*1024){
                        staged.durationSeconds=ttsPcmSeconds(audio.readAll());
                        audio.close();
                    }else staged.durationSeconds=0;
                    ok=staged.durationSeconds>0&&publishTtsRevision(staged,originalOut);
                }'''),
('                      const QString validation=processOk?ttsValidationIssue(insertedItem):QString();',
'''                      const QString validation=processOk?ttsValidationIssue(insertedItem,false):QString();''')
])

edit("src/ui/tts_production/batch_tts.cpp",[
('        prompt+="Programa: "+program.value("nome").toString()+"\\n";',
'''        prompt+="Data de referencia da TRANSMISSAO (nao a data da geracao): "+date+" | "+
            context.value("DATA_ATUAL").toString()+"\\\\n";
        prompt+="Quando mencionar hoje, dia da semana ou data, use exclusivamente a data de referencia. "
                "Nao copie datas de exemplos; nao use a data atual do servidor. "
                "Se a informacao depender de dados futuros ainda indisponiveis, nao invente.\\\\n";
        prompt+="Programa: "+program.value("nome").toString()+"\\\\n";'''.replace("\\\\n","\\n")),
('    QJsonObject meta{{"commandId",commandId},{"signature",signature},',
'''    QJsonObject meta{{"commandId",commandId},{"signature",signature},
        {"occurrenceId",job.value("occurrenceId")},{"dataReferencia",date},''')
])

edit("src/ui/tts_shortcuts.cpp",[
('    bool dragging=false;',
'''    bool dragging=false;
    std::function<void()> onDoubleClick;'''),
('    void mouseReleaseEvent(QMouseEvent* e)override{',
'''    void mouseDoubleClickEvent(QMouseEvent* e)override{
        if(e->button()==Qt::LeftButton){
            dragging=true;setDown(false);e->accept();
            if(onDoubleClick)onDoubleClick();
            return;
        }
        QPushButton::mouseDoubleClickEvent(e);
    }
    void mouseReleaseEvent(QMouseEvent* e)override{'''),
('Clique para editar / atualizar. Arraste para a GRADE. Botao direito: mais opcoes.',
'Duplo clique: inserir na selecao da GRADE. Arraste para a GRADE. Botao direito: editar / atualizar e mais opcoes.'),
('        connect(button,&QPushButton::clicked,this,[this,id=e.id]{editShortcut(id);});',
'''        button->onDoubleClick=[this,id=e.id]{
            QTimer::singleShot(0,this,[this,id]{if(insertCommand)insertCommand(id);});
        };''')
])

edit("src/ui/playlisttable.hpp",[
("class QResizeEvent;","class QResizeEvent;\nclass QTimer;"),
("    bool incomingDrag_=false;","    bool incomingDrag_=false;\n    QTimer* dragScroll_=nullptr;")])
edit("src/ui/playlisttable.cpp",[
("#include <QDrag>\n","#include <QDrag>\n#include <QCursor>\n"),
("    setDropIndicatorShown(true);",
'''    setDropIndicatorShown(true);
    // Custom dragMoveEvent bypasses the native Qt autoscroll path.
    dragScroll_=new QTimer(this);dragScroll_->setInterval(45);
    connect(dragScroll_,&QTimer::timeout,this,[this]{
        if(!incomingDrag_)return;
        const QPoint p=viewport()->mapFromGlobal(QCursor::pos());
        const QRect rect=viewport()->rect();
        if(!rect.contains(p))return;
        const int margin=qMin(60,qMax(12,rect.height()/4));
        const int direction=p.y()<margin?-1:p.y()>=rect.height()-margin?1:0;
        if(!direction)return;
        const int depth=direction<0?margin-p.y():p.y()-(rect.height()-margin)+1;
        const int units=verticalScrollMode()==QAbstractItemView::ScrollPerPixel?
            qBound(5,depth/2,30):qBound(1,depth/20+1,3);
        auto* bar=verticalScrollBar();
        const int before=bar->value();bar->setValue(before+direction*units);
        if(bar->value()==before)return;
        if(onOperatorActivity)onOperatorActivity();
        indicator_=targetAt(p);viewport()->update();
    });'''),
("    ownDrag_=false;\n    if(onOperatorActivity)onOperatorActivity();",
'''    ownDrag_=false;incomingDrag_=false;dragScroll_->stop();resetIndicator();
    if(onOperatorActivity)onOperatorActivity();'''),
("    if(incomingDrag_){\n        if(onOperatorActivity)onOperatorActivity();",
'''    if(incomingDrag_){
        dragScroll_->start();
        if(onOperatorActivity)onOperatorActivity();'''),
("    if(!supportedMime(event->mimeData()) || next.row<0) {",
'''    if(!supportedMime(event->mimeData())) {
        resetIndicator();event->ignore();return;
    }
    if(next.row<0 && incomingDrag_){
        resetIndicator();event->acceptProposedAction();return;
    }
    if(next.row<0) {'''),
("void PlaylistTable::dragLeaveEvent(QDragLeaveEvent* event) {\n    incomingDrag_=false;",
"void PlaylistTable::dragLeaveEvent(QDragLeaveEvent* event) {\n    incomingDrag_=false;dragScroll_->stop();"),
("void PlaylistTable::dropEvent(QDropEvent* event) {\n    incomingDrag_=false;",
"void PlaylistTable::dropEvent(QDropEvent* event) {\n    incomingDrag_=false;dragScroll_->stop();")
])
for rel in ("CMakeLists.txt","src/ui/main.cpp","src/ui/mainwindow.cpp","src/ui/performance_monitor_dialog.hpp","src/ui/txtpreviewdialog.cpp","src/ui/acervodialog.cpp"):
    p=root/rel
    if p.is_file():p.write_text(p.read_text(encoding="utf-8").replace("1.0.10","1.0.11"),encoding="utf-8")
print("Patch 1.0.11 TTS protegido e operacao da GRADE aplicado.")
