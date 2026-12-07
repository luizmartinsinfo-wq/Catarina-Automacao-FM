"""1.0.8 candidate: folder identity and validity UI / dated TXT resolution.
Apply after patch-qt-107.py. No production release until playout homologation."""
from pathlib import Path
import sys
root=Path(sys.argv[1])
def edit(rel, fn):
    p=root/rel
    s=p.read_text(encoding="utf-8")
    def rep(old,new):
        nonlocal s
        if s.count(old)!=1:
            raise RuntimeError(f"{rel}: unexpected anchor ({s.count(old)}): {old[:120]}")
        s=s.replace(old,new,1)
    def many(old,new):
        nonlocal s
        if old not in s: raise RuntimeError(f"{rel}: missing anchor {old[:100]}")
        s=s.replace(old,new)
    fn(rep,many)
    p.write_text(s,encoding="utf-8")

def header(rep,many):
    rep("    bool manualCode = false;",'''    bool manualCode = false;
    std::string validFrom; // inclusive, YYYY-MM-DD; empty = unrestricted
    std::string validUntil;''')
    rep("    static bool available(const Record& record);",'''    static bool available(const Record& record);
    static bool validDate(const std::string& date);
    static bool inValidity(const Record& record,const std::string& day);
    static std::filesystem::path validityFile(std::filesystem::path catalogFile);
    bool setValidity(const std::string& id,const std::string& from,const std::string& until,std::string& error);
    bool saveValidity(const std::filesystem::path& catalogFile,std::string& error) const;''')
    rep("    void pin(const std::string& key, const std::string& recordId);",'''    void pin(const std::string& key, const std::string& recordId);
    void unpinForValidity(const std::string& key);''')
edit("src/core/audio_catalog.hpp",header)

def core(rep,many):
    rep("#include <array>", "#include <array>\n#include <ctime>")
    rep("bool Catalog::load(const fs::path& path,std::string& error) {",'''bool Catalog::validDate(const std::string& date) {
    if(date.empty())return true;
    if(date.size()!=10||date[4]!='-'||date[7]!='-')return false;
    for(size_t i=0;i<date.size();++i)if(i!=4&&i!=7&&(date[i]<'0'||date[i]>'9'))return false;
    const auto y=std::stoi(date.substr(0,4)),m=std::stoi(date.substr(5,2)),d=std::stoi(date.substr(8,2));
    if(y<1||m<1||m>12||d<1)return false;
    const int days[]={31,28,31,30,31,30,31,31,30,31,30,31};
    return d<=days[m-1]+(m==2&&y%4==0&&(y%100!=0||y%400==0)?1:0);
}
bool Catalog::inValidity(const Record& r,const std::string& day) {
    if(r.validFrom.empty()&&r.validUntil.empty())return true;
    if(day.empty()||!validDate(day))return false;
    return (r.validFrom.empty()||day>=r.validFrom)&&(r.validUntil.empty()||day<=r.validUntil);
}
fs::path Catalog::validityFile(fs::path path){path += ".vigencias";return path;}
bool Catalog::setValidity(const std::string& id,const std::string& from,const std::string& until,std::string& error){
    error.clear();
    if(!validDate(from)||!validDate(until)||(!from.empty()&&!until.empty()&&from>until)){
        error="Datas invalidas ou inicio posterior ao fim.";return false;
    }
    for(auto& r:records_)if(r.id==id){r.validFrom=from;r.validUntil=until;return true;}
    error="Audio nao localizado.";return false;
}
bool Catalog::saveValidity(const fs::path& path,std::string& error)const{
    error.clear();
    return writeAtomically(validityFile(path),"CATARINA_VIGENCIAS_V1",[&](std::ostream& out){
        for(const auto& r:records_)if(!r.validFrom.empty()||!r.validUntil.empty())
            out<<"V "<<std::quoted(r.id)<<' '<<std::quoted(r.validFrom)<<' '<<std::quoted(r.validUntil)<<'\\n';
    },error);
}
bool Catalog::load(const fs::path& path,std::string& error) {''')
    rep('    if(!f.eof()){error="Falha ao ler o cadastro do acervo";return false;}\n    records_=std::move(staged);', '''    if(!f.eof()){error="Falha ao ler o cadastro do acervo";return false;}
    const auto dates=validityFile(path);
    if(fs::exists(dates,ec)){
        if(ec||fs::file_size(dates,ec)>16*1024*1024||ec){error="Vigencias indisponiveis.";return false;}
        std::ifstream vf(dates,std::ios::binary);std::string head;
        if(!vf||!std::getline(vf,head)||head!="CATARINA_VIGENCIAS_V1"){error="Formato de vigencias invalido; original preservado.";return false;}
        std::unordered_map<std::string,std::pair<std::string,std::string>> periods;
        while(std::getline(vf,line)){
            if(line.empty())continue;
            std::istringstream row(line);std::string tag,id,from,until,extra;
            if(!(row>>tag>>std::quoted(id)>>std::quoted(from)>>std::quoted(until))||
                (row>>extra)||tag!="V"||id.empty()||!safeValue(id)||!validDate(from)||!validDate(until)||
                (!from.empty()&&!until.empty()&&from>until)||!periods.emplace(id,std::make_pair(from,until)).second||
                periods.size()>100000){error="Linha de vigencia invalida; original preservado.";return false;}
        }
        if(!vf.eof()){error="Falha ao ler vigencias.";return false;}
        for(auto& record:staged)if(auto it=periods.find(record.id);it!=periods.end()){
            record.validFrom=it->second.first;record.validUntil=it->second.second;
        }
    }else if(ec){error="Falha ao verificar vigencias.";return false;}
    records_=std::move(staged);''')
    rep('const std::string* SelectionJournal::selectCommercial(','''void SelectionJournal::unpinForValidity(const std::string& key){
    if(choices_.erase(key))dirty_=true;
}
const std::string* SelectionJournal::selectCommercial(''')
    # Selection is based on the date of the block, not the date of import.
    rep("    std::set<std::string> used;\n    // Primeiro o nome",'''    std::set<std::string> used;
    const auto eligible=[&](const Record& r){return Catalog::inValidity(r,block.date)&&Catalog::available(r);};
    // Cache is per civil day: the same code may change at midnight.
    const auto validitySuffix=":DAY:"+block.date;
    const auto now=std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local,&now);
#else
    localtime_r(&now,&local);
#endif
    char todayBuffer[16]{};std::strftime(todayBuffer,sizeof(todayBuffer),"%Y-%m-%d",&local);
    const std::string today=todayBuffer;
    const bool futureOrCurrent=block.date>today||(block.date==today&&block.minuteOfDay>=local.tm_hour*60+local.tm_min);
    // Primeiro o nome''')
    rep('const auto cacheKey="NAME:"+block.source+":"+requested;', 'const auto cacheKey="NAME:"+block.source+":"+requested+validitySuffix;')
    rep('!Catalog::available(r))continue;', '!eligible(r))continue;')
    rep('        const auto* previous=journal.find(selectionKey);\n        const auto* pinnedRecord=previous?catalog.byId(*previous):nullptr;', '''        const auto* previous=journal.find(selectionKey);
        const auto* pinnedRecord=previous?catalog.byId(*previous):nullptr;
        // Only a known date restriction may release a future pin. Missing files
        // still follow the existing strict policy; past occurrences are never repinned.
        if(futureOrCurrent&&pinnedRecord&&!Catalog::inValidity(*pinnedRecord,block.date)){
            journal.unpinForValidity(selectionKey);previous=nullptr;pinnedRecord=nullptr;
        }''')
    rep('owner->category=="VINHETA" && Catalog::available(*r);','owner->category=="VINHETA" && eligible(*r);')
    rep('(!registry || registry->byId(record->folderId)) && Catalog::available(*record);','(!registry || registry->byId(record->folderId)) && eligible(*record);')
    rep('(allowLegacyPrefix?":LEGACY_VINHETA:"+code:"");','(allowLegacyPrefix?":LEGACY_VINHETA:"+code:"")+validitySuffix;')
    rep('[&](const Record* r){return !Catalog::available(*r);}),local.end());','[&](const Record* r){return !eligible(*r);}),local.end());')
    rep('const auto commercialKey="COMERCIAL:"+code;','const auto commercialKey="COMERCIAL:"+code+validitySuffix;')
    rep('r->category=="COMERCIAL" && Catalog::available(*r) &&','r->category=="COMERCIAL" && eligible(*r) &&')
    rep('for(const auto* record:matches)if(Catalog::available(*record) &&','for(const auto* record:matches)if(eligible(*record) &&')
    rep('if(const auto* relocated=catalog.relocatedVinheta(*matches.front(),*registry))\n                     present.push_back(relocated);','if(const auto* relocated=catalog.relocatedVinheta(*matches.front(),*registry);relocated&&eligible(*relocated))\n                     present.push_back(relocated);')
edit("src/core/audio_catalog.cpp",core)

def snapshot(rep,many):
    rep("    FileSnapshot catalog, folders;","    FileSnapshot catalog, folders, validity;\n    static std::filesystem::path validityPath(std::filesystem::path c){c += \".vigencias\";return c;}")
    rep("return {FileSnapshot::read(c),FileSnapshot::read(f)};","return {FileSnapshot::read(c),FileSnapshot::read(f),FileSnapshot::read(validityPath(c))};")
    rep("return catalog.valid&&folders.valid;","return catalog.valid&&folders.valid&&validity.valid;")
    rep("return catalog.unchanged(c)&&folders.unchanged(f);","return catalog.unchanged(c)&&folders.unchanged(f)&&validity.unchanged(validityPath(c));")
edit("src/core/catalog_snapshot.hpp",snapshot)

def dialog(rep,many):
    rep('    railLayout->addWidget(tabRegister);railLayout->addWidget(tabFolders);','''    auto* tabValidity=new QPushButton("Central de Vigências",rail);tabValidity->setObjectName("railAction");
    railLayout->addWidget(tabRegister);railLayout->addWidget(tabFolders);railLayout->addWidget(tabValidity);''')
    rep('foldersTable->setColumnCount(5);foldersTable->setHorizontalHeaderLabels({"CÓDIGO","TIPO","GRUPO","ARQUIVOS","CAMINHO"});','''foldersTable->setColumnCount(6);foldersTable->setHorizontalHeaderLabels({"NOME DA PASTA","CÓDIGO","TIPO","GRUPO","ARQUIVOS","CAMINHO"});''')
    rep('''    foldersTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    foldersTable->horizontalHeader()->setSectionResizeMode(4,QHeaderView::Stretch);
    foldersPanel->addWidget(foldersTable,1);''','''    foldersTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    foldersTable->setColumnWidth(0,175);foldersTable->setColumnWidth(1,78);foldersTable->setColumnWidth(2,85);
    foldersTable->setColumnWidth(3,85);foldersTable->setColumnWidth(4,68);foldersTable->setColumnWidth(5,230);
    foldersTable->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    foldersPanel->addWidget(foldersTable,1);
    auto* selectedPath=new QLineEdit(foldersFrame);selectedPath->setReadOnly(true);
    selectedPath->setPlaceholderText("Caminho completo da pasta selecionada");
    auto* openRegistered=new QPushButton("ABRIR PASTA",foldersFrame);
    auto* pathLine=new QHBoxLayout;pathLine->addWidget(selectedPath,1);pathLine->addWidget(openRegistered);
    foldersPanel->addLayout(pathLine);
    openRegistered->setEnabled(false);
    QObject::connect(openRegistered,&QPushButton::clicked,&dlg,[&]{
        if(QFileInfo(selectedPath->text()).isDir())QDesktopServices::openUrl(QUrl::fromLocalFile(selectedPath->text()));
        else QMessageBox::information(&dlg,"Pasta indisponível","O caminho selecionado não está acessível.");
    });''')
    rep('    pages->addWidget(manage);','''    pages->addWidget(manage);
    auto* validityPage=new QWidget(pages);
    auto* validityLayout=new QVBoxLayout(validityPage);validityLayout->setContentsMargins(2,0,2,0);
    auto* validityTitle=new QLabel("Central de Vigências",validityPage);validityTitle->setObjectName("acervoH2");
    validityLayout->addWidget(validityTitle);
    auto* validityHint=new QLabel("Edite início e fim com dois cliques (DD/MM/AAAA). Deixe em branco para remover o limite. As datas são inclusivas. O arquivo e o código permanecem intactos.",validityPage);
    validityHint->setWordWrap(true);validityHint->setObjectName("acervoCaption");validityLayout->addWidget(validityHint);
    auto* validityFilters=new QHBoxLayout;
    auto* validitySearch=new QLineEdit(validityPage);validitySearch->setPlaceholderText("Buscar áudio, código ou pasta");validitySearch->setClearButtonEnabled(true);
    auto* validityState=new QComboBox(validityPage);validityState->addItems({"Todos","Com vigência","Vigentes","Agendados","Expirados","Sem período"});
    validityFilters->addWidget(validitySearch,1);validityFilters->addWidget(validityState);validityLayout->addLayout(validityFilters);
    auto* validityTable=new QTableWidget(validityPage);validityTable->setColumnCount(6);
    validityTable->setHorizontalHeaderLabels({"CÓDIGO","ÁUDIO","PASTA","INÍCIO","FIM","SITUAÇÃO"});
    validityTable->setSelectionBehavior(QAbstractItemView::SelectRows);validityTable->setSelectionMode(QAbstractItemView::SingleSelection);
    validityTable->setEditTriggers(QAbstractItemView::DoubleClicked|QAbstractItemView::EditKeyPressed);
    validityTable->setAlternatingRowColors(true);validityTable->verticalHeader()->hide();
    validityTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    validityTable->horizontalHeader()->setSectionResizeMode(1,QHeaderView::Stretch);
    validityTable->setColumnWidth(0,105);validityTable->setColumnWidth(2,160);
    validityTable->setColumnWidth(3,108);validityTable->setColumnWidth(4,108);validityTable->setColumnWidth(5,105);
    validityLayout->addWidget(validityTable,1);
    auto* validityNav=new QHBoxLayout;auto* validityPrev=new QPushButton("ANTERIOR",validityPage);
    auto* validityNext=new QPushButton("PRÓXIMA",validityPage);auto* validityInfo=new QLabel(validityPage);
    auto* validityClear=new QPushButton("REMOVER PERÍODO",validityPage);
    validityNav->addWidget(validityPrev);validityNav->addWidget(validityInfo,1);validityNav->addWidget(validityNext);
    validityNav->addWidget(validityClear);validityLayout->addLayout(validityNav);
    pages->addWidget(validityPage);''')
    rep('for(auto* p:{tabRegister,tabFolders}){','for(auto* p:{tabRegister,tabFolders,tabValidity}){')
    rep('const bool active=(p==(index==0?tabRegister:tabFolders));','const bool active=(p==(index==0?tabRegister:index==1?tabFolders:tabValidity));')
    rep('    QObject::connect(goFolders,&QPushButton::clicked,&dlg,[&]{setPage(1);});','''    QObject::connect(goFolders,&QPushButton::clicked,&dlg,[&]{setPage(1);});
    QObject::connect(tabValidity,&QPushButton::clicked,&dlg,[&]{setPage(2);});''')
    rep('        items->setRowCount(0);\n        const QString search=filter->text().trimmed();','''        const auto* currentFolder=registry.byId(folderId);
        const auto currentPath=currentFolder?catarinaText(currentFolder->path):QString();
        selectedPath->setText(currentPath);selectedPath->setToolTip(currentPath);
        openRegistered->setEnabled(currentFolder!=nullptr);
        const auto currentName=currentFolder?groupSettings.value(presentationPrefix(catarinaText(currentFolder->id))+"nome",QFileInfo(currentPath).fileName()).toString():QString();
        itemsTitle->setText(currentName.isEmpty()?"ÁUDIOS DA PASTA SELECIONADA":"ÁUDIOS — "+currentName);
        itemsTitle->setToolTip(currentPath);
        items->setRowCount(0);
        const QString search=filter->text().trimmed();''')
    rep('''            const QStringList values={catarinaText(f.code),displayType(f.category),
                lg::label(lg::assigned(groupSettings,catarinaText(f.id),catarinaText(f.category),groupOrder)),
                QString::number(static_cast<qlonglong>(registered)),catarinaText(f.path)};
            for(int col=0;col<5;++col){''','''            const QString path=catarinaText(f.path);
            const QString name=groupSettings.value(presentationPrefix(catarinaText(f.id))+"nome",QFileInfo(path).fileName()).toString();
            const QStringList values={name.isEmpty()?path:name,catarinaText(f.code),displayType(f.category),
                lg::label(lg::assigned(groupSettings,catarinaText(f.id),catarinaText(f.category),groupOrder)),
                QString::number(static_cast<qlonglong>(registered)),path};
            for(int col=0;col<6;++col){''')
    rep('                if(col==0)cell->setData(Qt::UserRole,catarinaText(f.id));\n                foldersTable->setItem(i,col,cell);','''                if(col==0)cell->setData(Qt::UserRole,catarinaText(f.id));
                cell->setToolTip(values[0]+"\\n"+path);
                foldersTable->setItem(i,col,cell);''')
    # Central uses the stable record ID. Reload a fresh copy before writing;
    # date file is separate so 1.0.7 can still read the original catalog.
    rep('    refreshFolders();\n    dlg.exec();','''    int validityPageNo=0;
    constexpr int validityPageSize=250;
    const auto formattedDate=[](const std::string& s){
        return s.empty()?QString():QDate::fromString(catarinaText(s),Qt::ISODate).toString("dd/MM/yyyy");
    };
    auto validityStatus=[](const Record& r,const std::string& today){
        if(r.validFrom.empty()&&r.validUntil.empty())return QString("SEM PERÍODO");
        if(!r.validFrom.empty()&&today<r.validFrom)return QString("AGENDADO");
        if(!r.validUntil.empty()&&today>r.validUntil)return QString("EXPIRADO");
        return QString("VIGENTE");
    };
    auto refreshValidity=[&]{
        const QSignalBlocker guard(validityTable);
        validityTable->setUpdatesEnabled(false);
        const auto today=QDate::currentDate().toString(Qt::ISODate).toStdString();
        const auto query=validitySearch->text().trimmed();
        QHash<QString,QString> names;
        for(const auto& folder:registry.folders()){
            const auto path=catarinaText(folder.path),id=catarinaText(folder.id);
            names.insert(id,groupSettings.value(presentationPrefix(id)+"nome",QFileInfo(path).fileName()).toString());
        }
        std::vector<const Record*> visible;
        for(const auto& r:catalog.records()){
            if(!registry.byId(r.folderId))continue;
            const auto state=validityStatus(r,today);
            const auto f=validityState->currentIndex();
            if((f==1&&state=="SEM PERÍODO")||(f==2&&state!="VIGENTE")||(f==3&&state!="AGENDADO")||
               (f==4&&state!="EXPIRADO")||(f==5&&state!="SEM PERÍODO"))continue;
            if(!query.isEmpty()&&!catarinaText(r.code).contains(query,Qt::CaseInsensitive)&&
               !catarinaText(r.filename).contains(query,Qt::CaseInsensitive)&&
               !names.value(catarinaText(r.folderId)).contains(query,Qt::CaseInsensitive)&&
               !catarinaText(r.path).contains(query,Qt::CaseInsensitive))continue;
            visible.push_back(&r);
        }
        const int total=int(visible.size());const int lastPage=std::max(0,(total-1)/validityPageSize);
        validityPageNo=std::clamp(validityPageNo,0,lastPage);
        const int first=validityPageNo*validityPageSize,last=std::min(first+validityPageSize,total);
        validityTable->setRowCount(0);validityTable->setRowCount(last-first);
        for(int i=first;i<last;++i){
            const auto& r=*visible[static_cast<size_t>(i)];
            const auto state=validityStatus(r,today);
            const QStringList values={catarinaText(r.code),catarinaText(r.filename),names.value(catarinaText(r.folderId)),
                formattedDate(r.validFrom),formattedDate(r.validUntil),state};
            for(int c=0;c<6;++c){
                auto* cell=new QTableWidgetItem(values[c]);
                if(c==0)cell->setData(Qt::UserRole,catarinaText(r.id));
                if(c!=3&&c!=4||!enabled)cell->setFlags(cell->flags()&~Qt::ItemIsEditable);
                cell->setToolTip(catarinaText(r.path));
                if(c==5){
                    if(state=="VIGENTE")cell->setForeground(QColor("#71d6a3"));
                    if(state=="AGENDADO")cell->setForeground(QColor("#65b6f3"));
                    if(state=="EXPIRADO")cell->setForeground(QColor("#ed9999"));
                }
                validityTable->setItem(i-first,c,cell);
            }
        }
        validityInfo->setText(QString("%1–%2 de %3 áudios").arg(total?first+1:0).arg(last).arg(total));
        validityPrev->setEnabled(validityPageNo>0);validityNext->setEnabled(validityPageNo<lastPage);
        validityClear->setEnabled(enabled&&total>0);validityTable->setUpdatesEnabled(true);
    };
    auto savePeriod=[&](const std::string& id,const QString& fromText,const QString& untilText){
        if(!enabled)return;
        auto parse=[](const QString& input,std::string& result){
            const auto text=input.trimmed();if(text.isEmpty()){result.clear();return true;}
            auto date=QDate::fromString(text,"dd/MM/yyyy");
            if(!date.isValid())date=QDate::fromString(text,Qt::ISODate);
            if(!date.isValid())return false;
            result=date.toString(Qt::ISODate).toStdString();return true;
        };
        std::string from,until,error;
        if(!parse(fromText,from)||!parse(untilText,until)||(!from.empty()&&!until.empty()&&from>until)){
            status->setText("Datas inválidas. Use DD/MM/AAAA; início não pode ser depois do fim.");refreshValidity();return;
        }
        if(manualScanBusy.exchange(true)){status->setText("Cadastro ocupado; tente novamente.");refreshValidity();return;}
        struct Release{~Release(){manualScanBusy.store(false);}} release;
        const auto c=catalogDataFile(),f=registeredFoldersFile();
        const auto snapshot=catarina::catalog::CatalogSnapshot::read(c,f);
        Catalog fresh;
        if(!snapshot.valid()||!fresh.load(c,error)||!fresh.setValidity(id,from,until,error)||!snapshot.unchanged(c,f)||!fresh.saveValidity(c,error)){
            status->setText("Vigência não gravada: "+catarinaText(error));refreshValidity();return;
        }
        catalog=std::move(fresh);
        status->setText("Vigência salva. Código, arquivo e cadastro original preservados.");
        refreshValidity();
    };
    QObject::connect(validityTable,&QTableWidget::itemChanged,&dlg,[&](QTableWidgetItem* cell){
        if(!cell||(cell->column()!=3&&cell->column()!=4))return;
        const int row=cell->row();auto* id=validityTable->item(row,0);
        auto* from=validityTable->item(row,3);auto* until=validityTable->item(row,4);
        if(id&&from&&until)savePeriod(id->data(Qt::UserRole).toString().toStdString(),from->text(),until->text());
    });
    QObject::connect(validityClear,&QPushButton::clicked,&dlg,[&]{
        if(auto* cell=validityTable->item(validityTable->currentRow(),0))
            savePeriod(cell->data(Qt::UserRole).toString().toStdString(),QString(),QString());
    });
    QObject::connect(validityPrev,&QPushButton::clicked,&dlg,[&]{--validityPageNo;refreshValidity();});
    QObject::connect(validityNext,&QPushButton::clicked,&dlg,[&]{++validityPageNo;refreshValidity();});
    QTimer validityFilterTimer;validityFilterTimer.setSingleShot(true);validityFilterTimer.setInterval(250);
    QObject::connect(validitySearch,&QLineEdit::textChanged,&dlg,[&]{validityFilterTimer.start();});
    QObject::connect(&validityFilterTimer,&QTimer::timeout,&dlg,[&]{validityPageNo=0;refreshValidity();});
    QObject::connect(validityState,qOverload<int>(&QComboBox::currentIndexChanged),&dlg,[&]{validityPageNo=0;refreshValidity();});
    QObject::connect(tabValidity,&QPushButton::clicked,&dlg,[&]{validityPageNo=0;refreshValidity();});
    foldersTable->setContextMenuPolicy(Qt::CustomContextMenu);
    QObject::connect(foldersTable,&QWidget::customContextMenuRequested,&dlg,[&](const QPoint& pos){
        if(!foldersTable->itemAt(pos))return;
        foldersTable->selectRow(foldersTable->itemAt(pos)->row());
        QMenu menu(foldersTable);auto* open=menu.addAction("Abrir pasta no Windows");
        auto* copy=menu.addAction("Copiar caminho completo");
        const auto* chosen=menu.exec(foldersTable->viewport()->mapToGlobal(pos));
        if(chosen==open)openRegistered->click();
        else if(chosen==copy)selectedPath->selectAll(),selectedPath->copy();
    });
    refreshFolders();
    dlg.exec();''')
    rep('ACERVO • R21Y','ACERVO • 1.0.8')
    rep('Cadastro do Acervo | 1.0.7','Cadastro do Acervo | 1.0.8')
edit("src/ui/acervodialog.cpp",dialog)

# Protect preparation and revalidation against edits to the validity sidecar.
def main(rep,many):
    rep("if(!includeFile(qtFileName(request.catalogFile),64LL*1024*1024) ||",
        "if(!includeFile(qtFileName(request.catalogFile),64LL*1024*1024) ||\n       !includeFile(qtFileName(catarina::catalog::Catalog::validityFile(request.catalogFile)),16LL*1024*1024) ||")
edit("src/ui/mainwindow.cpp",main)

# Date eligibility is also checked at staging, not just the resolver.
def staging(rep,many):
    rep("!catalog::Catalog::available(*record)) {","(!catalog::Catalog::available(*record)||!catalog::Catalog::inValidity(*record,block.date))) {")
edit("src/core/plan_staging.cpp",staging)

# Tests run even in Release (do not use assert).
(root/"tests/validity_108_tests.cpp").write_text(r'''#include "audio_catalog.hpp"
#include <iostream>
using namespace catarina::catalog;
int main(){
    Record r;r.validFrom="2026-12-01";r.validUntil="2026-12-21";
    if(!Catalog::validDate("")||!Catalog::validDate("2028-02-29")||Catalog::validDate("2026-02-29")||
       Catalog::validDate("2026-13-01")||Catalog::validDate("2026-12-32"))return 1;
    if(Catalog::inValidity(r,"2026-11-30")||!Catalog::inValidity(r,"2026-12-01")||
       !Catalog::inValidity(r,"2026-12-21")||Catalog::inValidity(r,"2026-12-22"))return 2;
    r.validFrom.clear();r.validUntil.clear();if(!Catalog::inValidity(r,""))return 3;
    std::cout<<"Validity dates OK\n";return 0;
}
''',encoding="utf-8")
with (root/"CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(catarina_validity_108_tests tests/validity_108_tests.cpp)\ntarget_link_libraries(catarina_validity_108_tests PRIVATE catarina_core)\nadd_test(NAME Validity108 COMMAND catarina_validity_108_tests)\n")
for rel in ("CMakeLists.txt","src/ui/main.cpp","src/ui/mainwindow.cpp","src/ui/performance_monitor_dialog.hpp","src/ui/txtpreviewdialog.cpp"):
    p=root/rel
    if p.is_file():p.write_text(p.read_text(encoding="utf-8").replace("1.0.7","1.0.8"),encoding="utf-8")
(root/"LEIA_PRIMEIRO_1_0_8.md").write_text("""# Candidato 1.0.8 — não instalar no AR
Central de Vigências, nome e caminho completo de pastas e filtro do resolvedor TXT por data civil.
Datas inclusivas, arquivo independente por ID. Cadastro V3 original permanece legível pela 1.0.7, que NÃO aplica vigências.
Candidato: validar persistência, troca de data, sincronização de blocos futuros, rodízio, execução direta e decks de mixagem pré-carregados, inclusive virada da meia-noite e trilhas individuais. Não publicar como versão estável antes dessa homologação.
""",encoding="utf-8")
print("Patch candidato 1.0.8 aplicado.")
