#!/usr/bin/env python3
"""1.0.12: MAPA, daily TXT reconciliation, routes, compact cards and live reading.
Apply only after 107-111. Exact anchors fail closed on an unexpected base."""
from pathlib import Path
import sys
root=Path(sys.argv[1])
def edit(rel,pairs):
    p=root/rel
    t=p.read_text(encoding="utf-8")
    for a,b in pairs:
        if t.count(a)!=1:
            raise SystemExit(f"{rel}: expected one anchor, got {t.count(a)}: {a[:140]!r}")
        t=t.replace(a,b,1)
    p.write_text(t,encoding="utf-8")

# MAPA accepts dated and weekly compact names/CSV, including quoted single names.
edit("src/core/legacy_txt_plan.cpp",[
('        auto e=trim(raw);\n        // Manter sintaxe antiga:',
'''        auto e=trim(raw);
        if(e.size()>=2 && e.front()=='"' && e.back()=='"')
            return bracketName(entries.front());
        // Manter sintaxe antiga:'''),
('    const bool editableDay=source=="GRADE" && (stem==legacyDate(day)||stem==source+legacyDate(day));',
'''    const bool editableDay=(source=="GRADE"||source=="MAPA") &&
        (stem==legacyDate(day)||stem==source+legacyDate(day));'''),
('                    result.back().codes += " [" + row + "]";',
'                    result.back().codes += " " + bracketName(row);'),
('        if(editableDay && !codes.empty()) {',
'''        // Semicolon and pipe are legacy token separators; preserve them
        // unless CSV explicitly quotes them as part of a filename.
        const bool mapInline=source=="MAPA" &&
            (codes.find(',')!=std::string::npos||codes.find('"')!=std::string::npos||
             codes.find_first_of(";|")==std::string::npos);
        if((editableDay && source=="GRADE" || mapInline) && !codes.empty()) {'''),
('const std::string& source) {\n    std::vector<fs::path> files;',
'const std::string& source,bool modelOnly=false) {\n    std::vector<fs::path> files;'),
('    if (auto file=matching(legacyDate(date));file) return file;\n    if (auto file=matching(source+legacyDate(date));file) return file;',
'''    if(!modelOnly){
        if (auto file=matching(legacyDate(date));file) return file;
        if (auto file=matching(source+legacyDate(date));file) return file;
    }'''),
('const std::string& startDate, int days) {',
'const std::string& startDate, int days,bool weeklyGradeOnly) {'),
('const auto path=selectDayFile(root,date,source);',
'const auto path=selectDayFile(root,date,source,weeklyGradeOnly&&source=="GRADE");')
])
edit("src/core/legacy_txt_plan.hpp",[
('const std::string& startDate, int days = 2);',
'const std::string& startDate, int days = 2,bool weeklyGradeOnly=false);')
])
edit("src/core/audio_catalog.cpp",[
('''            const auto stem=utf8(pathOf(r.filename).stem());
            const bool isExact=stem==requested;
            if(!isExact && normalizeName(stem)!=wanted)continue;''',
'''            const auto stem=utf8(pathOf(r.filename).stem());
            const bool isExact=stem==requested||r.filename==requested;
            if(!isExact && normalizeName(stem)!=wanted &&
               normalizeName(r.filename)!=wanted)continue;'''),
('''    for(std::size_t i=0;i<tokens.size();++i){
        TokenResolution tr;''',
'''    // Preserve known code sequences; otherwise an exact full commercial
    // filename (even ALL CAPS) can identify one recording.
    if(block.source=="MAPA"&&tokens.size()>1&&block.codes.find_first_of("[],;|")==std::string::npos){
        bool allKnown=true;
        for(const auto& word:tokens){
            const auto c=upperAscii(word);
            if(c=="PAUSA"||c=="HORA_CERTA"||(registry&&registry->byCode(c))||
               !catalog.byCode(c).empty())continue;
            allKnown=false;break;
        }
        if(!allKnown&&!matchesAudioName(block.codes).empty())tokens={"["+block.codes+"]"};
    }
    for(std::size_t i=0;i<tokens.size();++i){
        TokenResolution tr;'''),
('                const auto* commercialFolder=registry?registry->byCode("COMERCIAIS"):nullptr;\n',''),
('''                    if(r->category=="COMERCIAL" && eligible(*r) &&
                       (!registry || (commercialFolder && r->folderId==commercialFolder->id)))
                        candidates.push_back(r);''',
'''                    const auto* owner=registry?registry->byId(r->folderId):nullptr;
                    if(r->category=="COMERCIAL" && eligible(*r) &&
                       (!registry || (owner&&owner->category=="COMERCIAL")))
                        candidates.push_back(r);'''),
('            if(matches.empty() && block.source=="GRADE"){',
'            if(matches.empty() && (block.source=="GRADE"||block.source=="MAPA")){')
])

# More compact audio cards need an actual small rendering, not only a spinbox.
edit("src/ui/quickboard.cpp",[
('setFixedHeight(catarina::visual::number(s,"visual/botoneira_altura",122,100,180));',
'setFixedHeight(catarina::visual::number(s,"visual/botoneira_altura",122,25,200));'),
('if(r.width()<40||r.height()<70)return;',
'if(r.width()<20||r.height()<20)return;'),
('        // Forma de onda calculada a partir do PCM decodificado do arquivo.',
'''        if(r.height()<76){
            const int side=std::min(24,r.height()-6);
            const QRect iconBox(r.left()+4,r.center().y()-side/2,side,side);
            catarina::icons::icon(icon).paint(&p,iconBox);
            QFont f=p.font();f.setBold(bold);f.setPixelSize(std::min(fontPx,r.height()-6));
            p.setFont(f);p.setPen(textOverride.isValid()?textOverride:QColor("#f6fcff"));
            const QRect nameBox(iconBox.right()+5,r.top(),std::max(1,r.right()-iconBox.right()-12),r.height());
            p.drawText(nameBox,Qt::AlignVCenter|Qt::AlignLeft,
                p.fontMetrics().elidedText(title,Qt::ElideRight,nameBox.width()));
            return;
        }
        // Forma de onda calculada a partir do PCM decodificado do arquivo.''')
])
edit("src/ui/tts_shortcuts.hpp",[
('    void reloadIfChanged();','    void reloadIfChanged();\n    void applyAppearance(){render();}')
])
edit("src/ui/tts_shortcuts.cpp",[
('        button->setMinimumHeight(e.programId.isEmpty()?64:84);',
'''        const int height=catarina::visual::number(visualPrefs,"visual/tts_altura",64,25,200);
        button->setFixedHeight(height);
        if(height<48)button->setFullText(e.title);'''),
('    const QString previous=program_->currentData().toString();\n    QSignalBlocker blocker(program_);',
'''    // Public contract for Maker: only scheduling metadata, NEVER keys,
    // prompts, voices' settings or API credentials.
    const QString grade=QSettings().value("txt/gradeFolder").toString().trimmed();
    if(!grade.isEmpty()&&QFileInfo(grade).isDir()){
        QJsonArray entries;
        for(const auto& e:commands_){
            Entry unique;
            if(!byCode(e.code,unique))continue;
            entries.append(QJsonObject{{"id",e.id},{"codigo",e.code},{"nome",e.title},
                {"programa",e.programName},{"hora_certa",e.isHour}});
        }
        const auto bytes=QJsonDocument(QJsonObject{{"schema",1},{"atalhos",entries}})
            .toJson(QJsonDocument::Compact);
        const auto path=QDir(grade).filePath("TTS_ATALHOS.json");
        QFile old(path);bool same=false;
        if(old.open(QIODevice::ReadOnly)){same=old.readAll()==bytes;old.close();}
        if(!same){
            QSaveFile out(path);
            if(out.open(QIODevice::WriteOnly)&&out.write(bytes)==bytes.size())out.commit();
        }
    }
    const QString previous=program_->currentData().toString();
    QSignalBlocker blocker(program_);''')
])

# Mini Playlist: independent of GRADE/MAPA, including during a live reading.
edit("src/ui/leituradialog.cpp",[
('#include <QTimer>','#include <QTimer>\n#include <QScrollBar>'),
('        QDir().mkpath(leituraTxtFolder());\n    }',
'''        QDir().mkpath(leituraTxtFolder());
        auto* externalText=new QTimer(this);externalText->setInterval(1500);
        connect(externalText,&QTimer::timeout,this,[this]{
            if(txtPath_.isEmpty()||!text_->isReadOnly()||text_->document()->isModified())return;
            QString issue;const auto content=readTxt(txtPath_,issue);
            if(!issue.isEmpty()||content==text_->toPlainText())return;
            const int oldScroll=text_->verticalScrollBar()->value();
            const int oldPosition=text_->textCursor().position();
            text_->setPlainText(content);text_->document()->setModified(false);
            auto cursor=text_->textCursor();
            cursor.setPosition(std::min(oldPosition,text_->document()->characterCount()-1));
            text_->setTextCursor(cursor);text_->verticalScrollBar()->setValue(oldScroll);
        });
        externalText->start();
    }''')
])

# Owned daily TXT. Keep third-party daily files authoritative; merge changed
# model rows only when the current file is still the exact auto-generated file.
edit("src/ui/mainwindow.cpp",[
('    visualSize("Altura dos cartões da botoneira","visual/botoneira_altura",100,180,122);',
'''    visualSize("Altura dos cartões da botoneira","visual/botoneira_altura",25,200,122);
    visualSize("Altura dos atalhos TTS","visual/tts_altura",25,200,64);'''),
('    if(quickBoard_)quickBoard_->applyAppearance();',
'''    if(quickBoard_)quickBoard_->applyAppearance();
    if(ttsShortcuts_)ttsShortcuts_->applyAppearance();'''),
('''    // Pasta junto do pacote Catarina (o EXE fica em ./dist). Visivel sem AppData.
    const QString root=QDir(QCoreApplication::applicationDirPath()).absoluteFilePath("..");
    return QDir(root).filePath("COMPROVACAO");''',
'''    // The installer places the exe in the installation root; a local build
    // may still use dist. Never resolve to C:/ just because the exe is in root.
    QDir root(QCoreApplication::applicationDirPath());
    if(root.dirName().compare("dist",Qt::CaseInsensitive)==0)root.cdUp();
    return root.filePath("COMPROVACAO");'''),
('    arSelectedDeviceId_=requested;\n    arDeviceNeedsConfirmation_=false;',
'''    arSelectedDeviceId_=requested;
    QSettings().setValue("audio/placa_ar_id",requested);
    QSettings().sync();
    arDeviceNeedsConfirmation_=false;'''),
('''    const bool available=std::any_of(devices.begin(),devices.end(),[this](const QAudioDevice& d){
        return d.id()==arSelectedDeviceId_;});''',
'''    if(arSelectedDeviceId_.isEmpty()){
        const auto saved=QSettings().value("audio/placa_ar_id").toByteArray();
        if(!saved.isEmpty()){
            arSelectedDeviceId_=saved;
            for(const auto& d:devices)if(d.id()==saved){arOutput_->setDevice(d);break;}
        }
    }
    const bool available=std::any_of(devices.begin(),devices.end(),[this](const QAudioDevice& d){
        return d.id()==arSelectedDeviceId_;});'''),
('            arSelectedDeviceId_=device.id();',
'''            arSelectedDeviceId_=device.id();
            QSettings().setValue("audio/placa_ar_id",arSelectedDeviceId_);'''),
('''        const QByteArray previous=box->currentData().toByteArray();
        const QSignalBlocker guard(box);
        populate(box);
        int chosen=box->findData(previous);
        if(chosen<0)chosen=box->findData(output->device().id());
        if(chosen<0 && !devices.empty())chosen=0;''',
'''        const QString key=output==preOutput_?"audio/placa_pre_id":"audio/placa_botoes_id";
        const QByteArray saved=QSettings().value(key).toByteArray();
        const QByteArray previous=saved.isEmpty()?box->currentData().toByteArray():saved;
        const QSignalBlocker guard(box);
        populate(box);
        int chosen=box->findData(previous);
        if(chosen<0&&!previous.isEmpty()){
            box->addItem("Dispositivo desconectado",previous);
            box->setCurrentIndex(box->count()-1);
            if(output==preOutput_)stopLibraryPreview();
            output->setMuted(true);
            if(quickBoard_)quickBoard_->setChannelState(output==buttonsOutput_?1:2,QAudioDevice(),0.0,true);
            return;
        }
        if(chosen<0)chosen=box->findData(output->device().id());
        if(chosen<0 && !devices.empty())chosen=0;'''),
('''            if(output->device().id()!=id)output->setDevice(device);
            if(quickBoard_)quickBoard_->setChannelState(output==buttonsOutput_?1:2,''',
'''            if(output->device().id()!=id)output->setDevice(device);
            QSettings().setValue(output==preOutput_?"audio/placa_pre_id":"audio/placa_botoes_id",id);
            QSettings().sync();
            if(quickBoard_)quickBoard_->setChannelState(output==buttonsOutput_?1:2,'''),
('        QTimer::singleShot(2000,this,[this]{ensureEditableGradeDay(QDate::currentDate());});',
'''        // Check sources before creating a missing daily file, never re-export
        // yesterday's stale timeline before the model has been reconciled.
        QTimer::singleShot(2000,this,[this]{checkExternalTxt();});'''),
('    if(!legacyResolver)hash.addData(QByteArrayLiteral("CATARINA_RESOLVER_1_0_2|"));',
'    if(!legacyResolver)hash.addData(QByteArrayLiteral("CATARINA_RESOLVER_1_0_12|"));'),
('''                if(task.original||task.staged)task.verified=fingerprintFor(task.request)==task.fingerprint;''',
'''                // Observation-only results must reach the GUI so it can arm
                // the second pass. Prepared data still requires a fresh hash.
                task.verified=(!task.original&&!task.staged)||fingerprintFor(task.request)==task.fingerprint;'''),
('''    if(force && !repairCivilDay && !datedFile) {
        QMessageBox::warning(this,"GRADE de hoje nao encontrada",
            "Nao encontrei o TXT do dia:\\n"+datedPath+
            "\\n\\nConfira a pasta GRADE em Ajustes e salve o arquivo da data antes de atualizar.");
        return;
    }
    if(!syncManaged_ && !(datedFile && hasGrade && hasMapa)){''',
'''    if(!syncManaged_ && !(hasGrade && hasMapa)){'''),
('''    if(fingerprint==lastSourceFingerprint_ && !force && !repairCivilDay) {
        if(!datedHash.isEmpty()''',
'''    if(fingerprint==lastSourceFingerprint_ && !force && !repairCivilDay) {
        if(!datedFile&&hasGrade)ensureEditableGradeDay(currentDay);
        if(!datedHash.isEmpty()'''),
('''    pendingSourceFingerprint_.clear();
    pendingSourceObservations_=0;
}

QString MainWindow::storagePath() const''',
'''    pendingSourceFingerprint_.clear();
    pendingSourceObservations_=0;
    if(!datedFile)ensureEditableGradeDay(currentDay);
}

QString MainWindow::storagePath() const'''),
('''    const QString target=QDir(folder).filePath(day.toString("dd-MM-yyyy")+".txt");
    if(QFileInfo::exists(target)){''',
'''    QString target=QDir(folder).filePath(day.toString("dd-MM-yyyy")+".txt");
    const QString legacy=QDir(folder).filePath("Grade"+day.toString("dd-MM-yyyy")+".txt");
    if(!QFileInfo::exists(target)&&QFileInfo::exists(legacy))target=legacy;
    if(QFileInfo::exists(target)){'''),
('''    // Arquivo validado gerado a partir da grade salva: guardar fingerprint,''',
'''    // Remember ownership so a later model change cannot overwrite a Maker
    // publication or a manual daily TXT edit.
    QSettings().setValue("txt/grade_owned/"+day.toString(Qt::ISODate),
        QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex());
    // Arquivo validado gerado a partir da grade salva: guardar fingerprint,'''),
('''    if(!force&&!read){
        AutoTxtRead task;''',
'''    if(!force&&!read){
        const QDate day=QDate::currentDate();
        const QString root=QSettings().value("txt/gradeFolder").toString().trimmed();
        if(!root.isEmpty())refreshOwnedGradeModel(root,day);
        AutoTxtRead task;'''),
('''    const QString datedPath=QDir(gradeFolder).filePath(currentDay.toString("dd-MM-yyyy")+".txt");
    const QFileInfo datedInfo(datedPath);''',
'''    QString datedPath=QDir(gradeFolder).filePath(currentDay.toString("dd-MM-yyyy")+".txt");
    const QString legacyDay=QDir(gradeFolder).filePath("Grade"+currentDay.toString("dd-MM-yyyy")+".txt");
    if(!QFileInfo::exists(datedPath)&&QFileInfo::exists(legacyDay))datedPath=legacyDay;
    const QFileInfo datedInfo(datedPath);'''),
('''        const QString datedPath=QDir(qtFileName(task.request.gradeFolder)).filePath(day.toString("dd-MM-yyyy")+".txt");
        task.datedPath=QFileInfo(datedPath).absoluteFilePath();''',
'''        const QDir gradeDir(qtFileName(task.request.gradeFolder));
        QString datedPath=gradeDir.filePath(day.toString("dd-MM-yyyy")+".txt");
        const QString legacyDay=gradeDir.filePath("Grade"+day.toString("dd-MM-yyyy")+".txt");
        if(!QFileInfo::exists(datedPath)&&QFileInfo::exists(legacyDay))datedPath=legacyDay;
        task.datedPath=QFileInfo(datedPath).absoluteFilePath();'''),
('''QByteArray fingerprintFor(const catarina::direct::Request& request,bool legacyResolver=false) {''',
'''// Reconcile a changed weekly model into the auto-generated daily TXT.
 // Only future rows are affected and only while the daily file still matches
 // the last export. An external publication is NEVER overwritten.
void refreshOwnedGradeModel(const QString& folder,const QDate& day){
    const QString iso=day.toString(Qt::ISODate);
    const auto model=catarina::txt::readWindow(catarinaPathFromQt(folder),{},toStd(iso),1,true);
    if(!model.errors.empty()||model.blocks.empty())return;
    QJsonObject rows;
    for(const auto& block:model.blocks){
        const QString time=QTime(block.minuteOfDay/60,block.minuteOfDay%60).toString("HH:mm");
        QString line=(block.hardStart?(block.flexibleStart?"~":"!"):"")+time;
        if(!block.program.empty())line+=" ("+toQt(block.program)+")";
        if(!block.codes.empty())line+=" "+toQt(block.codes);
        rows.insert(time,line);
    }
    QSettings s;
    const QString modelKey="txt/model_snapshot/"+iso,ownerKey="txt/grade_owned/"+iso;
    const QByteArray newSnapshot=QJsonDocument(rows).toJson(QJsonDocument::Compact);
    const QByteArray oldSnapshot=s.value(modelKey).toByteArray();
    if(oldSnapshot.isEmpty()){s.setValue(modelKey,newSnapshot);return;}
    if(newSnapshot==oldSnapshot)return;
    const auto previous=QJsonDocument::fromJson(oldSnapshot).object();
    QString path=QDir(folder).filePath(day.toString("dd-MM-yyyy")+".txt");
    const QString legacy=QDir(folder).filePath("Grade"+day.toString("dd-MM-yyyy")+".txt");
    if(!QFileInfo::exists(path)&&QFileInfo::exists(legacy))path=legacy;
    QFile f(path);
    if(!f.exists()){s.setValue(modelKey,newSnapshot);return;} // normal reader uses model
    if(QFileInfo(path).isSymLink()||!f.open(QIODevice::ReadOnly)||f.size()>1024*1024)return;
    const auto old=f.readAll();f.close();
    const auto oldHash=QCryptographicHash::hash(old,QCryptographicHash::Sha256).toHex();
    if(s.value(ownerKey).toByteArray()!=oldHash)return;
    const QString now=QTime::currentTime().toString("HH:mm");
    QMap<QString,QString> daily;
    const QRegularExpression heading("^([!~]?)([0-9]{2}:[0-9]{2})(?:[!~]?)(?:[ \\\\t].*)?$");
    for(const QString& raw:QString::fromUtf8(old).split('\\n')){
        const auto line=raw.trimmed();if(line.isEmpty())continue;
        const auto m=heading.match(line);
        if(!m.hasMatch()||daily.contains(m.captured(2)))return;
        daily.insert(m.captured(2),line);
    }
    for(auto i=rows.begin();i!=rows.end();++i){
        if(i.key()<=now||previous.value(i.key())==i.value())continue;
        daily.insert(i.key(),i.value().toString());
    }
    // Do not delete a previously planned block implicitly: keep it available
    // until a deliberate edit of the daily file confirms its removal.
    QStringList lines;
    for(auto i=daily.begin();i!=daily.end();++i)lines<<i.value();
    const QByteArray out=lines.join('\\n').toUtf8()+"\\n";
    if(out!=old){
        // Recheck the live file just before the atomic replacement.
        QFile verify(path);if(!verify.open(QIODevice::ReadOnly)||verify.readAll()!=old)return;verify.close();
        const QString backups=QDir(folder).filePath("../BACKUP_GRADE_TXT");
        if(!QDir().mkpath(backups)||!QFile::copy(path,QDir(backups).filePath(
            day.toString("dd-MM-yyyy")+"_modelo_"+QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss_zzz")+".txt")))return;
        QSaveFile write(path);
        if(!write.open(QIODevice::WriteOnly)||write.write(out)!=out.size()||!write.commit())return;
        s.setValue(ownerKey,QCryptographicHash::hash(out,QCryptographicHash::Sha256).toHex());
    }
    s.setValue(modelKey,newSnapshot);
}

QByteArray fingerprintFor(const catarina::direct::Request& request,bool legacyResolver=false) {''')
])

# More accurate checkpoint. Direct-player resume is still a separate task:
# never claim a safe seek for dynamic commands or overlapping decks.
edit("src/ui/main.cpp",[
('    heartbeat.setInterval(5000);','    heartbeat.setInterval(1000);')
])
edit("src/ui/mainwindow.cpp",[
('''        {"posicao_ms",arPlayer_?static_cast<double>(arPlayer_->position()):0.0},''',
'''        {"posicao_ms",airMix_&&airMix_->active()?static_cast<double>(airMix_->currentPosition()):
            (arPlayer_?static_cast<double>(arPlayer_->position()):0.0)},
        {"arquivo_atual",current?toQt(current->path):QString()},
        {"placa_ar_id",QString::fromLatin1(arSelectedDeviceId_.toBase64())},''')
])

# Regression coverage exercises the actual parser and resolver, not just a string check.
(root/"tests/mapa_112_tests.cpp").write_text(r'''
#include "audio_catalog.hpp"
#include "registered_folders.hpp"
#include "legacy_txt_plan.hpp"
#include <filesystem>
#include <fstream>
#include <chrono>
#include <stdexcept>
#include <iostream>
using namespace catarina::catalog;
namespace fs=std::filesystem;
static void ck(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
static void write(const fs::path& p,const char* s){std::ofstream f(p,std::ios::binary);f<<s;ck(bool(f),"write");}
int main(){
 const auto root=fs::temp_directory_path()/("catarina112_"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
 try{
  auto com=root/"com",map=root/"map",grade=root/"grade";
  fs::create_directories(com);fs::create_directories(map);fs::create_directories(grade);
  write(com/"C001 - A.mp3","AAAA");write(com/"Ceprag Natal.mp3","BBBB");
  write(com/"Comercio.mp3","CCCC");write(com/"NOME MAIUSCULO.mp3","DDDD");
  FolderRegistry reg;Catalog cat;std::string err;
  ck(reg.add("COMERCIAIS","COMERCIAL",com,err),"register");
  ck(cat.scanRegistered(*reg.byCode("COMERCIAIS"),&reg).newRecords==4,"scan");
  for(const auto& r:cat.records())if(r.filename=="Ceprag Natal.mp3"){
    const auto id=r.id;ck(cat.changeCode(id,"9DAD",err),"free code");break;
  }
  write(map/"01-01-2099.txt","08:00 C001 9DAD\n08:15 Ceprag Natal, Comercio.mp3\n08:30 NOME MAIUSCULO\n08:45 \"Ceprag Natal\"\n09:00 C001;9DAD\n09:15 Comercio\n");
  auto p=catarina::txt::readWindow({},map,"2099-01-01",1);
  ck(p.errors.empty()&&p.blocks.size()==6,"parse MAPA");
  SelectionJournal j;
  for(const auto& block:p.blocks){auto res=resolve(block,cat,j,nullptr,&reg);ck(res.pending==0,"resolve MAPA by code or name");}
  write(grade/"01-01-2099.txt","08:00 MUSIC\n");
  write(grade/"GRADE.txt","08:00 VHT MUSIC\n");
  auto model=catarina::txt::readWindow(grade,{},"2099-01-01",1,true);
  ck(model.errors.empty()&&model.blocks.size()==1&&model.blocks[0].codes=="VHT MUSIC","model bypasses dated file");
  fs::remove_all(root);return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';fs::remove_all(root);return 1;}
}
''',encoding="utf-8")
with (root/"CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(catarina_mapa_112_tests tests/mapa_112_tests.cpp)\ntarget_link_libraries(catarina_mapa_112_tests PRIVATE catarina_core)\nadd_test(NAME Mapa112 COMMAND catarina_mapa_112_tests)\n")
for rel in ("CMakeLists.txt","src/ui/main.cpp","src/ui/mainwindow.cpp","src/ui/performance_monitor_dialog.hpp","src/ui/txtpreviewdialog.cpp","src/ui/acervodialog.cpp"):
    p=root/rel
    if p.is_file():p.write_text(p.read_text(encoding="utf-8").replace("1.0.11","1.0.12"),encoding="utf-8")
print("Patch 1.0.12 aplicado.")
