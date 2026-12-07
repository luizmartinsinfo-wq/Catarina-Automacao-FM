"""1.0.9: compact Acervo, validity per audio. Apply after patch-qt-108.py."""
from pathlib import Path
import sys
root=Path(sys.argv[1])
p=root/"src/ui/acervodialog.cpp"
s=p.read_text(encoding="utf-8")
def rep(a,b):
    global s
    if s.count(a)!=1: raise RuntimeError(f"Unexpected 1.0.8 anchor ({s.count(a)}): {a[:140]}")
    s=s.replace(a,b,1)
def cut(a,b,replacement=""):
    global s
    start=s.index(a)
    end=s.index(b,start)+len(b)
    s=s[:start]+replacement+s[end:]
rep("#include <QSettings>","#include <QSettings>\n#include <QSplitter>\n#include <QDateEdit>\n#include <QDialogButtonBox>\n#include <QItemSelectionModel>\n#include <QScrollBar>")
# Delete only the redundant page, not the persistent validity data or resolver.
rep('    auto* tabValidity=new QPushButton("Central de Vigências",rail);tabValidity->setObjectName("railAction");\n    railLayout->addWidget(tabRegister);railLayout->addWidget(tabFolders);railLayout->addWidget(tabValidity);',
    '    railLayout->addWidget(tabRegister);railLayout->addWidget(tabFolders);')
cut("    auto* validityPage=new QWidget(pages);","    pages->addWidget(validityPage);")
rep("for(auto* p:{tabRegister,tabFolders,tabValidity}){","for(auto* p:{tabRegister,tabFolders}){")
rep("const bool active=(p==(index==0?tabRegister:index==1?tabFolders:tabValidity));","const bool active=(p==(index==0?tabRegister:tabFolders));")
rep('    QObject::connect(tabValidity,&QPushButton::clicked,&dlg,[&]{setPage(2);});\n','')
# Compact shell and toolbar. Keep the old action objects and signal connections.
rep("hero->setMinimumHeight(108)","hero->setMinimumHeight(48)")
rep("heroRow->setContentsMargins(22,15,22,15);heroRow->setSpacing(18)","heroRow->setContentsMargins(9,4,9,4);heroRow->setSpacing(8)")
rep(".pixmap(78,78)",".pixmap(36,36)")
rep("heroIcon->setFixedSize(80,80)","heroIcon->setFixedSize(38,38)")
rep("studioMic->setFixedSize(70,80)","studioMic->setFixedSize(34,38)")
rep(".pixmap(67,67)",".pixmap(32,32)")
rep("font-size:26px;font-weight:800;","font-size:19px;font-weight:800;")
rep("heroTexts->setSpacing(5)","heroTexts->setSpacing(1)")
rep("outer->setContentsMargins(12,11,12,10);outer->setSpacing(10)","outer->setContentsMargins(6,5,6,5);outer->setSpacing(5)")
rep("rail->setFixedWidth(185)","rail->setFixedWidth(142)")
rep("railLayout->setContentsMargins(8,18,8,16);railLayout->setSpacing(9)","railLayout->setContentsMargins(4,6,4,6);railLayout->setSpacing(4)")
rep("padding:9px 12px;font-size:11px;font-weight:700;","padding:4px 7px;font-size:11px;font-weight:700;")
rep("padding:13px 14px;font-size:12px;","padding:7px 5px;font-size:11px;")
rep("padding:8px 10px;selection-background-color","padding:3px 6px;selection-background-color")
rep("padding:9px;border:none;border-right:","padding:4px;border:none;border-right:")
rep("manageRoot->setSpacing(10)","manageRoot->setSpacing(4)")
rep("auto* lists=new QHBoxLayout;lists->setSpacing(10);","auto* lists=new QSplitter(Qt::Horizontal,manage);lists->setChildrenCollapsible(false);lists->setHandleWidth(6);")
for name in ("foldersPanel","itemsPanel"):
    rep(name+"->setContentsMargins(12,14,12,14);"+name+"->setSpacing(8)",name+"->setContentsMargins(6,5,6,5);"+name+"->setSpacing(4)")
rep("foldersTable->verticalHeader()->setDefaultSectionSize(29)","foldersTable->verticalHeader()->setDefaultSectionSize(23)")
rep("items->verticalHeader()->setDefaultSectionSize(29)","items->verticalHeader()->setDefaultSectionSize(23)")
rep("for(auto* b:{addFolder,clearForm,goFolders,refreshLibrary})b->setMinimumHeight(45);","for(auto* b:{addFolder,clearForm,goFolders,refreshLibrary})b->setMinimumHeight(27);")
rep("foldersTable->setColumnWidth(0,175);foldersTable->setColumnWidth(1,78);foldersTable->setColumnWidth(2,85);\n    foldersTable->setColumnWidth(3,85);foldersTable->setColumnWidth(4,68);foldersTable->setColumnWidth(5,230);",
'''foldersTable->horizontalHeader()->setSectionResizeMode(0,QHeaderView::Stretch);
    foldersTable->setColumnWidth(1,88);foldersTable->setColumnWidth(2,86);
    foldersTable->setColumnWidth(3,86);foldersTable->setColumnWidth(4,68);
    foldersTable->setColumnHidden(5,true);
    const bool folderDetails=QSettings().value("acervo/showFolderDetails109",false).toBool();
    foldersTable->setColumnHidden(2,!folderDetails);foldersTable->setColumnHidden(3,!folderDetails);''')
rep('auto* openRegistered=new QPushButton("ABRIR PASTA",foldersFrame);','auto* openRegistered=new QPushButton(foldersFrame);openRegistered->setIcon(dlg.style()->standardIcon(QStyle::SP_DirOpenIcon));openRegistered->setFixedSize(29,27);openRegistered->setToolTip("Abrir pasta no Windows");')
rep("auto* folderActions=new QGridLayout;folderActions->setSpacing(7);","auto* folderActions=new QHBoxLayout;folderActions->setSpacing(3);")
cut("    folderActions->addWidget(editPresentation,0,0);","foldersPanel->addLayout(folderActions);lists->addWidget(foldersFrame,5);",'''    auto compactFolderAction=[&](QPushButton* b,QStyle::StandardPixmap icon,const QString& tip){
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
    foldersFrame->setMinimumWidth(250);lists->addWidget(foldersFrame);''')
rep("lists->addWidget(itemsFrame,7);manageRoot->addLayout(lists,1);",'''itemsFrame->setMinimumWidth(440);lists->addWidget(itemsFrame);lists->setStretchFactor(0,1);lists->setStretchFactor(1,3);
    lists->setSizes({330,900});
    const auto splitterState=QSettings().value("acervo/splitter109").toByteArray();
    if(!splitterState.isEmpty())lists->restoreState(splitterState);
    QObject::connect(&dlg,&QDialog::finished,&dlg,[&](int){QSettings().setValue("acervo/splitter109",lists->saveState());});
    manageRoot->addWidget(lists,1);''')
rep('filter->setClearButtonEnabled(true);itemsPanel->addWidget(filter);','''filter->setClearButtonEnabled(true);
    auto* filterLine=new QHBoxLayout;filterLine->setSpacing(4);filterLine->addWidget(filter,1);
    auto* onlyPeriods=new QCheckBox("Com vigência",itemsFrame);onlyPeriods->setToolTip("Mostrar apenas os áudios com vigência da pasta selecionada");
    filterLine->addWidget(onlyPeriods);
    auto* validityButton=new QPushButton("Vigência",itemsFrame);validityButton->setToolTip("Configurar vigência dos áudios selecionados");
    validityButton->setSizePolicy(QSizePolicy::Maximum,QSizePolicy::Fixed);filterLine->addWidget(validityButton);
    itemsPanel->addLayout(filterLine);''')
rep('items->setColumnCount(4);\n    items->setHorizontalHeaderLabels({"CÓDIGO DO ÁUDIO","ARQUIVO","SITUAÇÃO","CAMINHO"});',
    'items->setColumnCount(5);\n    items->setHorizontalHeaderLabels({"CÓDIGO","ÁUDIO","SITUAÇÃO","CAMINHO","VIGÊNCIA"});')
rep("items->setColumnWidth(0,115);items->setColumnWidth(2,132);","items->setColumnWidth(0,102);items->setColumnWidth(2,110);items->setColumnWidth(4,96);")
rep('    itemsPanel->addWidget(editMarkers);','''    editMarkers->setText("Marcadores");editMarkers->setToolTip("Editar marcadores do áudio selecionado");
    editMarkers->setSizePolicy(QSizePolicy::Maximum,QSizePolicy::Fixed);
    filterLine->addWidget(editMarkers);''')
rep('    editHint->setWordWrap(true);editHint->setObjectName("acervoCaption");itemsPanel->addWidget(editHint);','    editHint->setWordWrap(true);editHint->setObjectName("acervoCaption");editHint->setText("Duplo clique: código para editar • nome para vigência");itemsPanel->addWidget(editHint);')
rep('    auto* pageInfo=new QLabel(itemsFrame);pageRow->addWidget(prevPage);','    prevPage->setText("‹");prevPage->setToolTip("Página anterior");nextPage->setText("›");nextPage->setToolTip("Próxima página");\n    auto* pageInfo=new QLabel(itemsFrame);pageRow->addWidget(prevPage);')
rep('    auto refreshItems=[&]{','''    const auto dateLabel=[](const std::string& iso){
        return iso.empty()?QString("Sem limite"):QDate::fromString(catarinaText(iso),Qt::ISODate).toString("dd/MM/yyyy");
    };
    const auto hasPeriod=[](const Record& r){return !r.validFrom.empty()||!r.validUntil.empty();};
    auto refreshItems=[&]{''')
rep("        for(const auto* r:catalog.byFolder(folderId)){","        for(const auto* r:catalog.byFolder(folderId)){\n            if(onlyPeriods->isChecked()&&!hasPeriod(*r))continue;")
rep('''            const QStringList values={catarinaText(r.code),catarinaText(r.filename),
                "VERIFICANDO...",catarinaText(r.path)};
            for(int col=0;col<4;++col){''','''            const auto today=QDate::currentDate().toString(Qt::ISODate).toStdString();
            QString period="—";QColor periodColor("#91a9be");
            if(hasPeriod(r)){
                if(!r.validFrom.empty()&&today<r.validFrom){period="AGENDADO";periodColor=QColor("#65b6f3");}
                else if(!r.validUntil.empty()&&today>r.validUntil){period="VENCIDO";periodColor=QColor("#ed9999");}
                else if(!r.validUntil.empty()&&QDate::currentDate().daysTo(QDate::fromString(catarinaText(r.validUntil),Qt::ISODate))<=7){period="A VENCER";periodColor=QColor("#ffcf85");}
                else{period="VIGENTE";periodColor=QColor("#71d6a3");}
            }
            const auto name=QFileInfo(catarinaText(r.filename)).completeBaseName();
            const QStringList values={catarinaText(r.code),name,
                "VERIFICANDO...",catarinaText(r.path),period};
            for(int col=0;col<5;++col){''')
rep('                if(col==1)cell->setToolTip(catarinaText(r.filename)+"\\n"+catarinaText(r.path));','''                if(col==1)cell->setToolTip(catarinaText(r.filename)+"\\n"+catarinaText(r.path));
                if(col==4){cell->setForeground(periodColor);cell->setTextAlignment(Qt::AlignCenter);
                    cell->setToolTip("Início: "+dateLabel(r.validFrom)+"\\nFim: "+dateLabel(r.validUntil)+"\\nClique para configurar.");}''')
rep('cell->setToolTip(values[0]+"\\n"+path);','cell->setToolTip(values[0]+"\\nCódigo: "+values[1]+" • "+values[2]+" • "+values[3]+"\\n"+path);')
rep('    QObject::connect(prevPage,&QPushButton::clicked,&dlg,[&]{--audioPage;refreshItems();});','''    QObject::connect(onlyPeriods,&QCheckBox::toggled,&dlg,[&]{audioPage=0;refreshItems();});
    QObject::connect(prevPage,&QPushButton::clicked,&dlg,[&]{--audioPage;refreshItems();});''')
# The folder view's existing context menu gains optional metadata columns and old actions.
rep('auto* copy=menu.addAction("Copiar caminho completo");','''auto* copy=menu.addAction("Copiar caminho completo");
        auto* details=menu.addAction("Exibir tipo e grupo");details->setCheckable(true);details->setChecked(!foldersTable->isColumnHidden(2));
        menu.addSeparator();
        auto* personalize=menu.addAction("Personalizar");personalize->setEnabled(editPresentation->isEnabled());
        auto* update=menu.addAction("Atualizar pasta");update->setEnabled(rescan->isEnabled());''')
rep('else if(chosen==copy)selectedPath->selectAll(),selectedPath->copy();','''else if(chosen==copy)selectedPath->selectAll(),selectedPath->copy();
        else if(chosen==details){const bool show=details->isChecked();foldersTable->setColumnHidden(2,!show);foldersTable->setColumnHidden(3,!show);QSettings().setValue("acervo/showFolderDetails109",show);}
        else if(chosen==personalize)editPresentation->click();
        else if(chosen==update)rescan->click();''')
# Availability display: count only eligible commercial recordings, without changing the resolver.
rep('            std::unordered_map<std::string,int> commercialCounts;\n            for(const auto& r:request.records){','            std::unordered_map<std::string,int> commercialCounts;\n            const auto today=QDate::currentDate().toString(Qt::ISODate).toStdString();\n            for(const auto& r:request.records){')
rep('if(present&&r.category=="COMERCIAL")++commercialCounts[r.code];','if(present&&r.category=="COMERCIAL"&&Catalog::inValidity(r,today))++commercialCounts[r.code];')
rep('else if(r.category=="COMERCIAL")state=QStringLiteral("RODÍZIO (%1 DISPONÍVEIS)").arg(commercialCounts[r.code]);','else if(!Catalog::inValidity(r,today))state="FORA DO PRAZO";\n                else if(r.category=="COMERCIAL")state=QStringLiteral("RODÍZIO (%1)").arg(commercialCounts[r.code]);')
# Replace only the old standalone page logic, then integrate with existing context menu.
cut("    int validityPageNo=0;","    QObject::connect(tabValidity,&QPushButton::clicked,&dlg,[&]{validityPageNo=0;refreshValidity();});")
# Place the shared popup immediately before the original context-menu connection, after codeBusy/saveCodes exist.
rep('    items->setContextMenuPolicy(Qt::CustomContextMenu);', '''    auto selectedAudioIds=[&]{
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
        auto* hint=new QLabel(mixed?"Os áudios têm datas diferentes. Defina o novo período para todos ou remova as vigências.":"Datas inclusivas. Deixe um dos limites desmarcado para não restringi-lo.",&period);
        hint->setWordWrap(true);layout->addWidget(hint);
        auto* dates=new QGridLayout;dates->setSpacing(5);
        auto* useFrom=new QCheckBox("Início",&period);auto* useUntil=new QCheckBox("Fim",&period);
        auto* fromDate=new QDateEdit(&period);auto* untilDate=new QDateEdit(&period);
        auto prepareDate=[](QDateEdit* field,const std::string& iso){
            field->setCalendarPopup(true);field->setDisplayFormat("dd/MM/yyyy");
            field->setDateRange(QDate(1,1,1),QDate(9999,12,31));
            const auto initial=QDate::fromString(catarinaText(iso),Qt::ISODate);
            field->setDate(initial.isValid()?initial:QDate::currentDate());
        };
        prepareDate(fromDate,mixed?std::string():firstFrom);prepareDate(untilDate,mixed?std::string():firstUntil);
        useFrom->setChecked(!mixed&&!firstFrom.empty());useUntil->setChecked(!mixed&&!firstUntil.empty());
        dates->addWidget(useFrom,0,0);dates->addWidget(fromDate,0,1);
        dates->addWidget(useUntil,1,0);dates->addWidget(untilDate,1,1);layout->addLayout(dates);
        auto* warning=new QLabel(&period);warning->setWordWrap(true);warning->setStyleSheet("color:#ffb569");layout->addWidget(warning);
        auto* buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel,&period);
        buttons->button(QDialogButtonBox::Save)->setText("Salvar");
        buttons->button(QDialogButtonBox::Cancel)->setText("Cancelar");
        auto* remove=buttons->addButton("Remover vigência",QDialogButtonBox::DestructiveRole);
        bool clearRequested=false;remove->setEnabled(mixed||!firstFrom.empty()||!firstUntil.empty());
        auto validate=[&]{
            fromDate->setEnabled(useFrom->isChecked());untilDate->setEnabled(useUntil->isChecked());
            const bool invalid=useFrom->isChecked()&&useUntil->isChecked()&&fromDate->date()>untilDate->date();
            warning->setText(invalid?"O início não pode ser posterior ao fim.":QString());
            buttons->button(QDialogButtonBox::Save)->setEnabled(!invalid&&(useFrom->isChecked()||useUntil->isChecked()));
        };
        QObject::connect(useFrom,&QCheckBox::toggled,&period,validate);
        QObject::connect(useUntil,&QCheckBox::toggled,&period,validate);
        QObject::connect(fromDate,&QDateEdit::dateChanged,&period,validate);
        QObject::connect(untilDate,&QDateEdit::dateChanged,&period,validate);
        QObject::connect(buttons,&QDialogButtonBox::accepted,&period,&QDialog::accept);
        QObject::connect(buttons,&QDialogButtonBox::rejected,&period,&QDialog::reject);
        QObject::connect(remove,&QPushButton::clicked,&period,[&]{clearRequested=true;period.accept();});
        layout->addWidget(buttons);validate();period.resize(420,period.sizeHint().height());
        if(period.exec()!=QDialog::Accepted)return;
        const auto from=(!clearRequested&&useFrom->isChecked())?fromDate->date().toString(Qt::ISODate).toStdString():std::string();
        const auto until=(!clearRequested&&useUntil->isChecked())?untilDate->date().toString(Qt::ISODate).toStdString():std::string();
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
    items->setContextMenuPolicy(Qt::CustomContextMenu);''')
cut('        std::vector<std::string> ids;\n        for(const auto& row:items->selectionModel()->selectedRows(0))if(auto* cell=items->item(row.row(),0))ids.push_back(cell->data(Qt::UserRole).toString().toStdString());\n        if(ids.size()<2||codeBusy||!enabled)return;',
    '        if(ok)saveCodes(ids,code);', '''        auto* clicked=items->itemAt(at);if(!clicked)return;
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
        }''')
# Includes explicit QApplication for keyboard modifiers, QSizePolicy for toolbar.
rep("#include <QSplitter>","#include <QSplitter>\n#include <QApplication>\n#include <QSizePolicy>")
s=s.replace("1.0.8","1.0.9")
p.write_text(s,encoding="utf-8")
for rel in ("CMakeLists.txt","src/ui/main.cpp","src/ui/mainwindow.cpp","src/ui/performance_monitor_dialog.hpp","src/ui/txtpreviewdialog.cpp"):
    q=root/rel
    if q.is_file():q.write_text(q.read_text(encoding="utf-8").replace("1.0.8","1.0.9"),encoding="utf-8")
(root/"LEIA_PRIMEIRO_1_0_9.md").write_text("""# 1.0.9 — Acervo compacto (candidato)
Vigência editável diretamente pelo áudio (clique na coluna, duplo clique no nome ou menu de contexto), inclusive em lote pelo menu ou botão. Filtro na pasta atual. Mesma persistência .vigencias da 1.0.8. Não altera motor, GRADE ou MAPA. Testar datas, seleção, pré-escuta e layout em Windows fora do AR antes de homologar.
""",encoding="utf-8")
print("Patch 1.0.9 aplicado.")
