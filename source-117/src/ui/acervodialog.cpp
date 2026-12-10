#include "acervodialog.hpp"
#include "library_groups.hpp"
#include "catalog_scan_worker.hpp"
#include <QtConcurrent/QtConcurrentRun>
#include <QFutureWatcher>
#include <QApplication>
#include <deque>
#include <functional>
#include <QProgressBar>
#include <atomic>
#include <optional>
#include <QTimer>
#include <QHash>
#include <utility>
#include "audio_catalog.hpp"
#include "registered_folders.hpp"
#include "markerdialog.hpp"
#include "iconbank.hpp"

#include <QAbstractItemView>
#include <QItemSelectionModel>
#include <QComboBox>
#include <QColor>
#include <QToolButton>
#include <QCursor>
#include <QMenu>
#include <QDialog>
#include <QFileDialog>
#include <QGridLayout>
#include <QGroupBox>
#include <QFrame>
#include <QScrollArea>
#include <QScrollBar>
#include <QStackedWidget>
#include <QCheckBox>
#include <QSpinBox>
#include <QDesktopServices>
#include <QDateTime>
#include <QUrl>
#include <QPixmap>
#include <QSizePolicy>
#include <QSignalBlocker>
#include <QDir>
#include <QFileInfo>
#include <QButtonGroup>
#include <QVector>
#include <QFont>
#include <QPainter>
#include <QStyle>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QSettings>
#include <QSplitter>
#include <QApplication>
#include <QSizePolicy>
#include <QDateEdit>
#include <QTimeEdit>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QItemSelectionModel>
#include <QScrollBar>
#include <QMediaPlayer>
#include <QAudioOutput>
#include <QAudioDevice>
#include <QMediaDevices>
#include <QSlider>
#include <algorithm>
#include <unordered_map>

namespace {
namespace lg=catarina::librarygroups;
using catarina::catalog::Catalog;
using catarina::catalog::FolderRegistry;
using catarina::catalog::Record;
using catarina::catalog::FolderEntry;
// The scan is read-only until the operator-side commit. Cancel closes the
// progress dialog immediately; a blocked disk read cannot publish later.
std::atomic_bool manualScanBusy{false};
class ScanProgress final : public QDialog {
public:
    explicit ScanProgress(QWidget* parent):QDialog(parent){
        setWindowTitle("Acervo — processando");setWindowModality(Qt::ApplicationModal);
        auto* layout=new QVBoxLayout(this);
        layout->addWidget(new QLabel("Lendo arquivos em segundo plano. Você pode cancelar sem gravar.",this));
        auto* progress=new QProgressBar(this);progress->setRange(0,0);layout->addWidget(progress);
        auto* cancel=new QPushButton("CANCELAR LEITURA",this);layout->addWidget(cancel);
        connect(cancel,&QPushButton::clicked,this,&QDialog::reject);
        resize(500,135);
    }
};
std::shared_ptr<catarina::catalog::PreparedScan> scanInBackground(QWidget* parent,const std::string& id,bool transfer){
    if(manualScanBusy.exchange(true)){
        QMessageBox::information(parent,"Acervo","Uma leitura anterior ainda está finalizando. Nenhum vínculo foi gravado por ela após cancelar.");return {};
    }
    ScanProgress progress(parent);
    QFutureWatcher<std::shared_ptr<catarina::catalog::PreparedScan>> watcher;
    QObject::connect(&watcher,&QFutureWatcherBase::finished,&progress,&QDialog::accept);
    const auto c=catalogDataFile(), f=registeredFoldersFile();
    bool launched=false;
    QTimer::singleShot(0,&progress,[&]{
        launched=true;
        watcher.setFuture(QtConcurrent::run([c,f,id,transfer]{
            struct Release {~Release(){manualScanBusy.store(false);}} release;
            return catarina::catalog::prepareFolderScan(c,f,id,transfer);
        }));
    });
    const auto result=progress.exec();
    if(!launched)manualScanBusy.store(false);
    if(result!=QDialog::Accepted||!watcher.isFinished())return {};
    try{return watcher.result();}catch(...){
        QMessageBox::warning(parent,"Acervo","Falha na leitura. Nenhum cadastro alterado.");return {};
    }
}

// Availability probes are separate from the table. At most one worker and one
// latest request; old results cannot paint a new folder or a new filter.
struct AvailabilityRequest {
    quint64 generation=0;
    std::vector<Record> records;
    std::unordered_map<std::string,int> codeCounts;
};
struct AvailabilityResult {
    quint64 generation=0;
    QHash<QString,QString> states;
};
class AvailabilityChecker final : public QObject {
public:
    explicit AvailabilityChecker(QTableWidget* table):QObject(table),table_(table){
        connect(&watcher_,&QFutureWatcherBase::finished,this,[this]{
            running_=false;
            try{
                const auto result=watcher_.result();
                if(result.generation==generation_){
                    const QSignalBlocker blocker(table_);table_->setUpdatesEnabled(false);
                    for(int row=0;row<table_->rowCount();++row){
                        auto* key=table_->item(row,0);auto* cell=table_->item(row,2);
                        if(!key||!cell)continue;
                        const auto text=result.states.value(key->data(Qt::UserRole).toString(),"NÃO VERIFICADO");
                        cell->setText(text);cell->setToolTip(text);
                        if(text.startsWith("RODÍZIO")||text.startsWith("GRUPO DE SORTEIO"))cell->setForeground(QColor("#8ed6ac"));
                        else if(text!="DISPONÍVEL")cell->setForeground(QColor("#ffb569"));
                        else cell->setForeground(QColor("#dbeefa"));
                    }
                    table_->setUpdatesEnabled(true);
                    table_->resizeRowsToContents();
                }
            }catch(...){table_->setUpdatesEnabled(true);}
            start();
        });
    }
    void request(AvailabilityRequest request){
        request.generation=++generation_;pending_=std::move(request);start();
    }
private:
    void start(){
        if(running_||!pending_)return;
        auto request=std::move(*pending_);pending_.reset();running_=true;
        watcher_.setFuture(QtConcurrent::run([request=std::move(request)]{
            AvailabilityResult out;out.generation=request.generation;
            std::unordered_map<std::string,bool> available;
            std::unordered_map<std::string,int> commercialCounts;
            const auto now=QDateTime::currentDateTime();const auto today=now.date().toString(Qt::ISODate).toStdString();
            const int minute=now.time().hour()*60+now.time().minute();
            for(const auto& r:request.records){
                const bool present=Catalog::available(r);available.emplace(r.id,present);
                if(present&&r.category=="COMERCIAL"&&Catalog::inValidity(r,today,minute))++commercialCounts[r.code];
            }
            for(const auto& r:request.records){
                QString state="DISPONÍVEL";
                if(!available.at(r.id))state="ITEM NÃO ENCONTRADO";
                else if(!Catalog::inValidity(r,today,minute))state="FORA DO PRAZO";
                else if(r.category=="COMERCIAL")state=QStringLiteral("RODÍZIO (%1)").arg(commercialCounts[r.code]);
                else if(const auto it=request.codeCounts.find(r.code);it!=request.codeCounts.end()&&it->second>1)
                    state=QStringLiteral("GRUPO DE SORTEIO (%1)").arg(it->second);
                out.states.insert(catarinaText(r.id),state);
            }
            return out;
        }));
    }
    QTableWidget* table_;
    QFutureWatcher<AvailabilityResult> watcher_;
    std::optional<AvailabilityRequest> pending_;
    quint64 generation_=0;
    bool running_=false;
};
QString displayType(const std::string& type) {
    if(type=="MUSICA")return "MÚSICAS";
    if(type=="VINHETA")return "VINHETAS";
    if(type=="COMERCIAL")return "COMERCIAIS (MAPA)";
    if(type=="LOCUCAO")return "LOCUÇÕES";
    if(type=="HORA_CERTA")return "HORA CERTA";
    if(type=="TRILHA")return "TRILHAS";
    if(type=="JINGLE")return "JINGLES";
    if(type=="CHAMADA")return "CHAMADAS";
    if(type=="SPOT")return "SPOTS";
    return QString::fromStdString(type);
}
QString suggestedCode(const QString& type) {
    if(type=="MUSICA")return "MUSIC";
    if(type=="VINHETA")return "VHT";
    if(type=="COMERCIAL")return "COMERCIAIS";
    if(type=="TRILHA")return "TRL";
    if(type=="JINGLE")return "JINGLE";
    if(type=="CHAMADA")return "CHAMADA";
    if(type=="SPOT")return "SPOT";
    if(type=="LOCUCAO")return "LOCUCAO";
    if(type=="HORA_CERTA")return "HORA";
    if(type=="GERAL")return "GERAL";
    return {};
}
}
std::filesystem::path catarinaPathFromQt(const QString& input) {
#ifdef _WIN32
    return std::filesystem::path(input.toStdWString());
#else
    const auto utf8=input.toUtf8();
    return std::filesystem::path(std::u8string(
        reinterpret_cast<const char8_t*>(utf8.constData()),static_cast<std::size_t>(utf8.size())));
#endif
}
QString catarinaText(const std::string& s) {
    return QString::fromUtf8(s.data(),static_cast<qsizetype>(s.size()));
}
std::filesystem::path catalogDataFile() {
    return catarinaPathFromQt(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
                             +"/acervo_pastas_v3.txt");
}
std::filesystem::path registeredFoldersFile() {
    return catarinaPathFromQt(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
                             +"/pastas_cadastradas_v1.txt");
}
std::filesystem::path fixedSelectionsFile() {
    return catarinaPathFromQt(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
                             +"/sorteios_fixos_v1.txt");
}

void showAcervoDialog(QWidget* parent,const QByteArray& forbiddenArDeviceId) {
    QDialog dlg(parent);
    dlg.setObjectName("catarinaAcervoR21T");
    dlg.setWindowTitle("Catarina Automação FM — Cadastro do Acervo | 1.0.17");
    dlg.resize(1450,860);
    dlg.setMinimumSize(1030,690);
    dlg.setStyleSheet(R"QSS(
        QDialog#catarinaAcervoR21T {background:#091522;color:#edf6ff;font-family:'Segoe UI',Arial;}
        QDialog#catarinaAcervoR21T QWidget {font-family:'Segoe UI',Arial;}
        QFrame#acervoRail {background:#0b2035;border-right:1px solid #24465c;}
        QFrame#acervoHero {background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 #132d4b,stop:0.73 #0b2440,stop:1 #0a324b);border:1px solid #274c6a;border-radius:15px;}
        QFrame#acervoCard {background:#142335;border:1px solid #344b68;border-radius:14px;}
        QFrame#acervoPreview {background:#1a2740;border:2px solid #8b5bdc;border-radius:13px;}
        QFrame#acervoStrip {background:#15293d;border:1px solid #365575;border-radius:12px;}
        QLabel#acervoHeading {color:#f5f9ff;font-size:19px;font-weight:800;}
        QLabel#acervoH2 {color:#eaf4ff;font-size:16px;font-weight:800;}
        QLabel#acervoCaption {color:#a9c3d8;font-size:11px;}
        QLabel#acervoFieldLabel {color:#e2f0ff;font-size:12px;font-weight:700;}
        QLabel#acervoStatus {color:#8ce0bd;font-size:11px;font-weight:600;}
        QLabel#acervoPreviewName {color:#ffffff;font-size:18px;font-weight:800;}
        QLabel#acervoPreviewMeta {color:#b6d0e9;font-size:12px;}
        QPushButton,QToolButton {background:#253c54;border:1px solid #496583;border-radius:9px;color:#ebf5ff;padding:4px 7px;font-size:11px;font-weight:700;}
        QPushButton:hover,QToolButton:hover {background:#325b77;border-color:#74c5f5;}
        QPushButton:disabled,QToolButton:disabled {color:#8298ab;background:#192a3c;border-color:#2c4155;}
        QPushButton#railAction {background:transparent;border:1px solid transparent;text-align:left;padding:7px 5px;font-size:11px;}
        QPushButton#railAction[active="true"] {background:#164a79;border-color:#267dc4;color:#ffffff;}
        QPushButton#acervoSave {background:#047b43;border:1px solid #10dc79;font-size:13px;}
        QPushButton#acervoSave:hover {background:#0a9855;}
        QPushButton#acervoBlue {background:#065e96;border-color:#15b7ec;}
        QPushButton#acervoDelete {background:#8f2732;border-color:#ed6269;}
        QPushButton#acervoNeutral {background:#33475d;border-color:#687f97;}
        QLineEdit,QComboBox,QSpinBox {background:#101e31;border:1px solid #58728f;border-radius:8px;color:#eff8ff;padding:3px 6px;selection-background-color:#246da0;font-size:12px;min-height:20px;}
        QLineEdit:focus,QComboBox:focus,QSpinBox:focus {border:1px solid #25b8fa;}
        QComboBox QAbstractItemView {background:#14293b;color:#ffffff;selection-background-color:#27658f;}
        QToolButton#acervoCategory {min-height:74px;background:#1c2e45;border:1px solid #405977;border-radius:10px;padding:6px;font-size:11px;}
        QToolButton#acervoCategory[chosen="true"] {background:#1e486c;border:2px solid #40c9fa;}
        QCheckBox {spacing:10px;color:#cce2f2;font-size:12px;}
        QCheckBox::indicator {width:18px;height:18px;}
        QTableWidget {background:#101e2d;alternate-background-color:#172c40;color:#dbeefa;border:1px solid #36526b;border-radius:10px;gridline-color:#29425a;selection-background-color:#255c85;}
        QHeaderView::section {background:#263e59;color:#a6d4f3;padding:4px;border:none;border-right:1px solid #34516d;font-weight:800;font-size:10px;}
        QScrollArea {background:transparent;border:0;}
        QScrollBar:vertical {background:#142337;width:11px;margin:0;}
        QScrollBar::handle:vertical {background:#4f7490;border-radius:5px;min-height:30px;}
        QScrollBar:horizontal {background:#142337;height:11px;}
        QScrollBar::handle:horizontal {background:#4f7490;border-radius:5px;min-width:30px;}
    )QSS");
    auto* outer=new QVBoxLayout(&dlg);
    outer->setContentsMargins(6,5,6,5);outer->setSpacing(5);

    auto* hero=new QFrame(&dlg);hero->setObjectName("acervoHero");hero->setMinimumHeight(48);
    auto* heroRow=new QHBoxLayout(hero);heroRow->setContentsMargins(9,4,9,4);heroRow->setSpacing(8);
    auto* heroIcon=new QLabel(hero);heroIcon->setPixmap(catarina::icons::icon("music").pixmap(36,36));
    heroIcon->setFixedSize(38,38);heroIcon->setAlignment(Qt::AlignCenter);heroRow->addWidget(heroIcon);
    auto* heroTexts=new QVBoxLayout;heroTexts->setSpacing(1);
    auto* title=new QLabel("Cadastro do Acervo",hero);title->setObjectName("acervoHeading");heroTexts->addWidget(title);
    auto* subtitle=new QLabel("Biblioteca da rádio  •  Organização de pastas, categorias, códigos e ícones",hero);
    subtitle->setObjectName("acervoCaption");subtitle->setWordWrap(true);heroTexts->addWidget(subtitle);
    heroRow->addLayout(heroTexts,1);
    auto* identity=new QLabel("CATARINA FM\nACERVO • 1.0.17",hero);
    identity->setStyleSheet("color:#8fcef4;font-weight:800;letter-spacing:1px;font-size:12px;");
    identity->setAlignment(Qt::AlignRight|Qt::AlignVCenter);heroRow->addWidget(identity);
    auto* studioMic=new QLabel(hero);
    studioMic->setFixedSize(34,38);
    studioMic->setPixmap(catarina::icons::icon("microphone").pixmap(32,32));
    studioMic->setAlignment(Qt::AlignCenter);heroRow->addWidget(studioMic);
    outer->addWidget(hero);

    auto* body=new QHBoxLayout;body->setSpacing(10);
    auto* rail=new QFrame(&dlg);rail->setObjectName("acervoRail");rail->setFixedWidth(142);
    auto* railLayout=new QVBoxLayout(rail);railLayout->setContentsMargins(4,6,4,6);railLayout->setSpacing(4);
    auto* railTitle=new QLabel("BIBLIOTECA",rail);
    railTitle->setStyleSheet("color:#53c5f8;font-weight:900;letter-spacing:1.5px;padding:6px;");
    railLayout->addWidget(railTitle);
    auto* tabRegister=new QPushButton("♫  Cadastro",rail);tabRegister->setObjectName("railAction");
    auto* tabFolders=new QPushButton("▣  Pastas e áudios",rail);tabFolders->setObjectName("railAction");
    railLayout->addWidget(tabRegister);railLayout->addWidget(tabFolders);
    railLayout->addStretch();
    auto* railFoot=new QLabel("Pastas cadastradas não são\nmovidas ou renomeadas\npor esta tela.",rail);
    railFoot->setObjectName("acervoCaption");railFoot->setWordWrap(true);railLayout->addWidget(railFoot);
    body->addWidget(rail);
    auto* pages=new QStackedWidget(&dlg);body->addWidget(pages,1);
    outer->addLayout(body,1);

    auto* editorScroll=new QScrollArea(pages);editorScroll->setWidgetResizable(true);
    editorScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* editor=new QWidget(editorScroll);
    auto* editRoot=new QVBoxLayout(editor);editRoot->setContentsMargins(2,0,2,4);editRoot->setSpacing(12);
    auto* columns=new QHBoxLayout;columns->setSpacing(12);
    auto fieldLabel=[&](const QString& label,QWidget* parent){
        auto* w=new QLabel(label,parent);w->setObjectName("acervoFieldLabel");return w;
    };
    auto* mainFrame=new QFrame(editor);mainFrame->setObjectName("acervoCard");
    auto* mainCard=new QVBoxLayout(mainFrame);mainCard->setContentsMargins(18,16,18,18);mainCard->setSpacing(10);
    auto* primaryHeading=new QLabel("✦  Informações principais",mainFrame);
    primaryHeading->setObjectName("acervoH2");mainCard->addWidget(primaryHeading);
    auto* primaryCaption=new QLabel("Cadastre uma pasta de áudio ou personalize uma pasta já existente.",mainFrame);
    primaryCaption->setObjectName("acervoCaption");mainCard->addWidget(primaryCaption);
    auto* folderName=new QLineEdit(mainFrame);folderName->setPlaceholderText("Ex.: Músicas Nacionais");
    mainCard->addWidget(fieldLabel("Nome de exibição da pasta",mainFrame));mainCard->addWidget(folderName);

    auto* folderType=new QComboBox(mainFrame);
    for(const auto& type:Catalog::categories())if(type!="OUTRO")
        folderType->addItem(catarina::icons::icon(catarina::icons::forCategory(catarinaText(type))),
                            displayType(type),catarinaText(type));
    mainCard->addWidget(fieldLabel("Categoria da pasta",mainFrame));mainCard->addWidget(folderType);
    // Categoria técnica preservada para MAPA, mixagem e comandos. A Biblioteca agrupa em três seções.
    QVector<QToolButton*> categories;
    auto* groupHint=new QLabel("Categoria técnica: define as regras de áudio. O grupo visual é escolhido separadamente.",mainFrame);
    groupHint->setWordWrap(true);mainCard->addWidget(groupHint);
    mainCard->addWidget(fieldLabel("Caminho da pasta",mainFrame));
    auto* pathRow=new QHBoxLayout;pathRow->setSpacing(7);
    auto* folderPath=new QLineEdit(mainFrame);folderPath->setPlaceholderText("Selecione a pasta de áudio (sem subpastas)");
    auto* pickFolder=new QPushButton("Procurar",mainFrame);pickFolder->setMinimumWidth(86);
    auto* openFolder=new QPushButton("Abrir pasta",mainFrame);
    pathRow->addWidget(folderPath,1);pathRow->addWidget(pickFolder);pathRow->addWidget(openFolder);
    mainCard->addLayout(pathRow);
    auto* codeRow=new QHBoxLayout;codeRow->setSpacing(10);
    auto* codeBox=new QVBoxLayout;codeBox->setSpacing(6);
    auto* folderCode=new QLineEdit("MUSIC",mainFrame);folderCode->setMaxLength(10);
    folderCode->setPlaceholderText("Ex.: MUSIC, VHT, JINGLE");
    codeBox->addWidget(fieldLabel("Código / identificação",mainFrame));codeBox->addWidget(folderCode);
    codeRow->addLayout(codeBox,2);
    auto* iconBox=new QVBoxLayout;iconBox->setSpacing(6);
    iconBox->addWidget(fieldLabel("Ícone da pasta",mainFrame));
    QString pendingIcon=catarina::icons::forCategory(folderType->currentData().toString());
    auto* iconButton=new QToolButton(mainFrame);iconButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    iconButton->setText("Escolher ícone");iconButton->setIconSize(QSize(32,32));
    iconButton->setIcon(catarina::icons::icon(pendingIcon));
    iconBox->addWidget(iconButton);codeRow->addLayout(iconBox,1);mainCard->addLayout(codeRow);
    auto* importedImage=new QPushButton("Imagem personalizada...",mainFrame);
    importedImage->setToolTip("Escolher PNG, JPEG ou WEBP para o ícone da pasta");
    mainCard->addWidget(importedImage,0,Qt::AlignLeft);
    columns->addWidget(mainFrame,7);

    auto* rightColumn=new QVBoxLayout;rightColumn->setSpacing(12);
    auto* displayFrame=new QFrame(editor);displayFrame->setObjectName("acervoCard");
    auto* displayCard=new QVBoxLayout(displayFrame);displayCard->setContentsMargins(17,16,17,17);displayCard->setSpacing(11);
    auto* displayTitle=new QLabel("◉  Exibição na Biblioteca",displayFrame);displayTitle->setObjectName("acervoH2");
    displayCard->addWidget(displayTitle);
    auto* visibleCheck=new QCheckBox("Mostrar na Biblioteca",displayFrame);visibleCheck->setChecked(true);
    displayCard->addWidget(visibleCheck);
    auto* colorLabel=fieldLabel("Cor de destaque",displayFrame);displayCard->addWidget(colorLabel);
    auto* folderColor=new QComboBox(displayFrame);
    struct FolderColor {const char* label;const char* hex;};
    const FolderColor palette[]={{"Roxo","#a369f5"},{"Azul","#48b4ff"},{"Verde","#48d68c"},
        {"Laranja","#ffa64d"},{"Ciano","#4ed4d9"},{"Rosa","#f17ba7"},{"Neutro","#b0bfce"}};
    for(const auto& c:palette){
        QPixmap square(22,22);square.fill(Qt::transparent);
        QPainter painter(&square);painter.setPen(Qt::NoPen);painter.setBrush(QColor(c.hex));
        painter.drawRoundedRect(QRect(2,2,18,18),5,5);painter.end();
        folderColor->addItem(QIcon(square),QString::fromUtf8(c.label),QString::fromLatin1(c.hex));
    }
    displayCard->addWidget(folderColor);
    displayCard->addWidget(fieldLabel("Grupo de organização na Biblioteca",displayFrame));
    auto* groupRow=new QHBoxLayout;
    auto* folderGroup=new QComboBox(displayFrame);
    auto* manageGroups=new QPushButton("GERENCIAR GRUPOS",displayFrame);
    groupRow->addWidget(folderGroup,1);groupRow->addWidget(manageGroups);
    displayCard->addLayout(groupRow);
    auto* sortInfo=new QLabel("Grupos na ordem escolhida; pastas A–Z dentro de cada grupo.",displayFrame);
    sortInfo->setWordWrap(true);
    sortInfo->setObjectName("acervoCaption");
    displayCard->addWidget(sortInfo);
    // Valor de compatibilidade das versoes anteriores; nao define mais a
    // posicao visual porque a Biblioteca ordena pastas pelo nome no grupo.
    auto* folderOrder=new QSpinBox(displayFrame);folderOrder->setRange(0,9999);folderOrder->setValue(100);
    folderOrder->hide();
    displayCard->addWidget(fieldLabel("Exibição do ícone",displayFrame));
    auto* folderMode=new QComboBox(displayFrame);
    folderMode->addItem("Pasta ilustrada (padrão)","padrao");
    folderMode->addItem("Pasta compacta (ícone menor)","compacto");
    displayCard->addWidget(folderMode);
    rightColumn->addWidget(displayFrame);

    auto* previewFrame=new QFrame(editor);previewFrame->setObjectName("acervoCard");
    auto* previewCard=new QVBoxLayout(previewFrame);previewCard->setContentsMargins(17,16,17,17);
    auto* previewTitle=new QLabel("◉  Prévia visual",previewFrame);
    previewTitle->setObjectName("acervoH2");previewCard->addWidget(previewTitle);
    auto* preview=new QFrame(previewFrame);preview->setObjectName("acervoPreview");
    auto* prevLayout=new QHBoxLayout(preview);prevLayout->setContentsMargins(13,17,13,17);prevLayout->setSpacing(11);
    auto* previewIcon=new QLabel(preview);previewIcon->setFixedSize(66,68);
    previewIcon->setAlignment(Qt::AlignCenter);prevLayout->addWidget(previewIcon);
    auto* prevText=new QVBoxLayout;prevText->setSpacing(4);
    auto* previewName=new QLabel("Nova pasta",preview);previewName->setObjectName("acervoPreviewName");
    previewName->setWordWrap(true);prevText->addWidget(previewName);
    auto* previewCategory=new QLabel(preview);previewCategory->setObjectName("acervoPreviewMeta");
    previewCategory->setWordWrap(true);prevText->addWidget(previewCategory);
    auto* previewCode=new QLabel(preview);previewCode->setObjectName("acervoPreviewMeta");prevText->addWidget(previewCode);
    auto* previewVisibility=new QLabel(preview);
    previewVisibility->setStyleSheet("color:#88ecc0;font-weight:800;font-size:11px;");
    prevText->addWidget(previewVisibility);prevLayout->addLayout(prevText,1);
    previewCard->addWidget(preview);rightColumn->addWidget(previewFrame);
    rightColumn->addStretch(1);columns->addLayout(rightColumn,4);
    editRoot->addLayout(columns);

    auto* actionFrame=new QFrame(editor);actionFrame->setObjectName("acervoStrip");
    auto* actionCard=new QVBoxLayout(actionFrame);actionCard->setContentsMargins(18,13,18,15);actionCard->setSpacing(10);
    auto* actionLabel=new QLabel("⚡  Ações",actionFrame);actionLabel->setObjectName("acervoH2");
    actionCard->addWidget(actionLabel);
    auto* actionRow=new QHBoxLayout;actionRow->setSpacing(9);
    auto* addFolder=new QPushButton("✓  SALVAR CADASTRO",actionFrame);addFolder->setObjectName("acervoSave");
    auto* clearForm=new QPushButton("LIMPAR",actionFrame);clearForm->setObjectName("acervoNeutral");
    auto* goFolders=new QPushButton("PASTAS CADASTRADAS",actionFrame);goFolders->setObjectName("acervoBlue");
    auto* refreshLibrary=new QPushButton("ATUALIZAR TODAS",actionFrame);
    for(auto* b:{addFolder,clearForm,goFolders,refreshLibrary})b->setMinimumHeight(27);
    actionRow->addWidget(addFolder,2);actionRow->addWidget(clearForm);actionRow->addWidget(goFolders,2);
    actionRow->addWidget(refreshLibrary);actionCard->addLayout(actionRow);editRoot->addWidget(actionFrame);
    auto* safeNote=new QLabel("Apenas esta pasta será cadastrada. Códigos e nomes de arquivos MP3/WAV não são modificados.\n"
        "Para alterar código ou local de uma pasta cadastrada, abra a seção Pastas e áudios.",editor);
    safeNote->setObjectName("acervoCaption");safeNote->setWordWrap(true);editRoot->addWidget(safeNote);
    editRoot->addStretch(1);
    editorScroll->setWidget(editor);pages->addWidget(editorScroll);

    auto* manage=new QWidget(pages);
    auto* manageRoot=new QVBoxLayout(manage);manageRoot->setContentsMargins(2,0,2,0);manageRoot->setSpacing(4);
    auto* manageHeading=new QLabel("Pastas cadastradas e áudios vinculados",manage);
    manageHeading->setObjectName("acervoH2");manageRoot->addWidget(manageHeading);
    auto* manageHint=new QLabel("Selecione uma pasta para atualizar, personalizar ou conferir os arquivos. O cadastro original permanece protegido.",manage);
    manageHint->setObjectName("acervoCaption");manageHint->setWordWrap(true);manageRoot->addWidget(manageHint);
    auto* lists=new QSplitter(Qt::Horizontal,manage);lists->setChildrenCollapsible(false);lists->setHandleWidth(6);
    auto* foldersFrame=new QFrame(manage);foldersFrame->setObjectName("acervoCard");
    auto* foldersPanel=new QVBoxLayout(foldersFrame);foldersPanel->setContentsMargins(6,5,6,5);foldersPanel->setSpacing(4);
    auto* foldersTitle=new QLabel("PASTAS CADASTRADAS",foldersFrame);foldersTitle->setObjectName("acervoH2");
    foldersPanel->addWidget(foldersTitle);
    auto* foldersTable=new QTableWidget(foldersFrame);
    foldersTable->setColumnCount(6);foldersTable->setHorizontalHeaderLabels({"NOME DA PASTA","CÓDIGO","TIPO","GRUPO","ARQUIVOS","CAMINHO"});
    foldersTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    foldersTable->setSelectionMode(QAbstractItemView::SingleSelection);
    foldersTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    foldersTable->verticalHeader()->setVisible(false);foldersTable->setAlternatingRowColors(true);
    foldersTable->verticalHeader()->setDefaultSectionSize(23);
    foldersTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    foldersTable->horizontalHeader()->setSectionResizeMode(0,QHeaderView::Stretch);
    foldersTable->setColumnWidth(1,88);foldersTable->setColumnWidth(2,86);
    foldersTable->setColumnWidth(3,86);foldersTable->setColumnWidth(4,68);
    foldersTable->setColumnHidden(5,true);
    const bool folderDetails=QSettings().value("acervo/showFolderDetails109",false).toBool();
    foldersTable->setColumnHidden(2,!folderDetails);foldersTable->setColumnHidden(3,!folderDetails);
    foldersTable->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    foldersPanel->addWidget(foldersTable,1);
    auto* selectedPath=new QLineEdit(foldersFrame);selectedPath->setReadOnly(true);
    selectedPath->setPlaceholderText("Caminho completo da pasta selecionada");
    auto* openRegistered=new QPushButton(foldersFrame);openRegistered->setIcon(dlg.style()->standardIcon(QStyle::SP_DirOpenIcon));openRegistered->setFixedSize(29,27);openRegistered->setToolTip("Abrir pasta no Windows");
    auto* pathLine=new QHBoxLayout;pathLine->addWidget(selectedPath,1);pathLine->addWidget(openRegistered);
    foldersPanel->addLayout(pathLine);
    openRegistered->setEnabled(false);
    QObject::connect(openRegistered,&QPushButton::clicked,&dlg,[&]{
        if(QFileInfo(selectedPath->text()).isDir())QDesktopServices::openUrl(QUrl::fromLocalFile(selectedPath->text()));
        else QMessageBox::information(&dlg,"Pasta indisponível","O caminho selecionado não está acessível.");
    });
    auto* folderActions=new QHBoxLayout;folderActions->setSpacing(3);
    auto* editPresentation=new QPushButton("✦  PERSONALIZAR",foldersFrame);
    editPresentation->setObjectName("acervoBlue");
    auto* rescan=new QPushButton("↻  ATUALIZAR PASTA",foldersFrame);
    auto* editPrefix=new QPushButton("ALTERAR CÓDIGO",foldersFrame);
    auto* moveFolder=new QPushButton("ALTERAR LOCAL",foldersFrame);
    auto* editIcon=new QPushButton("PERSONALIZAR ÍCONE",foldersFrame);
    auto* recoverLinks=new QPushButton("RECUPERAR VÍNCULOS",foldersFrame);
    recoverLinks->setToolTip("Transferir os arquivos desta pasta que ainda pertencem a outro cadastro, sem trocar códigos.");
    auto* unlink=new QPushButton("DESVINCULAR",foldersFrame);unlink->setObjectName("acervoDelete");
    auto compactFolderAction=[&](QPushButton* b,QStyle::StandardPixmap icon,const QString& tip){
        b->setText(QString());b->setIcon(dlg.style()->standardIcon(icon));b->setIconSize(QSize(16,16));
        b->setFixedSize(30,27);b->setToolTip(tip);b->setAccessibleName(tip);
        folderActions->addWidget(b);
    };
    compactFolderAction(editPresentation,QStyle::SP_FileDialogDetailedView,"Personalizar pasta");
    compactFolderAction(rescan,QStyle::SP_BrowserReload,"Atualizar pasta");
    compactFolderAction(editPrefix,QStyle::SP_FileDialogContentsView,"Alterar código da pasta");
    compactFolderAction(moveFolder,QStyle::SP_DirOpenIcon,"Alterar local da pasta");
    compactFolderAction(editIcon,QStyle::SP_FileIcon,"Personalizar ícone");
    compactFolderAction(recoverLinks,QStyle::SP_DialogResetButton,"Recuperar vínculos sem trocar códigos");
    compactFolderAction(unlink,QStyle::SP_TrashIcon,"Desvincular pasta");
    folderActions->addStretch(1);foldersPanel->addLayout(folderActions);
    foldersFrame->setMinimumWidth(250);lists->addWidget(foldersFrame);

    auto* itemsFrame=new QFrame(manage);itemsFrame->setObjectName("acervoCard");
    auto* itemsPanel=new QVBoxLayout(itemsFrame);itemsPanel->setContentsMargins(6,5,6,5);itemsPanel->setSpacing(4);
    auto* itemsTitle=new QLabel("ÁUDIOS DA PASTA SELECIONADA",itemsFrame);itemsTitle->setObjectName("acervoH2");
    itemsPanel->addWidget(itemsTitle);
    auto* filter=new QLineEdit(itemsFrame);filter->setPlaceholderText("Pesquisar código individual ou nome do áudio...");
    filter->setClearButtonEnabled(true);
    auto* filterLine=new QHBoxLayout;filterLine->setSpacing(4);filterLine->addWidget(filter,1);
    auto* onlyPeriods=new QCheckBox("Com vigência",itemsFrame);onlyPeriods->setToolTip("Mostrar apenas os áudios com vigência da pasta selecionada");
    filterLine->addWidget(onlyPeriods);
    auto* validityButton=new QPushButton("Vigência",itemsFrame);validityButton->setToolTip("Configurar vigência dos áudios selecionados");
    validityButton->setSizePolicy(QSizePolicy::Maximum,QSizePolicy::Fixed);filterLine->addWidget(validityButton);
    itemsPanel->addLayout(filterLine);
    auto* items=new QTableWidget(itemsFrame);items->setColumnCount(5);
    items->setHorizontalHeaderLabels({"CÓDIGO","ÁUDIO","SITUAÇÃO","CAMINHO","VIGÊNCIA"});
    items->setEditTriggers(QAbstractItemView::DoubleClicked|QAbstractItemView::EditKeyPressed);
    items->setSelectionBehavior(QAbstractItemView::SelectRows);
    items->setSelectionMode(QAbstractItemView::ExtendedSelection);
    items->verticalHeader()->setVisible(false);items->setAlternatingRowColors(true);
    items->verticalHeader()->setDefaultSectionSize(23);
    items->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    items->horizontalHeader()->setSectionResizeMode(1,QHeaderView::Stretch);
    items->setColumnWidth(0,102);items->setColumnWidth(2,110);items->setColumnWidth(4,96);
    items->setColumnHidden(3,true); // caminho permanece no tooltip e no registro
    items->setWordWrap(true);items->setTextElideMode(Qt::ElideNone);
    auto* rowLayoutTimer=new QTimer(items);rowLayoutTimer->setSingleShot(true);rowLayoutTimer->setInterval(150);
    QObject::connect(rowLayoutTimer,&QTimer::timeout,items,[items]{items->resizeRowsToContents();});
    QObject::connect(items->horizontalHeader(),&QHeaderView::sectionResized,items,[rowLayoutTimer](int,int,int){rowLayoutTimer->start();});
    itemsPanel->addWidget(items,1);
    auto* pageRow=new QHBoxLayout;
    auto* prevPage=new QPushButton("‹ ANTERIOR",itemsFrame);
    auto* nextPage=new QPushButton("PRÓXIMA ›",itemsFrame);
    prevPage->setText("‹");prevPage->setToolTip("Página anterior");nextPage->setText("›");nextPage->setToolTip("Próxima página");
    auto* pageInfo=new QLabel(itemsFrame);pageRow->addWidget(prevPage);pageRow->addWidget(pageInfo,1);pageRow->addWidget(nextPage);itemsPanel->addLayout(pageRow);
    constexpr int pageSize=250;int audioPage=0;
    auto* editHint=new QLabel("Dois cliques no código para editar • Enter/Tab salva • Esc cancela",itemsFrame);
    editHint->setWordWrap(true);editHint->setObjectName("acervoCaption");editHint->setText("Duplo clique: código para editar • nome para vigência");itemsPanel->addWidget(editHint);
    auto* previewLine=new QHBoxLayout;
    auto* previewPlay=new QToolButton(itemsFrame);previewPlay->setIcon(dlg.style()->standardIcon(QStyle::SP_MediaPlay));previewPlay->setToolTip("Play");
    auto* previewPause=new QToolButton(itemsFrame);previewPause->setIcon(dlg.style()->standardIcon(QStyle::SP_MediaPause));previewPause->setToolTip("Pause");
    auto* previewStop=new QToolButton(itemsFrame);previewStop->setIcon(dlg.style()->standardIcon(QStyle::SP_MediaStop));previewStop->setToolTip("Stop");
    auto* previewSeek=new QSlider(Qt::Horizontal,itemsFrame);previewSeek->setRange(0,0);
    auto* previewTime=new QLabel("00:00 / 00:00",itemsFrame);
    previewLine->addWidget(previewPlay);previewLine->addWidget(previewPause);previewLine->addWidget(previewStop);previewLine->addWidget(previewSeek,1);previewLine->addWidget(previewTime);itemsPanel->addLayout(previewLine);
    auto* routeLine=new QHBoxLayout;auto* previewDevice=new QComboBox(itemsFrame);auto* previewAuto=new QCheckBox("Automática",itemsFrame);
    auto* previewVolume=new QSlider(Qt::Horizontal,itemsFrame);previewVolume->setRange(0,100);previewVolume->setMaximumWidth(85);
    routeLine->addWidget(previewDevice,1);routeLine->addWidget(previewAuto);routeLine->addWidget(new QLabel("Volume",itemsFrame));routeLine->addWidget(previewVolume);itemsPanel->addLayout(routeLine);
    auto* previewPlayer=new QMediaPlayer(&dlg);auto* previewOutput=new QAudioOutput(&dlg);
    previewOutput->setMuted(true);previewPlayer->setAudioOutput(previewOutput);
    auto stopPreview=[&]{previewOutput->setMuted(true);previewPlayer->stop();previewPlayer->setSource(QUrl());};
    auto refreshPreviewDevices=[&]{
        stopPreview();const QSignalBlocker block(previewDevice);previewDevice->clear();
        previewDevice->addItem(forbiddenArDeviceId.isEmpty()?"Configure primeiro a placa AR":"Selecione uma placa PRÉ",QByteArray());
        if(!forbiddenArDeviceId.isEmpty())for(const auto& dev:QMediaDevices::audioOutputs())if(!dev.id().isEmpty()&&dev.id()!=forbiddenArDeviceId)previewDevice->addItem(dev.description(),dev.id());
        const int idx=previewDevice->findData(QSettings().value("acervo/previewDevice").toByteArray());previewDevice->setCurrentIndex(std::max(0,idx));
        previewPlay->setEnabled(previewDevice->currentIndex()>0);previewAuto->setEnabled(previewDevice->currentIndex()>0);
    };
    previewVolume->setValue(std::clamp(QSettings().value("acervo/previewVolume",55).toInt(),0,100));
    previewOutput->setVolume(previewVolume->value()/100.0f);
    previewAuto->setChecked(false); // nunca iniciar audio automaticamente ao abrir a janela
    refreshPreviewDevices();
    auto* previewDevices=new QMediaDevices(&dlg);
    QObject::connect(previewDevices,&QMediaDevices::audioOutputsChanged,&dlg,refreshPreviewDevices);
    QObject::connect(previewDevice,qOverload<int>(&QComboBox::currentIndexChanged),&dlg,[&](int idx){stopPreview();QSettings().setValue("acervo/previewDevice",previewDevice->currentData());previewPlay->setEnabled(idx>0);previewAuto->setEnabled(idx>0);});
    QObject::connect(previewVolume,&QSlider::valueChanged,&dlg,[&](int v){previewOutput->setVolume(v/100.0f);QSettings().setValue("acervo/previewVolume",v);});
    QObject::connect(previewPause,&QToolButton::clicked,&dlg,[&]{previewPlayer->pause();previewOutput->setMuted(true);});
    QObject::connect(previewStop,&QToolButton::clicked,&dlg,stopPreview);
    auto updatePreviewTime=[&]{auto fmt=[](qint64 ms){return QString("%1:%2").arg(ms/60000,2,10,QChar('0')).arg((ms/1000)%60,2,10,QChar('0'));};
        previewTime->setText(fmt(previewPlayer->position())+" / "+fmt(previewPlayer->duration()));
        if(!previewSeek->isSliderDown()){const QSignalBlocker b(previewSeek);previewSeek->setRange(0,int(std::min<qint64>(previewPlayer->duration(),2147483647)));previewSeek->setValue(int(std::min<qint64>(previewPlayer->position(),2147483647)));}
    };
    QObject::connect(previewPlayer,&QMediaPlayer::durationChanged,&dlg,[&](qint64){updatePreviewTime();});
    QObject::connect(previewPlayer,&QMediaPlayer::positionChanged,&dlg,[&](qint64){updatePreviewTime();});
    QObject::connect(previewSeek,&QSlider::sliderReleased,&dlg,[&]{if(previewPlayer->isSeekable())previewPlayer->setPosition(previewSeek->value());});
    QObject::connect(previewPlayer,&QMediaPlayer::mediaStatusChanged,&dlg,[&](auto state){if(state==QMediaPlayer::EndOfMedia||state==QMediaPlayer::InvalidMedia)previewOutput->setMuted(true);});
    QObject::connect(&dlg,&QDialog::finished,&dlg,[&](int){stopPreview();});
    auto* editMarkers=new QPushButton("◉  EDITAR MARCADORES DO ÁUDIO",itemsFrame);
    editMarkers->setObjectName("acervoBlue");
    editMarkers->setText("Marcadores");editMarkers->setToolTip("Editar marcadores do áudio selecionado");
    editMarkers->setSizePolicy(QSizePolicy::Maximum,QSizePolicy::Fixed);
    filterLine->addWidget(editMarkers);
    itemsFrame->setMinimumWidth(440);lists->addWidget(itemsFrame);lists->setStretchFactor(0,1);lists->setStretchFactor(1,3);
    lists->setSizes({330,900});
    const auto splitterState=QSettings().value("acervo/splitter109").toByteArray();
    if(!splitterState.isEmpty())lists->restoreState(splitterState);
    QObject::connect(&dlg,&QDialog::finished,&dlg,[&](int){QSettings().setValue("acervo/splitter109",lists->saveState());});
    manageRoot->addWidget(lists,1);
    pages->addWidget(manage);


    auto* status=new QLabel("Pronto para cadastrar e personalizar o acervo. Nenhum arquivo físico será renomeado.",&dlg);
    status->setObjectName("acervoStatus");status->setWordWrap(true);outer->addWidget(status);
    auto* bottom=new QHBoxLayout;
    auto* note=new QLabel("MUSIC/VHT/V: sorteio de pastas  •  Códigos livres: rodízio comercial  •  Originais preservados",&dlg);
    note->setObjectName("acervoCaption");note->setWordWrap(true);bottom->addWidget(note,1);
    auto* close=new QPushButton("FECHAR",&dlg);bottom->addWidget(close);
    outer->addLayout(bottom);
    QObject::connect(close,&QPushButton::clicked,&dlg,&QDialog::accept);

    auto setPage=[&](int index){
        if(index!=1)stopPreview();
        pages->setCurrentIndex(index);
        for(auto* p:{tabRegister,tabFolders}){
            const bool active=(p==(index==0?tabRegister:tabFolders));
            p->setProperty("active",active);p->style()->unpolish(p);p->style()->polish(p);
        }
    };
    QObject::connect(tabRegister,&QPushButton::clicked,&dlg,[&]{setPage(0);});
    QObject::connect(tabFolders,&QPushButton::clicked,&dlg,[&]{setPage(1);});
    QObject::connect(goFolders,&QPushButton::clicked,&dlg,[&]{setPage(1);});
    setPage(0);

    auto updatePreview=[&]{
        const QString name=folderName->text().trimmed().isEmpty()?QFileInfo(folderPath->text()).fileName():folderName->text().trimmed();
        previewName->setText(name.isEmpty()?"Nova pasta":name);
        previewCategory->setText("♫  Categoria: "+folderType->currentText()+" · Grupo: "+folderGroup->currentText());
        previewCode->setText("Código: "+(folderCode->text().trimmed().isEmpty()?"—":folderCode->text().trimmed().toUpper()));
        previewVisibility->setText(visibleCheck->isChecked()?"●  VISÍVEL NA BIBLIOTECA":"○  PASTA OCULTA");
        previewVisibility->setStyleSheet(visibleCheck->isChecked()?"color:#87edb5;font-weight:800;":"color:#ffcf85;font-weight:800;");
        const QString color=folderColor->currentData().toString();
        preview->setStyleSheet(QString("QFrame#acervoPreview{background:#1a2740;border:2px solid %1;border-radius:13px;}").arg(color));
        const QIcon picture=catarina::icons::icon(pendingIcon);
        const int pictureSize=folderMode->currentData().toString()=="compacto"?48:63;
        previewIcon->setPixmap(picture.pixmap(pictureSize,pictureSize));
        iconButton->setIcon(picture);
    };
    QObject::connect(folderName,&QLineEdit::textChanged,&dlg,[&]{updatePreview();});
    QObject::connect(folderCode,&QLineEdit::textChanged,&dlg,[&]{updatePreview();});
    QObject::connect(folderPath,&QLineEdit::textChanged,&dlg,[&]{updatePreview();});
    QObject::connect(folderColor,&QComboBox::currentIndexChanged,&dlg,[&](int){updatePreview();});
    QObject::connect(folderMode,&QComboBox::currentIndexChanged,&dlg,[&](int){updatePreview();});
    QObject::connect(visibleCheck,&QCheckBox::toggled,&dlg,[&]{updatePreview();});
    QObject::connect(folderType,&QComboBox::currentIndexChanged,&dlg,[&](int index){
        const QString type=folderType->currentData().toString();
        folderCode->setText(suggestedCode(type));
        pendingIcon=catarina::icons::forCategory(type);
        folderCode->setReadOnly(type=="COMERCIAL");
        for(int i=0;i<categories.size();++i){
            categories[i]->setProperty("chosen",i==index);
            categories[i]->style()->unpolish(categories[i]);categories[i]->style()->polish(categories[i]);
        }
        updatePreview();
    });
    QObject::connect(iconButton,&QToolButton::clicked,&dlg,[&]{
        const auto chosen=catarina::icons::choose(&dlg,pendingIcon);
        if(!chosen.isEmpty()){pendingIcon=chosen;updatePreview();}
    });
    QObject::connect(importedImage,&QPushButton::clicked,&dlg,[&]{
        const auto file=QFileDialog::getOpenFileName(&dlg,"Ícone externo",{},"Imagens (*.png *.jpg *.jpeg *.webp)");
        if(!file.isEmpty()){const auto imported=catarina::icons::importImage(QImage(file));if(!imported.isEmpty()){pendingIcon=imported;updatePreview();}else QMessageBox::warning(&dlg,"Ícone","Não foi possível importar a imagem.");}
    });
    QObject::connect(pickFolder,&QPushButton::clicked,&dlg,[&]{
        const auto dir=QFileDialog::getExistingDirectory(&dlg,"Escolha somente esta pasta de áudio",folderPath->text());
        if(dir.isEmpty())return;
        folderPath->setText(dir);
        if(folderName->text().trimmed().isEmpty())folderName->setText(QFileInfo(dir).fileName());
    });
    QObject::connect(openFolder,&QPushButton::clicked,&dlg,[&]{
        const QString path=folderPath->text().trimmed();
        if(!QFileInfo(path).isDir()){
            QMessageBox::information(&dlg,"Pasta não encontrada","Selecione um caminho de pasta existente.");return;
        }
        QDesktopServices::openUrl(QUrl::fromLocalFile(path));
    });
    updatePreview();

    Catalog catalog;
    FolderRegistry registry;
    std::string err;
    const bool catalogOk=catalog.load(catalogDataFile(),err);
    QString failure;
    if(!catalogOk)failure="Erro no cadastro de áudios: "+catarinaText(err);
    const bool foldersOk=registry.load(registeredFoldersFile(),err);
    if(!foldersOk)failure+="\nErro no cadastro de pastas: "+catarinaText(err);
    const bool enabled=catalogOk && foldersOk;
    if(!enabled)QMessageBox::critical(&dlg,"Cadastro protegido",
        failure+"\nOs arquivos de cadastro não serão sobrescritos.");
    for(auto* b:{addFolder,rescan,editPrefix,moveFolder,unlink,editMarkers,editIcon,recoverLinks,manageGroups})b->setEnabled(enabled);
    for(auto* b:{editPresentation,refreshLibrary})b->setEnabled(enabled);
    QString editingFolderId;

    QSettings groupSettings;
    auto groupOrder=lg::groups(groupSettings);
    bool groupManuallyChosen=false;
    auto reloadGroups=[&](const QString& selected){
        const QSignalBlocker blocker(folderGroup);
        folderGroup->clear();folderGroup->addItem("SEM GRUPO",QString{});
        for(const auto& group:groupOrder)folderGroup->addItem(group,group);
        const int idx=folderGroup->findData(selected);
        folderGroup->setCurrentIndex(idx>=0?idx:0);
    };
    reloadGroups(lg::defaultGroup(folderType->currentData().toString()));
    QObject::connect(folderGroup,&QComboBox::activated,&dlg,[&](int){groupManuallyChosen=true;});
    QObject::connect(folderType,&QComboBox::currentIndexChanged,&dlg,[&](int){
        if(editingFolderId.isEmpty()&&!groupManuallyChosen){
            reloadGroups(lg::defaultGroup(folderType->currentData().toString()));updatePreview();
        }
    });
    // A escolha explicita do grupo é independente do tipo técnico.
    QObject::connect(folderGroup,&QComboBox::currentIndexChanged,&dlg,[&](int){updatePreview();});
    QObject::connect(manageGroups,&QPushButton::clicked,&dlg,[&]{
        QMenu menu(&dlg);
        auto* create=menu.addAction("CRIAR GRUPO...");
        auto* rename=menu.addAction("RENOMEAR GRUPO SELECIONADO...");
        auto* remove=menu.addAction("EXCLUIR GRUPO SELECIONADO...");
        menu.addSeparator();
        auto* up=menu.addAction("MOVER GRUPO PARA CIMA");
        auto* down=menu.addAction("MOVER GRUPO PARA BAIXO");
        QString selected=folderGroup->currentData().toString();
        int pos=groupOrder.indexOf(selected);
        rename->setEnabled(pos>=0);remove->setEnabled(pos>=0);
        up->setEnabled(pos>0);down->setEnabled(pos>=0&&pos+1<groupOrder.size());
        auto* action=menu.exec(manageGroups->mapToGlobal(QPoint(0,manageGroups->height())));
        if(!action)return;
        if(action==create||action==rename){
            bool ok=false;
            const QString name=QInputDialog::getText(&dlg,action==create?"Criar grupo":"Renomear grupo",
                "Nome do grupo da Biblioteca:",QLineEdit::Normal,action==rename?selected:QString{},&ok).trimmed().toUpper();
            if(!ok || (action==rename&&name==selected))return;
            QStringList others=groupOrder;
            if(action==rename)others.removeAt(pos);
            if(!lg::validName(name,others)){
                QMessageBox::warning(&dlg,"Grupo inválido","Informe um nome único (até 60 caracteres). SEM GRUPO e COMANDOS DO SISTEMA são reservados.");return;
            }
            if(action==rename){
                // Materializar também os grupos padrão de cadastros antigos.
                for(const auto& f:registry.folders()){
                    const auto id=catarinaText(f.id);
                    if(lg::assigned(groupSettings,id,catarinaText(f.category),groupOrder)==selected)
                        groupSettings.setValue(lg::key(id),name);
                }
                if(lg::assigned(groupSettings,"LEITURA_TXT_PADRAO","LEITURA",groupOrder)==selected)
                    groupSettings.setValue(lg::key("LEITURA_TXT_PADRAO"),name);
                groupOrder[pos]=name;
            }else groupOrder.append(name);
            selected=name;
        }else if(action==remove){
            if(QMessageBox::question(&dlg,"Excluir grupo visual",
                "Excluir o grupo "+selected+"? As pastas passarão para SEM GRUPO. Nenhum áudio ou cadastro será excluído.",
                QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
            for(const auto& f:registry.folders()){
                const auto id=catarinaText(f.id);
                if(lg::assigned(groupSettings,id,catarinaText(f.category),groupOrder)==selected)
                    groupSettings.setValue(lg::key(id),QString{});
            }
            if(lg::assigned(groupSettings,"LEITURA_TXT_PADRAO","LEITURA",groupOrder)==selected)
                groupSettings.setValue(lg::key("LEITURA_TXT_PADRAO"),QString{});
            groupOrder.removeAt(pos);selected.clear();
        }else if(action==up&&pos>0)groupOrder.swapItemsAt(pos,pos-1);
        else if(action==down&&pos>=0&&pos+1<groupOrder.size())groupOrder.swapItemsAt(pos,pos+1);
        else return;
        groupSettings.setValue("biblioteca/grupos",groupOrder);groupSettings.sync();
        if(groupSettings.status()!=QSettings::NoError)QMessageBox::warning(&dlg,"Grupos","Não foi possível confirmar a gravação dos grupos.");
        groupManuallyChosen=true;reloadGroups(selected);updatePreview();
        status->setText("Grupos atualizados. Salve a personalização para alterar o grupo desta pasta; feche o Acervo para atualizar a Biblioteca.");
    });
    auto presentationPrefix=[&](const QString& id){return "biblioteca/pastas/"+id+"/";};
    auto savePresentation=[&](const QString& folderId){
        QSettings settings;
        const QString key=presentationPrefix(folderId);
        const QString display=folderName->text().trimmed();
        settings.setValue(key+"nome",display.isEmpty()?QFileInfo(folderPath->text()).fileName():display);
        settings.setValue(key+"cor",folderColor->currentData().toString());
        settings.setValue(key+"ordem",folderOrder->value());
        settings.setValue(key+"modo",folderMode->currentData().toString());
        settings.setValue(lg::key(folderId),folderGroup->currentData().toString());
        catarina::icons::saveFolder(folderId,pendingIcon);
        auto hidden=settings.value("biblioteca/ocultas").toStringList();
        hidden.removeAll(folderId);
        if(!visibleCheck->isChecked())hidden.append(folderId);
        hidden.removeDuplicates();settings.setValue("biblioteca/ocultas",hidden);
        settings.sync();
    };
    auto resetEditor=[&]{
        editingFolderId.clear();groupManuallyChosen=false;
        folderName->clear();folderPath->clear();
        folderType->setEnabled(true);folderCode->setReadOnly(false);
        folderPath->setReadOnly(false);pickFolder->setEnabled(true);
        for(auto* b:categories)b->setEnabled(true);
        folderType->setCurrentIndex(0);
        folderCode->setText(suggestedCode(folderType->currentData().toString()));
        pendingIcon=catarina::icons::forCategory(folderType->currentData().toString());
        visibleCheck->setChecked(true);folderColor->setCurrentIndex(0);
        folderOrder->setValue(100);folderMode->setCurrentIndex(0);
        reloadGroups(lg::defaultGroup(folderType->currentData().toString()));
        addFolder->setText("✓  SALVAR CADASTRO");
        primaryCaption->setText("Cadastre uma pasta de áudio ou personalize uma pasta já existente.");
        updatePreview();
    };
    auto editExisting=[&](const std::string& id){
        const auto* f=registry.byId(id);
        if(!f){QMessageBox::information(&dlg,"Pasta não encontrada","Selecione uma pasta cadastrada.");return;}
        const QString folderId=catarinaText(f->id);
        const QString path=catarinaText(f->path);
        QSettings settings;
        const QString key=presentationPrefix(folderId);
        editingFolderId=folderId;groupManuallyChosen=true;
        folderPath->setText(path);
        folderName->setText(settings.value(key+"nome",QFileInfo(path).fileName()).toString());
        folderCode->setText(catarinaText(f->code));
        const int typeIdx=folderType->findData(catarinaText(f->category));
        if(typeIdx>=0)folderType->setCurrentIndex(typeIdx);
        folderCode->setText(catarinaText(f->code));
        folderCode->setReadOnly(true);folderType->setEnabled(false);
        folderPath->setReadOnly(true);pickFolder->setEnabled(false);
        for(auto* b:categories)b->setEnabled(false);
        pendingIcon=catarina::icons::readFolder(folderId,catarinaText(f->category));
        visibleCheck->setChecked(!settings.value("biblioteca/ocultas").toStringList().contains(folderId));
        folderOrder->setValue(settings.value(key+"ordem",100).toInt());
        reloadGroups(lg::assigned(settings,folderId,catarinaText(f->category),groupOrder));
        const int colorIndex=folderColor->findData(settings.value(key+"cor","#a369f5").toString());
        folderColor->setCurrentIndex(colorIndex>=0?colorIndex:0);
        const int modeIndex=folderMode->findData(settings.value(key+"modo","padrao").toString());
        folderMode->setCurrentIndex(modeIndex>=0?modeIndex:0);
        addFolder->setText("✓  SALVAR PERSONALIZAÇÃO");
        primaryCaption->setText("Personalizando pasta cadastrada. Código, tipo e caminho permanecem protegidos.");
        updatePreview();setPage(0);
    };
    QObject::connect(clearForm,&QPushButton::clicked,&dlg,[&]{resetEditor();});
    QObject::connect(editPresentation,&QPushButton::clicked,&dlg,[&]{
        const int row=foldersTable->currentRow();
        if(row<0||!foldersTable->item(row,0)){QMessageBox::information(&dlg,"Pastas","Selecione uma pasta.");return;}
        editExisting(foldersTable->item(row,0)->data(Qt::UserRole).toString().toStdString());
    });
    QObject::connect(foldersTable,&QTableWidget::itemDoubleClicked,&dlg,[&](QTableWidgetItem* item){
        if(item && foldersTable->item(item->row(),0))
            editExisting(foldersTable->item(item->row(),0)->data(Qt::UserRole).toString().toStdString());
    });


    auto selectedFolderId=[&]()->std::string{
        const int r=foldersTable->currentRow();
        if(r<0||!foldersTable->item(r,0))return {};
        return foldersTable->item(r,0)->data(Qt::UserRole).toString().toStdString();
    };
    auto selectedAudioId=[&]()->std::string{
        const int r=items->currentRow();
        if(r<0||!items->item(r,0))return {};
        return items->item(r,0)->data(Qt::UserRole).toString().toStdString();
    };
    auto playSelected=[&]{
        const auto* record=catalog.byId(selectedAudioId());if(!record)return;
        const auto wanted=previewDevice->currentData().toByteArray();
        if(forbiddenArDeviceId.isEmpty()||wanted.isEmpty()||wanted==forbiddenArDeviceId){stopPreview();status->setText("Pré-escuta: selecione uma saída diferente do AR.");return;}
        const auto path=catarinaText(record->path);const auto url=QUrl::fromLocalFile(path);
        if(!QFileInfo(path).isFile()){stopPreview();status->setText("Pré-escuta: arquivo ausente.");return;}
        for(const auto& dev:QMediaDevices::audioOutputs())if(dev.id()==wanted&&dev.id()!=forbiddenArDeviceId){
            if(previewPlayer->source()!=url){stopPreview();previewOutput->setDevice(dev);previewPlayer->setSource(url);}
            else previewOutput->setDevice(dev);
            previewOutput->setMuted(false);previewPlayer->play();return;
        }
        stopPreview();status->setText("Pré-escuta: placa indisponível.");
    };
    QObject::connect(previewPlay,&QToolButton::clicked,&dlg,playSelected);
    QObject::connect(items,&QTableWidget::currentCellChanged,&dlg,[&](int row,int,int oldRow,int){if(row!=oldRow){stopPreview();if(previewAuto->isChecked()&&previewPlay->isEnabled())playSelected();}});
    QObject::connect(previewPlayer,&QMediaPlayer::errorOccurred,&dlg,[&](QMediaPlayer::Error,const QString& msg){previewOutput->setMuted(true);status->setText("Pré-escuta: "+msg);});
    auto* availabilityChecker=new AvailabilityChecker(items);
    const auto dateLabel=[](const std::string& iso){
        if(iso.empty())return QString("Sem limite");
        const auto day=QDate::fromString(catarinaText(iso.substr(0,10)),Qt::ISODate).toString("dd/MM/yyyy");
        return iso.size()==16?day+" "+catarinaText(iso.substr(11,5)):day;
    };
    const auto hasPeriod=[](const Record& r){return !r.validFrom.empty()||!r.validUntil.empty();};
    auto refreshItems=[&]{
        stopPreview();
        const QSignalBlocker block(items);
        items->setUpdatesEnabled(false);
        const auto folderId=selectedFolderId();
        const auto* currentFolder=registry.byId(folderId);
        const auto currentPath=currentFolder?catarinaText(currentFolder->path):QString();
        selectedPath->setText(currentPath);selectedPath->setToolTip(currentPath);
        openRegistered->setEnabled(currentFolder!=nullptr);
        const auto currentName=currentFolder?groupSettings.value(presentationPrefix(catarinaText(currentFolder->id))+"nome",QFileInfo(currentPath).fileName()).toString():QString();
        itemsTitle->setText(currentName.isEmpty()?"ÁUDIOS DA PASTA SELECIONADA":"ÁUDIOS — "+currentName);
        itemsTitle->setToolTip(currentPath);
        items->setRowCount(0);
        const QString search=filter->text().trimmed();
        std::vector<const Record*> entries;
        for(const auto* r:catalog.byFolder(folderId)){
            if(onlyPeriods->isChecked()&&!hasPeriod(*r))continue;
            if(!search.isEmpty()&&!catarinaText(r->code).contains(search,Qt::CaseInsensitive)&&
               !catarinaText(r->filename).contains(search,Qt::CaseInsensitive))continue;
            entries.push_back(r);

        }
        const int total=static_cast<int>(entries.size());
        const int lastPage=std::max(0,(total-1)/pageSize);audioPage=std::clamp(audioPage,0,lastPage);
        const int first=audioPage*pageSize,last=std::min(first+pageSize,total);
        pageInfo->setText(QString("%1–%2 de %3 áudios").arg(total?first+1:0).arg(last).arg(total));
        prevPage->setEnabled(audioPage>0);nextPage->setEnabled(audioPage<lastPage);
        entries=std::vector<const Record*>(entries.begin()+first,entries.begin()+last);
        AvailabilityRequest request;
        std::unordered_map<std::string,bool> wantedCommercial,wantedIds;
        for(const auto* r:entries){wantedIds[r->id]=true;if(r->category=="COMERCIAL")wantedCommercial[r->code]=true;}
        for(const auto& record:catalog.records()){
            ++request.codeCounts[record.code];
            if(wantedIds.count(record.id)||wantedCommercial.count(record.code))request.records.push_back(record);
        }
        items->setRowCount(static_cast<int>(entries.size()));
        for(int i=0;i<static_cast<int>(entries.size());++i){
            const auto& r=*entries[static_cast<std::size_t>(i)];
            const auto now=QDateTime::currentDateTime();const auto today=now.date().toString(Qt::ISODate).toStdString();
            const int minute=now.time().hour()*60+now.time().minute();
            QString period="—";QColor periodColor("#91a9be");
            if(hasPeriod(r)){
                const auto stamp=now.toString("yyyy-MM-dd'T'HH:mm").toStdString();
                if(!r.validFrom.empty()&&stamp<r.validFrom){period="AGENDADO";periodColor=QColor("#65b6f3");}
                else if(!Catalog::inValidity(r,today,minute)){period="VENCIDO";periodColor=QColor("#ed9999");}
                else if(!r.validUntil.empty()&&now.date().daysTo(QDate::fromString(catarinaText(r.validUntil.substr(0,10)),Qt::ISODate))<=7){period="A VENCER";periodColor=QColor("#ffcf85");}
                else{period="VIGENTE";periodColor=QColor("#71d6a3");}
            }
            const auto name=QFileInfo(catarinaText(r.filename)).completeBaseName();
            const QStringList values={catarinaText(r.code),name,
                "VERIFICANDO...",catarinaText(r.path),period};
            for(int col=0;col<5;++col){
                auto* cell=new QTableWidgetItem(values[col]);
                if(col==0)cell->setData(Qt::UserRole,catarinaText(r.id));
                if(col!=0||!enabled)cell->setFlags(cell->flags()&~Qt::ItemIsEditable);
                if(col==1)cell->setToolTip(catarinaText(r.filename)+"\n"+catarinaText(r.path));
                if(col==4){cell->setForeground(periodColor);cell->setTextAlignment(Qt::AlignCenter);
                    cell->setToolTip("Início: "+dateLabel(r.validFrom)+"\nFim: "+dateLabel(r.validUntil)+"\nClique para configurar.");}
                items->setItem(i,col,cell);
            }
        }
        items->setUpdatesEnabled(true);
        rowLayoutTimer->start();
        availabilityChecker->request(std::move(request));
    };
    auto refreshFolders=[&]{
        const QSignalBlocker selectionBlock(foldersTable);
        const auto keep=selectedFolderId();
        foldersTable->setRowCount(static_cast<int>(registry.folders().size()));
        int keepRow=-1;
        std::unordered_map<std::string,std::size_t> folderCounts;
        for(const auto& record:catalog.records())++folderCounts[record.folderId];
        for(int i=0;i<static_cast<int>(registry.folders().size());++i){
            const auto& f=registry.folders()[static_cast<std::size_t>(i)];
            const auto registered=folderCounts[f.id];
            const QString path=catarinaText(f.path);
            const QString name=groupSettings.value(presentationPrefix(catarinaText(f.id))+"nome",QFileInfo(path).fileName()).toString();
            const QStringList values={name.isEmpty()?path:name,catarinaText(f.code),displayType(f.category),
                lg::label(lg::assigned(groupSettings,catarinaText(f.id),catarinaText(f.category),groupOrder)),
                QString::number(static_cast<qlonglong>(registered)),path};
            for(int col=0;col<6;++col){
                auto* cell=new QTableWidgetItem(values[col]);
                if(col==0)cell->setData(Qt::UserRole,catarinaText(f.id));
                cell->setToolTip(values[0]+"\nCódigo: "+values[1]+" • "+values[2]+" • "+values[3]+"\n"+path);
                foldersTable->setItem(i,col,cell);
            }
            if(f.id==keep)keepRow=i;
        }
        if(keepRow>=0)foldersTable->selectRow(keepRow);
        else if(foldersTable->rowCount())foldersTable->selectRow(0);
        refreshItems();
    };
    QObject::connect(foldersTable,&QTableWidget::itemSelectionChanged,&dlg,[&]{audioPage=0;refreshItems();});
    QObject::connect(onlyPeriods,&QCheckBox::toggled,&dlg,[&]{audioPage=0;refreshItems();});
    QObject::connect(prevPage,&QPushButton::clicked,&dlg,[&]{--audioPage;refreshItems();});
    QObject::connect(nextPage,&QPushButton::clicked,&dlg,[&]{++audioPage;refreshItems();});
    QTimer filterTimer;filterTimer.setSingleShot(true);filterTimer.setInterval(250);
    QObject::connect(filter,&QLineEdit::textChanged,&dlg,[&](const QString&){filterTimer.start();});
    QObject::connect(&filterTimer,&QTimer::timeout,&dlg,[&]{audioPage=0;refreshItems();});
    auto saveFolders=[&](const FolderRegistry& staged)->bool{
        std::string error;
        if(!staged.save(registeredFoldersFile(),error)){
            QMessageBox::critical(&dlg,"Erro ao salvar pastas",catarinaText(error));return false;
        }
        return true;
    };
    auto scanAndCommit=[&](const std::string& id,bool transfer)->std::shared_ptr<catarina::catalog::PreparedScan>{
        auto prepared=scanInBackground(&dlg,id,transfer);
        if(!prepared)return {};
        if(!prepared->error.empty()){
            QMessageBox::warning(&dlg,"Cadastro preservado",catarinaText(prepared->error));return {};
        }
        const auto path=catalogDataFile();
        if(!prepared->base.unchanged(path,registeredFoldersFile())){
            QMessageBox::warning(&dlg,"Cadastro atualizado durante a leitura",
                "Outro processo alterou o cadastro. Nenhuma mudança desta leitura foi gravada. Atualize a pasta novamente.");
            return {};
        }
        std::string error;
        if(transfer&&(prepared->result.transferred||prepared->result.movedFiles||prepared->result.newRecords)){
            Catalog original;
            if(!original.load(path,error)){
                QMessageBox::critical(&dlg,"Recuperação cancelada",catarinaText(error));return {};
            }
            auto backup=path;
            backup += ".antes_recuperar_"+QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss_zzz").toStdString()+".bak";
            if(!original.save(backup,error)){
                QMessageBox::critical(&dlg,"Recuperação cancelada","Não foi possível criar o backup. "+catarinaText(error));return {};
            }
        }
        const auto& result=prepared->result;
        // Avoid disk writes when a scan found no changes.
        if((result.newRecords||result.movedFiles||result.transferred||result.removedRecords||result.updatedRecords) && !prepared->catalog.save(path,error)){
            QMessageBox::critical(&dlg,"Cadastro preservado",catarinaText(error));return {};
        }
        catalog=std::move(prepared->catalog);
        return prepared;
    };
    // Fila independente da tela. O operador pode cadastrar outra pasta, fechar
    // esta janela ou continuar usando a interface; nunca aguardar o worker.
    std::deque<std::string> queued;
    std::string activeScan;
    QTimer retryQueued(&dlg);retryQueued.setSingleShot(true);
    auto* queuedWatcher=new QFutureWatcher<std::shared_ptr<catarina::catalog::PreparedScan>>(&dlg);
    std::function<void()> startQueued;
    startQueued=[&]{
        if(!activeScan.empty() || queued.empty())return;
        if(QApplication::activeModalWidget()!=&dlg){retryQueued.start(500);return;}
        activeScan=std::move(queued.front());queued.pop_front();
        const auto c=catalogDataFile(), f=registeredFoldersFile();const auto id=activeScan;
        status->setText("ACERVO: indexando em segundo plano. Você pode cadastrar outras pastas.");
        queuedWatcher->setFuture(QtConcurrent::run([c,f,id]{
            return catarina::catalog::prepareFolderScan(c,f,id,false);
        }));
    };
    QObject::connect(&retryQueued,&QTimer::timeout,&dlg,[&]{startQueued();});
    QObject::connect(queuedWatcher,&QFutureWatcherBase::finished,&dlg,[&]{
        const auto id=activeScan;activeScan.clear();
        std::shared_ptr<catarina::catalog::PreparedScan> prepared;
        try{prepared=queuedWatcher->result();}catch(...){ }
        const auto path=catalogDataFile();
        if(registry.byId(id) && prepared && prepared->error.empty()){
            if(QApplication::activeModalWidget()!=&dlg || !prepared->base.unchanged(path,registeredFoldersFile())){
                // Outro cadastro pode ter sido salvo durante a leitura: refazer a
                // fotografia, jamais sobrescrever as alterações do operador.
                queued.push_back(id);
            }else{
                const auto& r=prepared->result;
                std::string error;
                if(!(r.newRecords||r.movedFiles||r.transferred||r.removedRecords||r.updatedRecords) || prepared->catalog.save(path,error)){
                    catalog=std::move(prepared->catalog);
                    refreshFolders();
                    status->setText(QString("ACERVO: %1 arquivos, +%2 novos, -%3 removidos, %4 atualizados. %5 pastas na fila.")
                        .arg(r.foundFiles).arg(r.newRecords).arg(r.removedRecords).arg(r.updatedRecords)
                        .arg(static_cast<qulonglong>(queued.size())));
                    if(!r.warnings.empty())status->setText(catarinaText(r.warnings.front()));
                }else status->setText("Cadastro salvo; indexação será retomada automaticamente: "+catarinaText(error));
            }
        }else if(prepared && !prepared->error.empty())status->setText("Pasta salva; indexação pendente: "+catarinaText(prepared->error));
        if(!queued.empty())retryQueued.start(100);
    });
    QObject::connect(addFolder,&QPushButton::clicked,&dlg,[&]{
        if(!editingFolderId.isEmpty()){
            if(!registry.byId(editingFolderId.toStdString())){
                QMessageBox::warning(&dlg,"Cadastro","Esta pasta não está mais cadastrada.");return;
            }
            savePresentation(editingFolderId);
            groupSettings.sync();refreshFolders();
            status->setText("Personalização salva. Abra a Biblioteca para ver o novo nome, cor, ícone e ordem.");
            resetEditor();setPage(1);
            return;
        }
        if(folderPath->text().trimmed().isEmpty()){
            QMessageBox::information(&dlg,"Cadastro de pasta","Escolha a pasta antes de cadastrar.");return;
        }
        FolderRegistry staged=registry;
        std::string error;
        const auto code=folderCode->text().trimmed().toUpper().toStdString();
        if(!catalog.byCode(code).empty()){
            QMessageBox::warning(&dlg,"Código em uso","Já existe áudio com esse código. Escolha outro código de pasta.");return;
        }
        if(!staged.add(code,folderType->currentData().toString().toStdString(),
                       catarinaPathFromQt(folderPath->text().trimmed()),error)){
            QMessageBox::warning(&dlg,"Pasta recusada",catarinaText(error));return;
        }
        // Salvar a pasta ANTES do escaneamento. Uma falha no acervo deixa
        // apenas a pasta cadastrada, sem criar áudio incorreto.
        if(!saveFolders(staged))return;
        registry=std::move(staged);
        const auto* folder=registry.byCode(code);
        if(!folder)return;
        savePresentation(catarinaText(folder->id));groupSettings.sync();
        const auto folderId=folder->id;
        // Nao esperar o disco/assinaturas; a fila continua sem bloquear o AR.
        refreshFolders();
        for(int row=0;row<foldersTable->rowCount();++row){
            if(foldersTable->item(row,0)->data(Qt::UserRole).toString()==catarinaText(folderId)){
                foldersTable->selectRow(row);break;
            }
        }
        resetEditor(); // permanecer na tela de cadastro para inserir outras pastas
        queued.push_back(folderId);startQueued();
    
    });
    QObject::connect(editIcon,&QPushButton::clicked,&dlg,[&]{
        const auto id=selectedFolderId();const auto* folder=registry.byId(id);
        if(!folder){QMessageBox::information(&dlg,"Ícones","Selecione uma pasta cadastrada.");return;}
        const QString folderId=catarinaText(id);
        const auto current=catarina::icons::readFolder(folderId,catarinaText(folder->category));
        QMenu choices(&dlg);
        auto* bank=choices.addAction("BANCO DE ÍCONES PREMIUM...");
        auto* image=choices.addAction("ESCOLHER IMAGEM DO COMPUTADOR...");
        auto* reset=choices.addAction("RESTAURAR ÍCONE DA CATEGORIA");
        QAction* selected=choices.exec(QCursor::pos());
        if(selected==bank){
            const auto value=catarina::icons::choose(&dlg,current);
            if(!value.isEmpty())catarina::icons::saveFolder(folderId,value);
        }else if(selected==image){
            const auto path=QFileDialog::getOpenFileName(&dlg,"Imagem do ícone",{},"Imagens (*.png *.jpg *.jpeg *.webp)");
            if(!path.isEmpty()){const auto copied=catarina::icons::importImage(QImage(path));if(!copied.isEmpty())catarina::icons::saveFolder(folderId,copied);}
        }else if(selected==reset){
            catarina::icons::saveFolder(folderId,catarina::icons::forCategory(catarinaText(folder->category)));
        }
        status->setText("Personalização salva. Nenhum arquivo foi gravado na pasta de áudio.");
    });
    auto scanSelected=[&](bool transfer){
        const auto id=selectedFolderId();const auto* folder=registry.byId(id);
        if(!folder){QMessageBox::information(&dlg,"Acervo","Selecione uma pasta cadastrada.");return;}
        if(transfer&&QMessageBox::question(&dlg,"Recuperar vínculos",
            "Transferir para "+catarinaText(folder->code)+" os registros dos arquivos presentes neste local? "
            "Os IDs, códigos individuais, marcadores e arquivos serão preservados. "
            "O sorteio por código da pasta anterior pode mudar. Incompatibilidades comerciais ou de identidade ficam pendentes. Continuar?",
            QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
        const auto code=folder->code;
        auto prepared=scanAndCommit(id,transfer);
        if(!prepared)return;
        const auto& result=prepared->result;
        refreshFolders();
        status->setText(QString("Pasta %1: %2 arquivos; +%3 novos; -%4 removidos; %5 atualizados; %6 realocados; %7 pendentes; %8 vínculos recuperados.")
            .arg(catarinaText(code)).arg(result.foundFiles).arg(result.newRecords)
            .arg(result.removedRecords).arg(result.updatedRecords).arg(result.movedFiles).arg(result.uncatalogued).arg(result.transferred));
        if(!result.warnings.empty())QMessageBox::warning(&dlg,"Conferir avisos",
            catarinaText(result.warnings.front()));
    };
    QObject::connect(rescan,&QPushButton::clicked,&dlg,[&]{scanSelected(false);});
    QObject::connect(recoverLinks,&QPushButton::clicked,&dlg,[&]{scanSelected(true);});
    QObject::connect(editPrefix,&QPushButton::clicked,&dlg,[&]{
        const auto id=selectedFolderId();const auto* f=registry.byId(id);
        if(!f)return;
        if(f->category=="COMERCIAL"){
            QMessageBox::information(&dlg,"MAPA","A pasta COMERCIAIS tem código reservado. Edite o código de cada áudio na tabela.");return;
        }
        bool ok=false;
        const auto newCode=QInputDialog::getText(&dlg,"Alterar código da pasta",
            "Novo comando da GRADE para esta pasta (ex.: V, VHT, MUSIC):",
            QLineEdit::Normal,catarinaText(f->code),&ok).trimmed().toUpper();
        if(!ok||newCode.isEmpty()||newCode==catarinaText(f->code))return;
        if(!catalog.byCode(newCode.toStdString()).empty()){
            QMessageBox::warning(&dlg,"Código em uso","Um áudio já usa esse código individual.");return;}
        if(QMessageBox::question(&dlg,"Confirmar mudança",
            "Ao mudar o código da pasta, a GRADE precisará usar o novo comando. "
            "Os códigos individuais e os arquivos de áudio não serão modificados. Continuar?",
            QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
        FolderRegistry staged=registry;std::string error;
        if(!staged.changePrefix(id,newCode.toStdString(),error)){
            QMessageBox::warning(&dlg,"Código inválido",catarinaText(error));return;}
        if(!saveFolders(staged))return;
        registry=std::move(staged);refreshFolders();
        status->setText("Código da pasta alterado. Códigos individuais preservados.");
    });
    QObject::connect(moveFolder,&QPushButton::clicked,&dlg,[&]{
        const auto id=selectedFolderId();const auto* f=registry.byId(id);
        if(!f)return;
        const auto newDir=QFileDialog::getExistingDirectory(&dlg,
            "Novo local da pasta (nenhum áudio é movido pelo programa)",catarinaText(f->path));
        if(newDir.isEmpty())return;
        FolderRegistry staged=registry;std::string error;
        if(!staged.changePath(id,catarinaPathFromQt(newDir),error)){
            QMessageBox::warning(&dlg,"Pasta recusada",catarinaText(error));return;}
        if(!saveFolders(staged))return;
        registry=std::move(staged);refreshFolders();
        status->setText("Caminho da pasta atualizado. Clique ATUALIZAR PASTA para conferir arquivos movidos.");
    });
    QObject::connect(unlink,&QPushButton::clicked,&dlg,[&]{
        const auto id=selectedFolderId();const auto* f=registry.byId(id);
        if(!f)return;
        if(QMessageBox::question(&dlg,"Desvincular pasta",
            "Desvincular "+catarinaText(f->code)+"? Os arquivos físicos NÃO serão apagados. "
            "Os códigos históricos ficarão no cadastro, porém indisponíveis para a conferência dos TXT.",
            QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
        FolderRegistry staged=registry;std::string error;
        if(!staged.remove(id,error))return;
        if(!saveFolders(staged))return;
        registry=std::move(staged);
        QSettings settings;
        const QString folderId=catarinaText(id);
        settings.remove("biblioteca/pastas/"+folderId);
        auto hidden=settings.value("biblioteca/ocultas").toStringList();
        hidden.removeAll(folderId);settings.setValue("biblioteca/ocultas",hidden);
        settings.sync();
        if(editingFolderId==folderId)resetEditor();
        refreshFolders();
        status->setText("Pasta desvinculada. Arquivos originais preservados.");
    });
    QObject::connect(editMarkers,&QPushButton::clicked,&dlg,[&]{
        stopPreview();
        const auto* record=catalog.byId(selectedAudioId());
        if(!record){QMessageBox::information(&dlg,"Marcadores","Selecione um áudio do acervo.");return;}
        showMarkerDialog(&dlg,catarinaText(record->id),catarinaText(record->filename),
            catarinaText(record->path),forbiddenArDeviceId,
            record->category=="MUSICA"?catarina::ItemType::Music:
            record->category=="VINHETA"?catarina::ItemType::Vinheta:
            record->category=="COMERCIAL"?catarina::ItemType::Commercial:
            record->category=="TRILHA"?catarina::ItemType::Track:
            catarina::ItemType::Other,catarinaText(record->category));
    });
    // A edição individual não abre nenhuma janela. Preparação e serialização fora
    // da thread visual; só publicar se o cadastro ainda corresponder ao snapshot.
    auto* codeWatcher=new QFutureWatcher<std::shared_ptr<catarina::catalog::PreparedCodeEdit>>(&dlg);
    bool codeBusy=false;
    auto saveCodes=[&](const std::vector<std::string>& ids,const QString& input){
        const auto newCode=input.trimmed().toUpper();
        if(!enabled||ids.empty()||newCode.isEmpty()){status->setText("Código vazio ou cadastro protegido.");return;}
        if(registry.byCode(newCode.toStdString())){status->setText("Código reservado a uma pasta.");return;}
        if(codeBusy||manualScanBusy.exchange(true)){status->setText("Aguarde a gravação anterior ou a leitura da pasta.");return;}
        codeBusy=true;items->setEditTriggers(QAbstractItemView::NoEditTriggers);
        status->setText("Salvando código em segundo plano...");
        const auto c=catalogDataFile(),f=registeredFoldersFile();const auto code=newCode.toStdString();
        codeWatcher->setFuture(QtConcurrent::run([c,f,ids,code]{
            struct Release{~Release(){manualScanBusy.store(false);}} release;
            return catarina::catalog::prepareCodeEdit(c,f,ids,code);
        }));
    };
    QObject::connect(codeWatcher,&QFutureWatcherBase::finished,&dlg,[&]{
        codeBusy=false;items->setEditTriggers(QAbstractItemView::DoubleClicked|QAbstractItemView::EditKeyPressed);
        std::shared_ptr<catarina::catalog::PreparedCodeEdit> prepared;
        try{prepared=codeWatcher->result();}catch(...){status->setText("Erro ao preparar código; cadastro preservado.");return;}
        std::string error;
        if(!prepared||!catarina::catalog::commitCodeEdit(*prepared,catalogDataFile(),registeredFoldersFile(),error)){
            status->setText("Cadastro preservado: "+catarinaText(error));return;
        }
        catalog=std::move(prepared->catalog);
        // Atualiza apenas códigos visíveis, preservando seleção, rolagem e duração
        // da pré-escuta; nenhuma varredura de pastas. Situação será reconferida
        // pela rotina normal quando a tabela for atualizada.
        const QSignalBlocker blocker(items);
        AvailabilityRequest request;
        std::unordered_map<std::string,bool> wantedCommercial,wantedIds;
        for(int row=0;row<items->rowCount();++row)if(auto* cell=items->item(row,0)){
            if(const auto* record=catalog.byId(cell->data(Qt::UserRole).toString().toStdString())){
                const auto code=catarinaText(record->code);
                if(cell->text()!=code){cell->setText(code);if(auto* state=items->item(row,2))state->setText("VERIFICANDO...");}
                wantedIds[record->id]=true;
                if(record->category=="COMERCIAL")wantedCommercial[record->code]=true;
            }
        }
        for(const auto& record:catalog.records()){
            ++request.codeCounts[record.code];
            if(wantedIds.count(record.id)||wantedCommercial.count(record.code))request.records.push_back(record);
        }
        availabilityChecker->request(std::move(request));
        status->setText("Código salvo. Originais preservados.");
    });
    QObject::connect(items,&QTableWidget::itemChanged,&dlg,[&](QTableWidgetItem* cell){
        if(!cell||cell->column()!=0)return;
        const auto id=cell->data(Qt::UserRole).toString().toStdString();
        const auto* record=catalog.byId(id);if(!record)return;
        const auto old=catarinaText(record->code),next=cell->text().trimmed().toUpper();
        {const QSignalBlocker b(items);cell->setText(old);}
        if(next!=old)saveCodes({id},next);
    });
    auto selectedAudioIds=[&]{
        std::vector<std::string> ids;
        for(const auto& row:items->selectionModel()->selectedRows(0))
            if(auto* cell=items->item(row.row(),0))ids.push_back(cell->data(Qt::UserRole).toString().toStdString());
        return ids;
    };
    auto showValidity=[&](const std::vector<std::string>& ids){
        if(!enabled||codeBusy||ids.empty())return;
        const auto* first=catalog.byId(ids.front());if(!first)return;
        const auto firstFrom=first->validFrom,firstUntil=first->validUntil;
        bool mixed=false;
        for(const auto& id:ids){
            const auto* r=catalog.byId(id);if(!r)return;
            if(r->validFrom!=firstFrom||r->validUntil!=firstUntil)mixed=true;
        }
        QDialog period(&dlg);period.setWindowTitle("Vigência do áudio");period.setWindowModality(Qt::WindowModal);
        auto* layout=new QVBoxLayout(&period);layout->setContentsMargins(12,10,12,10);layout->setSpacing(7);
        auto* name=new QLabel(ids.size()==1?QFileInfo(catarinaText(first->filename)).completeBaseName():QString("%1 áudios selecionados").arg(static_cast<qulonglong>(ids.size())),&period);
        name->setObjectName("acervoH2");name->setWordWrap(true);layout->addWidget(name);
        if(ids.size()==1){auto* code=new QLabel("Código: "+catarinaText(first->code),&period);layout->addWidget(code);}
        auto* hint=new QLabel(mixed?"Os áudios têm datas diferentes. Defina o novo período para todos ou remova as vigências.":"Sem horário: dia inteiro. Com horário: início inclusivo, fim exclusivo (às 12:00 já não entra no rodízio).",&period);
        hint->setWordWrap(true);layout->addWidget(hint);
        auto* dates=new QGridLayout;dates->setSpacing(5);
        auto* useFrom=new QCheckBox("Início",&period);auto* useUntil=new QCheckBox("Fim",&period);
        auto* fromDate=new QDateEdit(&period);auto* untilDate=new QDateEdit(&period);
        auto* useFromTime=new QCheckBox("Hora",&period);auto* useUntilTime=new QCheckBox("Hora",&period);
        auto* fromTime=new QTimeEdit(&period);auto* untilTime=new QTimeEdit(&period);
        fromTime->setDisplayFormat("HH:mm");untilTime->setDisplayFormat("HH:mm");
        fromTime->setTime(QTime(0,0));untilTime->setTime(QTime(12,0));
        if(!mixed&&firstFrom.size()==16){useFromTime->setChecked(true);fromTime->setTime(QTime::fromString(catarinaText(firstFrom.substr(11,5)),"HH:mm"));}
        if(!mixed&&firstUntil.size()==16){useUntilTime->setChecked(true);untilTime->setTime(QTime::fromString(catarinaText(firstUntil.substr(11,5)),"HH:mm"));}
        auto prepareDate=[](QDateEdit* field,const std::string& iso){
            field->setCalendarPopup(true);field->setDisplayFormat("dd/MM/yyyy");
            field->setDateRange(QDate(1,1,1),QDate(9999,12,31));
            const auto initial=QDate::fromString(catarinaText(iso.substr(0,10)),Qt::ISODate);
            field->setDate(initial.isValid()?initial:QDate::currentDate());
        };
        prepareDate(fromDate,mixed?std::string():firstFrom);prepareDate(untilDate,mixed?std::string():firstUntil);
        useFrom->setChecked(!mixed&&!firstFrom.empty());useUntil->setChecked(!mixed&&!firstUntil.empty());
        dates->addWidget(useFrom,0,0);dates->addWidget(fromDate,0,1);
        dates->addWidget(useUntil,1,0);dates->addWidget(untilDate,1,1);
        dates->addWidget(useFromTime,0,2);dates->addWidget(fromTime,0,3);
        dates->addWidget(useUntilTime,1,2);dates->addWidget(untilTime,1,3);layout->addLayout(dates);
        auto boundary=[](QCheckBox* use,QDateEdit* day,QCheckBox* hour,QTimeEdit* clock){
            if(!use->isChecked())return std::string();
            auto value=day->date().toString(Qt::ISODate);
            if(hour->isChecked())value+="T"+clock->time().toString("HH:mm");
            return value.toStdString();
        };
        auto* warning=new QLabel(&period);warning->setWordWrap(true);warning->setStyleSheet("color:#ffb569");layout->addWidget(warning);
        auto* buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel,&period);
        buttons->button(QDialogButtonBox::Save)->setText("Salvar");
        buttons->button(QDialogButtonBox::Cancel)->setText("Cancelar");
        auto* remove=buttons->addButton("Remover vigência",QDialogButtonBox::DestructiveRole);
        bool clearRequested=false;remove->setEnabled(mixed||!firstFrom.empty()||!firstUntil.empty());
        auto validate=[&]{
            fromDate->setEnabled(useFrom->isChecked());untilDate->setEnabled(useUntil->isChecked());
            useFromTime->setEnabled(useFrom->isChecked());useUntilTime->setEnabled(useUntil->isChecked());
            fromTime->setEnabled(useFrom->isChecked()&&useFromTime->isChecked());
            untilTime->setEnabled(useUntil->isChecked()&&useUntilTime->isChecked());
            const bool invalid=!Catalog::validRange(boundary(useFrom,fromDate,useFromTime,fromTime),boundary(useUntil,untilDate,useUntilTime,untilTime));
            warning->setText(invalid?"O término deve ser posterior ao início.":QString());
            buttons->button(QDialogButtonBox::Save)->setEnabled(!invalid&&(useFrom->isChecked()||useUntil->isChecked()));
        };
        QObject::connect(useFrom,&QCheckBox::toggled,&period,validate);
        QObject::connect(useUntil,&QCheckBox::toggled,&period,validate);
        QObject::connect(fromDate,&QDateEdit::dateChanged,&period,validate);
        QObject::connect(untilDate,&QDateEdit::dateChanged,&period,validate);
        QObject::connect(useFromTime,&QCheckBox::toggled,&period,validate);
        QObject::connect(useUntilTime,&QCheckBox::toggled,&period,validate);
        QObject::connect(fromTime,&QTimeEdit::timeChanged,&period,validate);
        QObject::connect(untilTime,&QTimeEdit::timeChanged,&period,validate);
        QObject::connect(buttons,&QDialogButtonBox::accepted,&period,&QDialog::accept);
        QObject::connect(buttons,&QDialogButtonBox::rejected,&period,&QDialog::reject);
        QObject::connect(remove,&QPushButton::clicked,&period,[&]{clearRequested=true;period.accept();});
        layout->addWidget(buttons);validate();period.resize(470,period.sizeHint().height());
        if(period.exec()!=QDialog::Accepted)return;
        const auto from=clearRequested?std::string():boundary(useFrom,fromDate,useFromTime,fromTime);
        const auto until=clearRequested?std::string():boundary(useUntil,untilDate,useUntilTime,untilTime);
        if(codeBusy||manualScanBusy.exchange(true)){status->setText("Cadastro ocupado; tente novamente.");return;}
        struct Release{~Release(){manualScanBusy.store(false);}} release;
        const auto c=catalogDataFile(),f=registeredFoldersFile();
        const auto snapshot=catarina::catalog::CatalogSnapshot::read(c,f);
        Catalog fresh;std::string error;
        if(!snapshot.valid()||!fresh.load(c,error)){status->setText("Vigência não gravada: "+catarinaText(error));return;}
        for(const auto& id:ids)if(!fresh.setValidity(id,from,until,error)){
            status->setText("Vigência não gravada: "+catarinaText(error));return;
        }
        if(!snapshot.unchanged(c,f)||!fresh.saveValidity(c,error)){
            status->setText("Cadastro alterado ou gravação recusada. Vigências anteriores preservadas. "+catarinaText(error));return;
        }
        const int scroll=items->verticalScrollBar()->value();
        catalog=std::move(fresh);refreshItems();
        {const QSignalBlocker guard(items);
         for(int i=0;i<items->rowCount();++i)if(auto* cell=items->item(i,0)){
             const auto id=cell->data(Qt::UserRole).toString().toStdString();
             if(std::find(ids.begin(),ids.end(),id)!=ids.end())items->selectionModel()->select(items->model()->index(i,0),QItemSelectionModel::Select|QItemSelectionModel::Rows);
         }
         items->verticalScrollBar()->setValue(scroll);}
        status->setText(QString("Vigência atualizada para %1 áudio(s). Arquivos e códigos preservados.").arg(static_cast<qulonglong>(ids.size())));
    };
    validityButton->setEnabled(enabled);
    QObject::connect(validityButton,&QPushButton::clicked,&dlg,[&]{showValidity(selectedAudioIds());});
    QObject::connect(items,&QTableWidget::cellDoubleClicked,&dlg,[&](int row,int col){
        if(col==1)if(auto* cell=items->item(row,0))showValidity({cell->data(Qt::UserRole).toString().toStdString()});
    });
    QObject::connect(items,&QTableWidget::cellClicked,&dlg,[&](int row,int col){
        if(col==4&&!(QApplication::keyboardModifiers()&(Qt::ControlModifier|Qt::ShiftModifier)))
            if(auto* cell=items->item(row,0))showValidity({cell->data(Qt::UserRole).toString().toStdString()});
    });
    items->setContextMenuPolicy(Qt::CustomContextMenu);
    QObject::connect(items,&QWidget::customContextMenuRequested,&dlg,[&](const QPoint& at){
        auto* clicked=items->itemAt(at);if(!clicked)return;
        if(!items->selectionModel()->isRowSelected(clicked->row(),QModelIndex()))items->selectRow(clicked->row());
        const auto ids=selectedAudioIds();if(ids.empty())return;
        QMenu menu(items);
        auto* periodAction=menu.addAction("Configurar vigência");periodAction->setEnabled(enabled&&!codeBusy);
        auto* listen=menu.addAction("Pré-escutar");listen->setEnabled(ids.size()==1&&previewPlay->isEnabled());
        auto* markers=menu.addAction("Editar marcadores");markers->setEnabled(ids.size()==1&&editMarkers->isEnabled());
        QAction* batch=nullptr;
        if(ids.size()>1&&enabled&&!codeBusy)batch=menu.addAction("Atribuir código aos selecionados");
        const auto* chosen=menu.exec(items->viewport()->mapToGlobal(at));
        if(!chosen)return;
        if(chosen==periodAction){showValidity(ids);return;}
        if(chosen==listen){playSelected();return;}
        if(chosen==markers){editMarkers->click();return;}
        if(chosen==batch){
            bool ok=false;const auto code=QInputDialog::getText(&dlg,"Código em lote","Código compartilhado",QLineEdit::Normal,QString(),&ok);
            if(ok)saveCodes(ids,code);
        }
    });
    QObject::connect(refreshLibrary,&QPushButton::clicked,&dlg,[&]{
        for(const auto& folder:registry.folders()){
            if(folder.id!=activeScan && std::find(queued.begin(),queued.end(),folder.id)==queued.end())
                queued.push_back(folder.id);
        }
        status->setText("ACERVO: sincronizando pastas cadastradas em segundo plano.");
        startQueued();
    });

    foldersTable->setContextMenuPolicy(Qt::CustomContextMenu);
    QObject::connect(foldersTable,&QWidget::customContextMenuRequested,&dlg,[&](const QPoint& pos){
        if(!foldersTable->itemAt(pos))return;
        foldersTable->selectRow(foldersTable->itemAt(pos)->row());
        QMenu menu(foldersTable);auto* open=menu.addAction("Abrir pasta no Windows");
        auto* copy=menu.addAction("Copiar caminho completo");
        auto* details=menu.addAction("Exibir tipo e grupo");details->setCheckable(true);details->setChecked(!foldersTable->isColumnHidden(2));
        menu.addSeparator();
        auto* personalize=menu.addAction("Personalizar");personalize->setEnabled(editPresentation->isEnabled());
        auto* update=menu.addAction("Atualizar pasta");update->setEnabled(rescan->isEnabled());
        const auto* chosen=menu.exec(foldersTable->viewport()->mapToGlobal(pos));
        if(chosen==open)openRegistered->click();
        else if(chosen==copy)selectedPath->selectAll(),selectedPath->copy();
        else if(chosen==details){const bool show=details->isChecked();foldersTable->setColumnHidden(2,!show);foldersTable->setColumnHidden(3,!show);QSettings().setValue("acervo/showFolderDetails109",show);}
        else if(chosen==personalize)editPresentation->click();
        else if(chosen==update)rescan->click();
    });
    refreshFolders();
    dlg.exec();
    retryQueued.stop();
    QObject::disconnect(codeWatcher,nullptr,&dlg,nullptr);
    stopPreview();
    QObject::disconnect(previewPlayer,nullptr,&dlg,nullptr);
    QObject::disconnect(previewDevices,nullptr,&dlg,nullptr);
    QObject::disconnect(queuedWatcher,nullptr,&dlg,nullptr);
}
