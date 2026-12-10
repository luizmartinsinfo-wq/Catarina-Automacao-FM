#include "backupmanager.hpp"
#include <QApplication>
#include <QCoreApplication>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLockFile>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QVBoxLayout>
#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <tlhelp32.h>
#endif

namespace {
bool anotherCatarinaRunning(){
#ifdef Q_OS_WIN
 HANDLE snap=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
 if(snap==INVALID_HANDLE_VALUE)return true; // sem certeza, nao alterar a grade
 PROCESSENTRY32W entry{};entry.dwSize=sizeof(entry);
 bool found=false;
 if(Process32FirstW(snap,&entry))do{
    const QString exe=QString::fromWCharArray(entry.szExeFile).toLower();
    if(exe=="catarinaautomacaofm.exe" || exe.startsWith("catarinafm_r21")){
       found=true;break;
    }
 }while(Process32NextW(snap,&entry));
 CloseHandle(snap);
 return found;
#else
 return false;
#endif
}
}
int main(int argc,char** argv){
 QApplication app(argc,argv);
 QCoreApplication::setOrganizationName("Radio Catarina FM");
 QCoreApplication::setApplicationName("Catarina Automacao FM Qt R21Z18D PONTUALIDADE PREVISAO 72H");
 const QString data=QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
 const QString local=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
 QLockFile lock(QDir(local).filePath("CATARINA_R21Z18D_RESTAURADOR.lock"));
 lock.setStaleLockTime(0);
 if(anotherCatarinaRunning() || !QDir().mkpath(local)||!lock.tryLock(0)){
   QMessageBox::critical(nullptr,"Restauracao bloqueada",
     "Foi detectado um Catarina em execucao, ou nao foi possivel verificar a instancia. "
     "Feche todas as versoes do Catarina antes de restaurar dados. Nenhum arquivo foi alterado.");
   return 2;
 }
 const QString folder=QFileDialog::getExistingDirectory(nullptr,"Selecione a pasta Catarina_Backup_...", 
   QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation),QFileDialog::ShowDirsOnly);
 if(folder.isEmpty())return 0;
 const auto check=CatarinaBackup::verify(folder);
 if(!check.ok){QMessageBox::critical(nullptr,"Backup invalido",check.error);return 3;}
 QDialog dlg;
 dlg.setWindowTitle("Catarina R21Z18D - Recuperar dados sem audios");
 dlg.resize(740,330);
 auto* layout=new QVBoxLayout(&dlg);
 layout->addWidget(new QLabel(QString("BACKUP VERIFICADO: %1 arquivos SHA-256 validos.\n"
   "Selecione os destinos de GRADE, MAPA e RDS. Os audios (MP3/WAV) devem ser copiados separadamente.\n"
   "O AR permanecera PARADO na primeira abertura.").arg(check.files)));
 auto* form=new QFormLayout;
 const QString documents=QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
 const QString defaults[]={documents+"/Catarina Automacao FM/GRADE",
   documents+"/Catarina Automacao FM/MAPA",
   QCoreApplication::applicationDirPath()+"/RDS"};
 QLineEdit* edits[3]={};
 const QString labels[]={"Pasta GRADE / TXT","Pasta MAPA / TXT","Pasta RDS / TXT"};
 for(int i=0;i<3;++i){
   auto* row=new QWidget(&dlg);
   auto* h=new QHBoxLayout(row);h->setContentsMargins(0,0,0,0);
   edits[i]=new QLineEdit(row);
   // Reusar local antigo somente se existir: pode ser outra letra apos formatacao.
   const QString source=check.originalRoots.value(i+2);
   edits[i]->setText(QFileInfo(source).isDir()?source:defaults[i]);
   auto* browse=new QPushButton("Procurar",row);
   QObject::connect(browse,&QPushButton::clicked,row,[&,i]{
       const auto chosen=QFileDialog::getExistingDirectory(&dlg,"Escolha o destino",edits[i]->text());
       if(!chosen.isEmpty())edits[i]->setText(chosen);
   });
   h->addWidget(edits[i],1);h->addWidget(browse);
   form->addRow(labels[i]+":",row);
 }
 layout->addLayout(form);
 layout->addWidget(new QLabel("Observacao: apos restaurar, confira os caminhos do Acervo e as placas de audio antes de transmitir."));
 auto* buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel,&dlg);
 buttons->button(QDialogButtonBox::Ok)->setText("RESTAURAR DADOS VERIFICADOS");
 QObject::connect(buttons,&QDialogButtonBox::accepted,&dlg,&QDialog::accept);
 QObject::connect(buttons,&QDialogButtonBox::rejected,&dlg,&QDialog::reject);
 layout->addWidget(buttons);
 if(dlg.exec()!=QDialog::Accepted)return 0;
 if(QMessageBox::warning(nullptr,"Confirmar recuperacao",
   "O Catarina esta fechado? Esta operacao restaura dados e ajustes, substituindo arquivos existentes.\n"
   "Os arquivos atuais serao protegidos antes da substituicao.\n\n"
   "NAO restaura MP3/WAV nem ativa a saida AR. Continuar?",
   QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return 0;
 const CatarinaBackup::RestoreTargets targets{data,local,
   edits[0]->text().trimmed(),edits[1]->text().trimmed(),edits[2]->text().trimmed()};
 const auto result=CatarinaBackup::restore(folder,targets);
 if(!result.ok){QMessageBox::critical(nullptr,"Recuperacao incompleta",result.error);return 4;}
 QSettings s;
 s.setValue("recuperacao/precisa_conferir_audio",true);
 s.setValue("recuperacao/ultimo_backup_restaurado",QDateTime::currentDateTime().toString(Qt::ISODate));
 s.sync();
 QMessageBox::information(nullptr,"Dados recuperados",
   QString("%1 arquivos/configuracoes recuperados.\n\n"
   "Originais anteriores protegidos em:\n%2\n\n"
   "Copie suas pastas de audios separadamente. Verifique Acervo, Hora Certa, GRADE/MAPA, "
   "placas e volumes antes de colocar no AR.").arg(result.copied).arg(result.directory));
 return 0;
}
