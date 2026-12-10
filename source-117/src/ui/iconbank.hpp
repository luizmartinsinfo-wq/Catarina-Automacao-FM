#pragma once
#include <QColor>
#include <QDialog>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QIcon>
#include <QLabel>
#include <QPushButton>
#include <QToolButton>
#include <QScrollArea>
#include <QStringList>
#include <QVBoxLayout>
#include <QSettings>
#include <QFileInfo>
#include <QButtonGroup>
#include <QVector>
#include <QFileDialog>
#include <QImageReader>
#include <QImage>
#include <QCache>
#include <QDir>
#include <QStandardPaths>
#include <QSaveFile>
#include <QUuid>
#include <QMessageBox>
#include <QSpinBox>
#include <QPixmap>
#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#endif

namespace catarina::icons {
inline const QStringList& all(){
    static const QStringList keys={"music","notes","microphone","headphones","vinheta","commercial",
        "radio","guitar","weather","sun","cloud","rain","news","file","txt","jingle","pause",
        "clock","folder","vinyl","playlist","sport","phone","podcast"};
    return keys;
}
inline QString label(const QString& id){
    static const QStringList names={"Notas musicais","Música 2","Microfone","Fones","Vinheta V",
        "Comercial","Rádio","Violão","Clima","Sol","Nuvem","Chuva","Notícia","Arquivo",
        "Texto / TXT","Jingle","Pausa","Relógio","Pasta","Vinil","Playlist","Esporte","Telefone","Podcast"};
    const int i=all().indexOf(id);return i>=0?names.at(i):id;
}
inline QString forCategory(const QString& type){
    if(type=="MUSICA")return "music";
    if(type=="VINHETA")return "vinheta";
    if(type=="COMERCIAL")return "commercial";
    if(type=="TRILHA")return "guitar";
    if(type=="LOCUCAO")return "microphone";
    if(type=="JINGLE")return "jingle";
    if(type=="CHAMADA")return "radio";
    if(type=="LEITURA")return "news";
    if(type=="SPOT")return "podcast";
    if(type=="COMANDO")return "pause";
    if(type=="HORA_CERTA")return "clock";
    return "folder";
}
inline QIcon icon(const QString& id){
    static QCache<QString,QIcon> cache(256);
    if(auto* found=cache.object(id))return *found;
    if(id.startsWith("file:")||id.startsWith("imagem:")){
        const QString path=id.startsWith("file:")?id.mid(5):id.mid(7);
        if(QFileInfo(path).isFile()){QIcon result(path);if(!result.isNull()){cache.insert(id,new QIcon(result));return result;}}
    }
    QString mapped=id;
    if(id=="♫"||id=="♪"||id=="♬")mapped="music";
    if(id=="✦"||id=="V")mapped="vinheta";
    if(id=="◈"||id=="C")mapped="commercial";
    if(id=="🎙"||id=="🎤")mapped="microphone";
    if(id=="☀")mapped="sun";
    if(id=="TXT")mapped="txt";
    const QString key=all().contains(mapped)?mapped:QStringLiteral("folder");
    QIcon result(":/icons/"+key+".png");cache.insert(id,new QIcon(result));return result;
}
// Persistir uma cópia pequena, sem depender da DLL ou imagem original.
inline QString importImage(const QImage& source){
    if(source.isNull())return {};
    const QImage image=source.scaled(128,128,Qt::KeepAspectRatio,Qt::SmoothTransformation);
    QDir dir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    if(!dir.mkpath("icones_personalizados"))return {};
    const QString path=dir.filePath("icones_personalizados/"+QUuid::createUuid().toString(QUuid::WithoutBraces)+".png");
    QSaveFile file(path);
    if(!file.open(QIODevice::WriteOnly)||!image.save(&file,"PNG")||!file.commit())return {};
    return "file:"+path;
}
inline QString choose(QWidget* owner,const QString& selected){
    QDialog dlg(owner);dlg.setWindowTitle("CATARINA FM • BANCO DE ÍCONES");dlg.resize(720,575);
    QVBoxLayout root(&dlg);auto* help=new QLabel("Escolha um ícone ilustrado. A seleção não altera arquivos de áudio.");
    root.addWidget(help);
    QString imported;
    auto* external=new QPushButton("IMPORTAR IMAGEM (PNG / ICO / JPG / SVG)...",&dlg);
    root.addWidget(external);
    QObject::connect(external,&QPushButton::clicked,&dlg,[&]{
        const auto path=QFileDialog::getOpenFileName(&dlg,"Escolher imagem",{},"Imagens (*.png *.ico *.jpg *.jpeg *.svg *.webp)");
        if(path.isEmpty())return;
        QImageReader reader(path);const QSize size=reader.size();
        if(size.isValid())reader.setScaledSize(size.scaled(128,128,Qt::KeepAspectRatio));
        imported=importImage(reader.read());
        if(imported.isEmpty())QMessageBox::warning(&dlg,"Ícone","Não foi possível importar esta imagem.");else dlg.accept();
    });
#ifdef Q_OS_WIN
    auto* dll=new QPushButton("IMPORTAR DE BIBLIOTECA DLL / ICL...",&dlg);root.addWidget(dll);
    QObject::connect(dll,&QPushButton::clicked,&dlg,[&]{
        const auto path=QFileDialog::getOpenFileName(&dlg,"Banco de ícones",{},"Bibliotecas (*.dll *.icl *.exe)");
        if(path.isEmpty())return;
        const auto native=QDir::toNativeSeparators(path).toStdWString();
        const UINT count=ExtractIconExW(native.c_str(),-1,nullptr,nullptr,0);
        if(!count||count==UINT(-1)){QMessageBox::warning(&dlg,"Ícones","Nenhum ícone encontrado.");return;}
        QDialog picker(&dlg);picker.setWindowTitle("Ícones da biblioteca");picker.resize(600,450);
        QVBoxLayout layout(&picker);auto* area=new QScrollArea(&picker);area->setWidgetResizable(true);
        auto* panel=new QWidget(area);auto* choices=new QGridLayout(panel);area->setWidget(panel);layout.addWidget(area);
        // Limitar a memória da galeria. Páginas permitem acessar bibliotecas grandes.
        auto* pageBox=new QSpinBox(&picker);pageBox->setRange(1,int((quint64(count)+95)/96));layout.addWidget(pageBox);
        QImage chosen;
        auto populate=[&]{
            while(auto* child=choices->takeAt(0)){delete child->widget();delete child;}
            const UINT first=UINT(pageBox->value()-1)*96;
            for(UINT n=first;n<count&&n<first+96;++n){
                HICON handle=nullptr;
                if(ExtractIconExW(native.c_str(),int(n),&handle,nullptr,1)!=1||!handle)continue;
                const QImage image=QImage::fromHICON(handle);DestroyIcon(handle);
                if(image.isNull())continue;
                auto* b=new QToolButton(panel);b->setIcon(QIcon(QPixmap::fromImage(image)));b->setIconSize(QSize(40,40));
                b->setToolTip(QString::number(n));choices->addWidget(b,int(n-first)/8,int(n-first)%8);
                QObject::connect(b,&QToolButton::clicked,&picker,[&,image]{chosen=image;picker.accept();});
            }
        };
        QObject::connect(pageBox,&QSpinBox::valueChanged,&picker,[&](int){populate();});populate();
        if(picker.exec()==QDialog::Accepted){imported=importImage(chosen);if(!imported.isEmpty())dlg.accept();}
    });
#endif
    auto* scroll=new QScrollArea(&dlg);scroll->setWidgetResizable(true);
    auto* body=new QWidget(scroll);auto* grid=new QGridLayout(body);
    grid->setSpacing(9);grid->setContentsMargins(10,10,10,10);
    QButtonGroup group(&dlg);group.setExclusive(true);
    int i=0;
    for(const auto& name:all()){
        auto* b=new QToolButton(body);b->setCheckable(true);b->setIcon(icon(name));b->setIconSize(QSize(62,62));
        b->setText(label(name));b->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        b->setMinimumSize(120,100);
        b->setStyleSheet("QToolButton{background:#21344b;border:1px solid #36516a;border-radius:12px;"
                         "color:#e3f2ff;padding:7px;font-size:11px;} QToolButton:checked{border:3px solid #66bcec;"
                         "background:#365d7c;} QToolButton:hover{background:#30526d;}");
        b->setChecked(name==selected);group.addButton(b,i);
        grid->addWidget(b,i/5,i%5);++i;
    }
    scroll->setWidget(body);root.addWidget(scroll,1);
    auto* actions=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel,&dlg);
    QObject::connect(actions,&QDialogButtonBox::accepted,&dlg,&QDialog::accept);
    QObject::connect(actions,&QDialogButtonBox::rejected,&dlg,&QDialog::reject);
    root.addWidget(actions);
    if(dlg.exec()!=QDialog::Accepted)return {};
    if(!imported.isEmpty())return imported;
    const int id=group.checkedId();return id>=0?all().at(id):QString();
}
inline QString readFolder(const QString& id,const QString& type){
    return QSettings().value("biblioteca/pastas/"+id+"/icone",forCategory(type)).toString();
}
inline void saveFolder(const QString& id,const QString& iconId){
    QSettings settings;settings.setValue("biblioteca/pastas/"+id+"/icone",iconId);settings.sync();
}
}
