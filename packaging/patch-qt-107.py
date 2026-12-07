"""Incremental 1.0.7 patch, applied only to the verified 1.0.6 source."""
from pathlib import Path
import sys
root=Path(sys.argv[1])
p=root/"src/ui/acervodialog.cpp"
s=p.read_text(encoding="utf-8")
def replace(old,new):
    global s
    if s.count(old)!=1:
        raise RuntimeError("Unexpected baseline: "+old[:120])
    s=s.replace(old,new,1)
replace('#include <QSettings>', '''#include <QSettings>
#include <QMediaPlayer>
#include <QAudioOutput>
#include <QAudioDevice>
#include <QMediaDevices>
#include <QSlider>''')
replace('items->setEditTriggers(QAbstractItemView::NoEditTriggers);','items->setEditTriggers(QAbstractItemView::DoubleClicked|QAbstractItemView::EditKeyPressed);')
replace('    auto* editAudio=new QPushButton("EDITAR CÓDIGO DOS ÁUDIOS",itemsFrame);', '''    auto* editHint=new QLabel("Dois cliques no código para editar • Enter/Tab salva • Esc cancela",itemsFrame);
    editHint->setWordWrap(true);editHint->setObjectName("acervoCaption");itemsPanel->addWidget(editHint);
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
    QObject::connect(&dlg,&QDialog::finished,&dlg,[&](int){stopPreview();});''')
replace('    itemsPanel->addWidget(editAudio);itemsPanel->addWidget(editMarkers);','    itemsPanel->addWidget(editMarkers);')
replace('unlink,editAudio,editMarkers','unlink,editMarkers')
replace('        pages->setCurrentIndex(index);','        if(index!=1)stopPreview();\n        pages->setCurrentIndex(index);')
replace('    auto* availabilityChecker=new AvailabilityChecker(items);','''    auto playSelected=[&]{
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
    auto* availabilityChecker=new AvailabilityChecker(items);''')
replace('    auto refreshItems=[&]{\n        const QSignalBlocker block(items);','    auto refreshItems=[&]{\n        stopPreview();\n        const QSignalBlocker block(items);')
replace('                if(col==0)cell->setData(Qt::UserRole,catarinaText(r.id));','''                if(col==0)cell->setData(Qt::UserRole,catarinaText(r.id));
                if(col!=0||!enabled)cell->setFlags(cell->flags()&~Qt::ItemIsEditable);''')
replace('    QObject::connect(editMarkers,&QPushButton::clicked,&dlg,[&]{','    QObject::connect(editMarkers,&QPushButton::clicked,&dlg,[&]{\n        stopPreview();')
a=s.index('    QObject::connect(editAudio,&QPushButton::clicked,&dlg,[&]{')
b=s.index('    QObject::connect(refreshLibrary,',a)
s=s[:a]+'''    // A edição individual não abre nenhuma janela. Preparação e serialização fora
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
    items->setContextMenuPolicy(Qt::CustomContextMenu);
    QObject::connect(items,&QWidget::customContextMenuRequested,&dlg,[&](const QPoint& at){
        std::vector<std::string> ids;
        for(const auto& row:items->selectionModel()->selectedRows(0))if(auto* cell=items->item(row.row(),0))ids.push_back(cell->data(Qt::UserRole).toString().toStdString());
        if(ids.size()<2||codeBusy||!enabled)return;
        QMenu menu(items);auto* batch=menu.addAction("Atribuir código aos selecionados");
        if(menu.exec(items->viewport()->mapToGlobal(at))!=batch)return;
        bool ok=false;const auto code=QInputDialog::getText(&dlg,"Código em lote","Código compartilhado",QLineEdit::Normal,QString(),&ok);
        if(ok)saveCodes(ids,code);
    });
'''+s[b:]
replace('    retryQueued.stop();','    retryQueued.stop();\n    QObject::disconnect(codeWatcher,nullptr,&dlg,nullptr);\n    stopPreview();\n    QObject::disconnect(previewPlayer,nullptr,&dlg,nullptr);\n    QObject::disconnect(previewDevices,nullptr,&dlg,nullptr);')
replace('Cadastro do Acervo | R21Y','Cadastro do Acervo | 1.0.7')
p.write_text(s,encoding="utf-8")
for rel in ("CMakeLists.txt","src/ui/main.cpp","src/ui/mainwindow.cpp","src/ui/performance_monitor_dialog.hpp","src/ui/txtpreviewdialog.cpp"):
    f=root/rel
    if f.is_file():
        old=f.read_text(encoding="utf-8")
        f.write_text(old.replace("1.0.6","1.0.7"),encoding="utf-8")
(root/"LEIA_PRIMEIRO_1_0_7.md").write_text("""# 1.0.7 — revisão incremental de Acervo
Duplo clique no código, Enter/Tab salva; Esc cancela. Edição em lote pelo menu de contexto. Preparação do catálogo em segundo plano, commit protegido pelo snapshot existente. Nenhuma alteração no motor de áudio.
Pré-escuta separada com Play/Pause/Stop, busca temporal, volume, placa memorizada, modo automático opcional. Por segurança, sem placa AR identificada, nenhuma saída é liberada. Ao fechar ou trocar placa, a pré-escuta para.
Pendente: regras de vigência aplicadas ao resolvedor e à execução, Central TTS Pro por data, desfazer alterações, homologação visual da situação de rodízio após editar. Homologar em Windows fora do AR antes de instalar.
""",encoding="utf-8")
print("Patch 1.0.7 aplicado à base verificada.")
