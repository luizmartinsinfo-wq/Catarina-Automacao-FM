#pragma once
#include "file_preferences.hpp"
#include "speech_protection.hpp"
#include "audio_processing.hpp"
#include <QDoubleSpinBox>
#include <QTabWidget>
#include <QStandardItemModel>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QLabel>
#include <QVBoxLayout>
#include <QFileDialog>
#include <QMessageBox>
#include <QTimer>
#include "radio_programs.hpp"
#include "iconbank.hpp"
#include <QCryptographicHash>
#include <QSettings>
#include <QFormLayout>
#include <QComboBox>
#include <QSpinBox>
#include <QCheckBox>
#include <QLineEdit>
#include <QHBoxLayout>
#include <algorithm>
namespace catarina::fileprefs {
inline QString customIcon(const QString& path,const QSettings& s){return path.isEmpty()?QString():s.value(key(path)+"icon").toString();}
inline catarina::radio::Program fixedBed(const QSettings& s,const QString& k){
    catarina::radio::Program p;p.code="ARQUIVO_BG";p.name="Trilha individual";
    p.bgFolder=s.value(k+"track").toString().toStdString();
    p.bgDb=std::clamp(s.value(k+"db",-20).toInt(),-60,0);p.duckDb=0;p.ducking=false;
    p.introMs=std::clamp(s.value(k+"intro",0).toInt(),0,5000);p.outroMs=std::clamp(s.value(k+"outro",0).toInt(),0,5000);
    p.bgLoop=s.value(k+"loop",true).toBool();return p;
}
inline bool editBed(QWidget* owner,const QString& path){
    if(!QFileInfo(path).isFile())return false;
    QSettings s;const auto k=key(path);const auto effectiveProfile=catarina::processing::profile(path,s);const bool folderLocked=catarina::processing::profile(path,s,true).folderWins;QDialog dlg(owner);dlg.setWindowTitle("Propriedades do áudio");dlg.resize(720,520);
    QVBoxLayout layout(&dlg);auto* title=new QLabel(QFileInfo(path).fileName(),&dlg);title->setWordWrap(true);layout.addWidget(title);
    auto* tabs=new QTabWidget(&dlg);layout.addWidget(tabs);auto* sound=new QWidget(tabs);tabs->addTab(sound,"Volume e tratamento");auto* form=new QFormLayout(sound);
    QDoubleSpinBox voice(&dlg);voice.setRange(-60,60);voice.setDecimals(1);voice.setSuffix(" dB");voice.setValue(s.contains(k+"gain_db")?s.value(k+"gain_db").toDouble():(volumePercent(path,s)>0&&volumePercent(path,s)!=100?20.0*std::log10(volumePercent(path,s)/100.0):effectiveProfile.gain));form->addRow("Ganho real do áudio (final):",&voice);
    QCheckBox inheritGain("Herdar ganho da pasta",&dlg);inheritGain.setChecked(!s.contains(k+"gain_db")&&volumePercent(path,s)==100);voice.setEnabled(!inheritGain.isChecked());form->addRow(&inheritGain);
    QCheckBox mute("Silenciar áudio",&dlg);mute.setChecked(volumePercent(path,s)==0);form->addRow(&mute);
    QComboBox fxMode(&dlg);fxMode.addItem("Herdar tratamento da pasta","inherit");fxMode.addItem("Original — desligar ganho e tratamento","bypass");fxMode.addItem("Ganho direto — volume forte (sem normalização)","gain");fxMode.addItem("Normalização inteligente individual","on");fxMode.addItem("Somente aumentar volume","up");const auto savedFx=s.value(k+"fx_mode","inherit").toString();fxMode.setCurrentIndex(qMax(0,fxMode.findData(savedFx=="off"?QString("gain"):savedFx)));form->addRow("Processamento:",&fxMode);
    if(folderLocked)if(auto* model=qobject_cast<QStandardItemModel*>(fxMode.model()))for(int i=0;i<fxMode.count();++i){const auto value=fxMode.itemData(i).toString();if(value!="inherit"&&value!="bypass")if(auto* item=model->item(i))item->setEnabled(false);}
    QCheckBox compress("Compressor de voz",&dlg);compress.setChecked(savedFx=="gain"||savedFx=="off"?s.value(k+"fx_gain_compress",false).toBool():s.value(k+"fx_compress",true).toBool());form->addRow(&compress);
    QComboBox style(&dlg);style.addItems({"Natural","Jornalismo","Rádio Comercial","TTS Potente","Rádio Master"});style.setCurrentIndex(std::clamp(s.value(k+"fx_style",1).toInt(),0,4));form->addRow("Perfil do compressor:",&style);
    QSpinBox target(&dlg);target.setRange(-23,-8);target.setSuffix(" LUFS");target.setValue(s.value(k+"fx_target",-16).toInt());form->addRow("Referência antes do ganho:",&target);
    auto updateFx=[&]{const auto m=fxMode.currentData().toString();const bool original=m=="bypass";const bool enabled=m=="on"||m=="up";const bool editable=!folderLocked;inheritGain.setEnabled(editable&&!original);voice.setEnabled(editable&&!original&&!inheritGain.isChecked());mute.setEnabled(!original&&!(folderLocked&&effectiveProfile.bypass));compress.setEnabled(editable&&!original&&(enabled||m=="gain"));target.setEnabled(editable&&enabled);style.setEnabled(editable&&!original&&(enabled||m=="gain")&&compress.isChecked());};
    QObject::connect(&fxMode,&QComboBox::currentIndexChanged,&dlg,[&](int){const auto m=fxMode.currentData().toString();if(m=="inherit"){inheritGain.setChecked(true);mute.setChecked(false);}else if(!folderLocked&&(m=="gain"||m=="on"||m=="up"))inheritGain.setChecked(false);updateFx();});QObject::connect(&compress,&QCheckBox::toggled,&dlg,[&](bool){updateFx();});QObject::connect(&inheritGain,&QCheckBox::toggled,&dlg,[&](bool){updateFx();});updateFx();
    auto* resetGain=new QPushButton("REMOVER AJUSTES INDIVIDUAIS / HERDAR PASTA",&dlg);form->addRow(resetGain);
    QObject::connect(resetGain,&QPushButton::clicked,&dlg,[&]{fxMode.setCurrentIndex(fxMode.findData("inherit"));inheritGain.setChecked(true);mute.setChecked(false);updateFx();});
    auto* note=new QLabel(catarina::processing::executable().isEmpty()?"FFmpeg não encontrado. O tratamento digital não está disponível.":"Ganho direto: até +60 dB. O ganho manual é aplicado DEPOIS da normalização, se usada. Picos são suavizados localmente; excesso de ganho pode distorcer. Original: ignora ganho, compressor, normalização e mudo, inclusive a prioridade da pasta. A trilha e os marcadores são independentes.",&dlg);note->setWordWrap(true);form->addRow(note);
    auto* effective=new QLabel(&dlg);effective->setWordWrap(true);effective->setTextFormat(Qt::PlainText);form->addRow(effective);
    auto statusNow=[&]{effective->setText("Configuração salva: "+catarina::processing::status(path)+(folderLocked?"\nA pasta tem prioridade; escolha Original para ignorá-la ou desmarque a prioridade na pasta para personalizar.":""));};
    auto* processNow=new QPushButton("PROCESSAR AGORA (configuração salva)",&dlg);form->addRow(processNow);QObject::connect(processNow,&QPushButton::clicked,&dlg,[&]{catarina::processing::request(path,true);statusNow();});
    statusNow();QTimer statusTimer(&dlg);statusTimer.setInterval(1500);QObject::connect(&statusTimer,&QTimer::timeout,&dlg,statusNow);statusTimer.start();
    auto* playback=new QWidget(tabs);tabs->addTab(playback,"Trilha e proteção de fala");auto* bedForm=new QFormLayout(playback);
    QComboBox speechMode(&dlg);speechMode.addItem("Automático / herdar pasta","inherit");speechMode.addItem("Proteger fala até o fim (sem mixagem)","on");speechMode.addItem("Permitir mixagem / marcadores normais","off");speechMode.setCurrentIndex(qMax(0,speechMode.findData(s.value(k+"speech_protection","inherit"))));bedForm->addRow("Proteção de fala:",&speechMode);
    QComboBox mode(&dlg);mode.addItem("Padrão atual (sem alteração)","default");mode.addItem("Sem trilha adicional","off");mode.addItem("Herdar trilha do programa","inherit");mode.addItem("Trilha personalizada","fixed");mode.setCurrentIndex(qMax(0,mode.findData(s.value(k+"mode","default"))));bedForm->addRow("Trilha de fundo:",&mode);
    QLineEdit track(s.value(k+"track").toString(),&dlg);auto* pick=new QPushButton("...",&dlg);auto* row=new QHBoxLayout;row->addWidget(&track);row->addWidget(pick);bedForm->addRow("Trilha:",row);
    QObject::connect(pick,&QPushButton::clicked,&dlg,[&]{auto f=QFileDialog::getOpenFileName(&dlg,"Selecionar trilha",track.text(),"Áudios (*.mp3 *.wav *.flac *.ogg *.m4a *.aac)");if(!f.isEmpty())track.setText(f);});
    QSpinBox db(&dlg),intro(&dlg),outro(&dlg);db.setRange(-60,0);db.setSuffix(" dB");db.setValue(s.value(k+"db",-20).toInt());intro.setRange(0,5000);outro.setRange(0,5000);intro.setSuffix(" ms");outro.setSuffix(" ms");intro.setValue(s.value(k+"intro",0).toInt());outro.setValue(s.value(k+"outro",0).toInt());
    bedForm->addRow("Volume da trilha:",&db);bedForm->addRow("Introdução:",&intro);bedForm->addRow("Finalização:",&outro);QCheckBox loop("Repetir até terminar o áudio",&dlg);loop.setChecked(s.value(k+"loop",true).toBool());bedForm->addRow(&loop);
    auto update=[&]{const bool on=mode.currentData().toString()=="fixed";for(QWidget* w:QList<QWidget*>{&track,pick,&db,&intro,&outro,&loop})w->setEnabled(on);};QObject::connect(&mode,&QComboBox::currentIndexChanged,&dlg,[&](int){update();});update();
    QDialogButtonBox actions(QDialogButtonBox::Save|QDialogButtonBox::Cancel,&dlg);actions.button(QDialogButtonBox::Save)->setText("SALVAR E APLICAR");layout.addWidget(&actions);QObject::connect(&actions,&QDialogButtonBox::rejected,&dlg,&QDialog::reject);QObject::connect(&actions,&QDialogButtonBox::accepted,&dlg,[&]{if(mode.currentData().toString()=="fixed"&&!QFileInfo(track.text()).isFile()){QMessageBox::warning(&dlg,"Trilha","Selecione um arquivo existente.");return;}dlg.accept();});
    if(dlg.exec()!=QDialog::Accepted)return false;
    if(s.value(k+"speech_protection","inherit")!=speechMode.currentData()){s.setValue(k+"speech_protection",speechMode.currentData());++catarina::speech::revision();}
    const auto selectedFx=fxMode.currentData().toString();
    // Original is explicit; no dormant individual gain or mute can leak into it.
    // Herança can be selected even when the folder has priority.
    if(selectedFx=="bypass"||(selectedFx=="inherit"&&inheritGain.isChecked())){
        for(const QString& field:QStringList{"gain_db","volume_percent","fx_compress","fx_gain_compress","fx_style","fx_target"})s.remove(k+field);
        if(selectedFx=="bypass")s.setValue(k+"fx_mode","bypass");else s.remove(k+"fx_mode");
        if(selectedFx=="inherit"&&mute.isChecked())s.setValue(k+"volume_percent",0);
    }else if(!folderLocked){
        s.setValue(k+"volume_percent",mute.isChecked()?0:100);
        if(inheritGain.isChecked())s.remove(k+"gain_db");else s.setValue(k+"gain_db",voice.value());
        s.setValue(k+"fx_mode",selectedFx);s.setValue(k+"fx_compress",compress.isChecked());s.setValue(k+"fx_gain_compress",compress.isChecked());s.setValue(k+"fx_style",style.currentIndex());s.setValue(k+"fx_target",target.value());
    }else{
        // Locked custom settings remain dormant unless the operator explicitly resets them.
        if(s.value(k+"fx_mode").toString()=="bypass")s.remove(k+"fx_mode");
        if(mute.isChecked())s.setValue(k+"volume_percent",0);else if(volumePercent(path,s)==0)s.remove(k+"volume_percent");
    }
    auto files=s.value("audio_fx/files").toStringList();catarina::processing::remember(files,catarina::processing::clean(path),catarina::processing::profile(path,s).active());s.setValue("audio_fx/files",files);
    s.setValue(k+"mode",mode.currentData());s.setValue(k+"track",track.text());s.setValue(k+"db",db.value());s.setValue(k+"intro",intro.value());s.setValue(k+"outro",outro.value());s.setValue(k+"loop",loop.isChecked());s.sync();++catarina::processing::readyEpoch();catarina::processing::request(path,true);return true;
}
inline bool editFolderFx(QWidget* owner,const QString& path){
    if(!QFileInfo(path).isDir())return false;
    QSettings s;const auto key=catarina::processing::folderKey(path);QDialog dlg(owner);dlg.setWindowTitle("Propriedades da pasta — volume e tratamento");QVBoxLayout root(&dlg);
    auto* name=new QLabel(path,&dlg);name->setWordWrap(true);root.addWidget(name);QFormLayout form;root.addLayout(&form);
    QComboBox mode(&dlg);mode.addItem("Herdar pasta superior / padrão","inherit");mode.addItem("Desativado — áudio original","off");mode.addItem("Normalização inteligente","on");mode.addItem("Somente aumentar volume","up");mode.addItem("Ganho direto — volume forte (sem normalização)","gain");mode.setCurrentIndex(qMax(0,mode.findData(s.value(key+"mode","inherit"))));form.addRow("Modo:",&mode);
    QCheckBox compressor("Comprimir dinâmica da voz",&dlg);compressor.setChecked(mode.currentData().toString()=="gain"?s.value(key+"gain_compress",false).toBool():s.value(key+"compress",true).toBool());form.addRow(&compressor);
    QComboBox style(&dlg);style.addItems({"Natural","Jornalismo","Rádio Comercial","TTS Potente","Rádio Master"});style.setCurrentIndex(std::clamp(s.value(key+"style",1).toInt(),0,4));form.addRow("Perfil do compressor:",&style);
    QSpinBox target(&dlg);target.setRange(-23,-8);target.setSuffix(" LUFS");target.setValue(s.value(key+"target",-16).toInt());form.addRow("Referência antes do ganho:",&target);
    QDoubleSpinBox gain(&dlg);gain.setRange(-60,60);gain.setDecimals(1);gain.setSuffix(" dB");gain.setValue(s.value(key+"gain_db",0).toDouble());form.addRow("Ganho real da pasta (final):",&gain);
    auto update=[&]{const auto m=mode.currentData().toString();const bool on=m=="on"||m=="up";gain.setEnabled(on||m=="gain");compressor.setEnabled(on||m=="gain");target.setEnabled(on);style.setEnabled((on||m=="gain")&&compressor.isChecked());};QObject::connect(&mode,&QComboBox::currentIndexChanged,&dlg,[&](int){update();});QObject::connect(&compressor,&QCheckBox::toggled,&dlg,[&](bool){update();});update();
    QCheckBox forceFolder("Aplicar a todos os arquivos (prioridade sobre ajustes individuais)",&dlg);forceFolder.setChecked(s.value(key+"force_files",true).toBool());form.addRow(&forceFolder);
    auto* resetFolder=new QPushButton("DESATIVAR GANHO E TRATAMENTO PARA TODOS",&dlg);form.addRow(resetFolder);QObject::connect(resetFolder,&QPushButton::clicked,&dlg,[&]{mode.setCurrentIndex(mode.findData("off"));forceFolder.setChecked(true);});
    QComboBox speechMode(&dlg);speechMode.addItem("Automático / herdar pasta","inherit");speechMode.addItem("Proteger fala até o fim (sem mixagem)","on");speechMode.addItem("Permitir mixagem / marcadores normais","off");const auto speechKey=catarina::speech::folderKey(path);speechMode.setCurrentIndex(qMax(0,speechMode.findData(s.value(speechKey,"inherit"))));form.addRow("Proteção de fala:",&speechMode);
    auto* note=new QLabel("Desativado + prioridade: usa o volume original de todos os arquivos abrangidos, inclusive os que tinham ajuste individual. Sem prioridade, ajustes individuais continuam válidos. Original individual sempre prevalece. Subpastas com configuração própria mantêm suas regras. O ganho manual é aplicado depois da normalização. Para força direta, escolha Ganho direto. Trilha e marcadores não mudam. FFmpeg necessário para tratamento.",&dlg);note->setWordWrap(true);root.addWidget(note);
    QDialogButtonBox buttons(QDialogButtonBox::Save|QDialogButtonBox::Cancel,&dlg);root.addWidget(&buttons);QObject::connect(&buttons,&QDialogButtonBox::accepted,&dlg,&QDialog::accept);QObject::connect(&buttons,&QDialogButtonBox::rejected,&dlg,&QDialog::reject);if(dlg.exec()!=QDialog::Accepted)return false;
    if(s.value(speechKey,"inherit")!=speechMode.currentData()){s.setValue(speechKey,speechMode.currentData());++catarina::speech::revision();}
    const auto selected=mode.currentData().toString();if(selected=="inherit")s.remove(key+"mode");else s.setValue(key+"mode",selected);s.setValue(key+"compress",compressor.isChecked());s.setValue(key+"gain_compress",compressor.isChecked());s.setValue(key+"force_files",forceFolder.isChecked());s.setValue(key+"style",style.currentIndex());s.setValue(key+"target",target.value());s.setValue(key+"gain_db",gain.value());
    auto dirs=s.value("audio_fx/folders").toStringList();catarina::processing::remember(dirs,catarina::processing::clean(path),(selected=="on"||selected=="up"||selected=="gain"));s.setValue("audio_fx/folders",dirs);s.sync();++catarina::processing::readyEpoch();catarina::processing::scan({},QStringList{catarina::processing::clean(path)});return true;
}

}
