#include "txtpreviewdialog.hpp"
#include "acervodialog.hpp"
#include "audio_catalog.hpp"
#include "legacy_txt_plan.hpp"
#include "plan_staging.hpp"
#include "catalog_snapshot.hpp"
#include <QtConcurrent/QtConcurrentRun>
#include <QFutureWatcher>
#include <QSignalBlocker>

#include <QAbstractItemView>
#include <QColor>
#include <QComboBox>
#include <QDate>
#include <QDateEdit>
#include <QDialog>
#include <QFileDialog>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QSaveFile>
#include <QDir>
#include <QStandardPaths>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QStringList>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTextEdit>
#include <QVBoxLayout>
#include <vector>
#include <memory>

namespace {
QString tokenStatus(const catarina::catalog::TokenResolution& token) {
    const auto& status=token.status;
    if(status=="NAO_ENCONTRADO" && (token.details.find("nao cadastrado")!=std::string::npos || token.details.find("nao cadastrada")!=std::string::npos))return "NÃO RECONHECIDO";
    if(status=="COMANDO_TXT" || status=="COMANDO_HORA_CERTA" || status=="COMANDO_PAUSA" || status=="COMANDO_STREAMING")return "COMANDO";
    if(status=="RESOLVIDO") return "RESOLVIDO";
    if(status=="AMBIGUO") return "AMBÍGUO";
    if(status=="FIXADO_AUSENTE") return "ÁUDIO AUSENTE (FIXADO)";
    if(status=="NAO_ENCONTRADO") return "ÁUDIO AUSENTE";
    if(status=="COMANDO_PENDENTE") return "COMANDO PENDENTE";
    if(status=="FONTE_INCOMPATIVEL") return "FONTE INCOMPATÍVEL";
    if(status=="CADASTRO_PENDENTE") return "CADASTRO PENDENTE";
    return "ITEM NÃO ENCONTRADO";
}
}

void showTxtPreview(QWidget* parent, TxtApplyCallback onApply) {
    QDialog dialog(parent);
    dialog.setObjectName("catarinaTxtPreview101");
    dialog.setWindowTitle("Conferência GRADE / MAPA + acervo — 1.0.5");
    dialog.resize(1200,780);
    auto* root=new QVBoxLayout(&dialog);
    auto* info=new QLabel(
        "PRÉVIA PROTEGIDA: conferência não altera os TXT ou o AR. "
        "CARREGAR NA PLAYLIST exige STOP e confirmação. Áudios ausentes são sinalizados, sem bloquear os demais.",&dialog);
    info->setWordWrap(true);
    info->setStyleSheet("color:#ffcc78;font-weight:bold;");
    root->addWidget(info);

    QSettings settings;
    auto* sources=new QGroupBox("Fontes GRADE e MAPA",&dialog);
    auto* grid=new QGridLayout(sources);
    auto* grade=new QLineEdit(settings.value("txt/gradeFolder").toString(),sources);
    auto* mapa=new QLineEdit(settings.value("txt/mapaFolder").toString(),sources);
    auto* pickGrade=new QPushButton("Escolher GRADE",sources);
    auto* pickMapa=new QPushButton("Escolher MAPA",sources);
    grid->addWidget(new QLabel("GRADE:",sources),0,0);grid->addWidget(grade,0,1);grid->addWidget(pickGrade,0,2);
    grid->addWidget(new QLabel("MAPA:",sources),1,0);grid->addWidget(mapa,1,1);grid->addWidget(pickMapa,1,2);
    QObject::connect(pickGrade,&QPushButton::clicked,&dialog,[&]{
        const auto folder=QFileDialog::getExistingDirectory(&dialog,"Pasta GRADE",grade->text());
        if(!folder.isEmpty())grade->setText(folder);
    });
    QObject::connect(pickMapa,&QPushButton::clicked,&dialog,[&]{
        const auto folder=QFileDialog::getExistingDirectory(&dialog,"Pasta MAPA",mapa->text());
        if(!folder.isEmpty())mapa->setText(folder);
    });
    root->addWidget(sources);

    auto* controls=new QHBoxLayout;
    auto* date=new QDateEdit(QDate::currentDate(),&dialog);
    date->setDisplayFormat("dd/MM/yyyy"); date->setCalendarPopup(true);
    auto* period=new QComboBox(&dialog);
    period->addItem("24 horas",1);period->addItem("48 horas",2);
    period->addItem("7 dias",7);period->setCurrentIndex(0);
    auto* read=new QPushButton("LER TXT / CONFERIR CÓDIGOS",&dialog);
    auto* acervo=new QPushButton("CADASTRAR ACERVO",&dialog);
    auto* exportButton=new QPushButton("EXPORTAR JSON DE TESTE",&dialog);
    auto* directButton=new QPushButton("CARREGAR NA PLAYLIST (TESTE)",&dialog);
    directButton->setStyleSheet("background:#17784c;border:1px solid #249d63;color:white;font-weight:bold;");
    directButton->setEnabled(static_cast<bool>(onApply));
    auto* close=new QPushButton("FECHAR",&dialog);
    controls->addWidget(new QLabel("Iniciar em:",&dialog));controls->addWidget(date);
    controls->addWidget(period);controls->addWidget(read);controls->addWidget(acervo);
    controls->addWidget(exportButton);
    controls->addStretch();controls->addWidget(close);
    QObject::connect(close,&QPushButton::clicked,&dialog,&QDialog::reject);
    QObject::connect(acervo,&QPushButton::clicked,&dialog,[&]{showAcervoDialog(&dialog);});
    root->addLayout(controls);
    auto* directRow=new QHBoxLayout;
    auto* directHint=new QLabel("CARGA DIRETA: sem importar JSON; exige STOP AR e backup da playlist anterior.",&dialog);
    directHint->setWordWrap(true);
    directHint->setStyleSheet("color:#9cd5b5;");
    directRow->addWidget(directHint,1);
    directRow->addWidget(directButton);
    root->addLayout(directRow);

    auto* resultLabel=new QLabel("Cadastre individualmente as pastas MUSIC, VHT, V e COMERCIAIS. Depois clique LER TXT.",&dialog);
    resultLabel->setStyleSheet("color:#8bdcb5;font-weight:600;");
    root->addWidget(resultLabel);
    auto* table=new QTableWidget(&dialog);
    table->setColumnCount(8);
    table->setHorizontalHeaderLabels({"DATA","HORÁRIO","FONTE","CÓDIGOS / COMANDOS","PROGRAMA","TXT","TIPO","RESOLUÇÃO"});
    table->setAlternatingRowColors(true);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->verticalHeader()->setVisible(false);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(3,QHeaderView::Stretch);
    root->addWidget(table,2);
    auto* detailsLabel=new QLabel("Detalhamento do bloco selecionado — cada código é resolvido individualmente.",&dialog);
    detailsLabel->setStyleSheet("color:#9cbddd;font-weight:600;");
    root->addWidget(detailsLabel);
    auto* details=new QTableWidget(&dialog);
    details->setColumnCount(5);
    details->setHorizontalHeaderLabels({"EXPRESSÃO","RESULTADO","CÓDIGO REAL","ARQUIVO ENCONTRADO","OBSERVAÇÃO"});
    details->setEditTriggers(QAbstractItemView::NoEditTriggers);
    details->setSelectionBehavior(QAbstractItemView::SelectRows);
    details->verticalHeader()->setVisible(false);
    details->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    details->horizontalHeader()->setSectionResizeMode(3,QHeaderView::Stretch);
    root->addWidget(details,1);
    auto* errors=new QTextEdit(&dialog);
    errors->setReadOnly(true);errors->setMaximumHeight(92);
    errors->setPlaceholderText("Alertas de TXT, códigos e cadastro aparecem aqui.");
    root->addWidget(errors);
    auto* foot=new QLabel("Somente pastas cadastradas participam de sorteios. Não há classificação automática. "
        "EXPORTAR JSON DE TESTE permanece opcional. CARREGAR NA PLAYLIST "
        "faz a carga DIRETA, somente com o AR parado (áudios ausentes serão ignorados), "
        "backup e confirmação explícita. Para edições do TXT diário use ATUALIZAR GRADE AGORA "
        "nos Ajustes: a sincronização mescla a Playlist FUTURA, não altera o NO AR e "
        "mantém itens anteriores se houver nomes ambíguos.",&dialog);
    foot->setWordWrap(true);root->addWidget(foot);

    std::vector<catarina::catalog::BlockResolution> resolvedBlocks;
    auto showDetails=[&]{
        const int index=table->currentRow();
        details->setRowCount(0);
        if(index<0 || index>=static_cast<int>(resolvedBlocks.size()))return;
        const auto& block=resolvedBlocks[static_cast<std::size_t>(index)];
        details->setRowCount(static_cast<int>(block.tokens.size()));
        for(int row=0;row<static_cast<int>(block.tokens.size());++row){
            const auto& token=block.tokens[static_cast<std::size_t>(row)];
            const QStringList cells={catarinaText(token.token),tokenStatus(token),
                catarinaText(token.code),catarinaText(token.filename),catarinaText(token.details)};
            for(int col=0;col<cells.size();++col){
                auto* item=new QTableWidgetItem(cells[col]);
                const auto state=tokenStatus(token);
                if(state.startsWith("ÁUDIO AUSENTE"))item->setForeground(QColor("#ff7e83"));
                else if(state=="NÃO RECONHECIDO" || !token.ok())item->setForeground(QColor("#ffbd78"));
                item->setToolTip(catarinaText(token.path));
                details->setItem(row,col,item);
            }
        }
    };
    QObject::connect(table,&QTableWidget::itemSelectionChanged,&dialog,showDetails);

    struct Preview {
        catarina::txt::ReadResult result;
        std::vector<catarina::catalog::BlockResolution> blocks;
        catarina::catalog::SelectionJournal journal;
        catarina::catalog::CatalogSnapshot base;
        catarina::catalog::FileSnapshot pins;
        QStringList messages;
        bool ok=false;
    };
    auto* previewWatcher=new QFutureWatcher<std::shared_ptr<Preview>>(&dialog);
    QObject::connect(previewWatcher,&QFutureWatcherBase::finished,&dialog,[&]{
        read->setEnabled(true);acervo->setEnabled(true);exportButton->setEnabled(true);
        directButton->setEnabled(static_cast<bool>(onApply));
        std::shared_ptr<Preview> data;
        try{data=previewWatcher->result();}catch(...){ }
        if(!data){resultLabel->setText("Falha na conferência. Nenhum TXT ou áudio foi alterado.");return;}
        auto& result=data->result;
        auto messages=data->messages;
        resolvedBlocks=std::move(data->blocks);
        const QSignalBlocker blockSignals(table);
        table->setUpdatesEnabled(false);
        table->setRowCount(static_cast<int>(result.blocks.size()));
        int gradeCount=0,mapaCount=0,okCount=0,pendingCount=0;
        for(int i=0;i<static_cast<int>(result.blocks.size());++i){
            const auto& block=result.blocks[static_cast<std::size_t>(i)];
            if(block.source=="GRADE")++gradeCount;else ++mapaCount;
            const auto& r=resolvedBlocks[static_cast<std::size_t>(i)];
            okCount+=r.resolved;pendingCount+=r.pending;
            const QString time=QString("%1:%2").arg(block.minuteOfDay/60,2,10,QChar('0'))
                                        .arg(block.minuteOfDay%60,2,10,QChar('0'));
            const QString status=!data->ok?"CADASTRO/SORTEIOS INDISPONÍVEL":
                r.pending?QString("%1 OK / %2 PENDENTES").arg(r.resolved).arg(r.pending):
                r.tokens.empty()?"BLOCO VAZIO":QString("%1/%2 RESOLVIDOS").arg(r.resolved).arg(static_cast<qlonglong>(r.tokens.size()));
            const QStringList columns={catarinaText(block.date),time,catarinaText(block.source),
                catarinaText(block.codes),catarinaText(block.program),catarinaText(block.sourceFile),
                block.hardStart?(block.flexibleStart?"FLEXÍVEL (~)":"RÍGIDO (!)"):"NORMAL",status};
            for(int col=0;col<columns.size();++col){
                auto* item=new QTableWidgetItem(columns.at(col));
                if(r.pending)item->setForeground(QColor("#ffbd78"));
                else if(block.hardStart)item->setBackground(QColor("#473b19"));
                table->setItem(i,col,item);
            }
        }
        table->setUpdatesEnabled(true);
        if(data->ok && data->journal.changed()){
            std::string saveError;
            if(!data->base.unchanged(catalogDataFile(),registeredFoldersFile()) || !data->pins.unchanged(fixedSelectionsFile()))
                messages<<"Cadastro ou escolhas mudaram durante a conferência. Confira novamente; nada foi sobrescrito.";
            else if(data->journal.save(fixedSelectionsFile(),saveError))messages<<"Escolhas dos códigos fixadas no cadastro local.";
            else messages<<"FALHA AO SALVAR SORTEIOS: "+catarinaText(saveError);
        }
        errors->setPlainText(messages.isEmpty()?"Sem erros graves. Áudios ausentes ficam sinalizados.":messages.join("\n"));
        resultLabel->setText(QString("%1 GRADE + %2 MAPA • %3 códigos resolvidos • %4 pendências • %5 alertas TXT")
                   .arg(gradeCount).arg(mapaCount).arg(okCount).arg(pendingCount).arg(result.errors.size()));
        details->setRowCount(0);
        if(table->rowCount()>0)table->selectRow(0);
        showDetails();
    });
    QObject::connect(read,&QPushButton::clicked,&dialog,[&]{
        if(previewWatcher->isRunning())return;
        settings.setValue("txt/gradeFolder",grade->text().trimmed());
        settings.setValue("txt/mapaFolder",mapa->text().trimmed());
        const auto g=catarinaPathFromQt(grade->text().trimmed()),m=catarinaPathFromQt(mapa->text().trimmed());
        const auto from=date->date().toString("yyyy-MM-dd").toStdString();const auto days=period->currentData().toInt();
        const auto c=catalogDataFile(),f=registeredFoldersFile(),p=fixedSelectionsFile();
        for(auto* button:{read,acervo,exportButton,directButton})button->setEnabled(false);
        resultLabel->setText("Conferindo TXT e Acervo em segundo plano...");
        previewWatcher->setFuture(QtConcurrent::run([g,m,from,days,c,f,p]{
            auto out=std::make_shared<Preview>();
            out->base=catarina::catalog::CatalogSnapshot::read(c,f);out->pins=catarina::catalog::FileSnapshot::read(p);
            out->result=catarina::txt::readWindow(g,m,from,days);
            for(const auto& e:out->result.errors)out->messages<<catarinaText(e);
            catarina::catalog::Catalog catalog;catarina::catalog::FolderRegistry folders;
            catarina::catalog::PoolCache pool;std::string error;
            if(!catalog.load(c,error))out->messages<<"CADASTRO NÃO LIDO: "+catarinaText(error);
            else if(!folders.load(f,error))out->messages<<"PASTAS NÃO LIDAS: "+catarinaText(error);
            else if(!out->journal.load(p,error))out->messages<<"SORTEIOS NÃO LIDOS: "+catarinaText(error);
            else out->ok=true;
            out->blocks.reserve(out->result.blocks.size());
            for(const auto& block:out->result.blocks){
                if(out->ok)out->blocks.push_back(catarina::catalog::resolve(block,catalog,out->journal,&pool,&folders));
                else {catarina::catalog::BlockResolution r;r.blockId=block.id;r.pending=1;out->blocks.push_back(std::move(r));}
            }
            return out;
        }));
    });
    QObject::connect(directButton,&QPushButton::clicked,&dialog,[&]{
        if(!onApply)return;
        const QString gradePath=grade->text().trimmed();
        const QString mapaPath=mapa->text().trimmed();
        if(gradePath.isEmpty() || mapaPath.isEmpty()) {
            QMessageBox::warning(&dialog,"Fontes ausentes",
                "Selecione as DUAS pastas: GRADE e MAPA, antes de montar a programação.");
            return;
        }
        settings.setValue("txt/gradeFolder",gradePath);
        settings.setValue("txt/mapaFolder",mapaPath);
        if(onApply(date->date().toString("yyyy-MM-dd"),period->currentData().toInt()))
            dialog.accept();
    });
    QObject::connect(exportButton,&QPushButton::clicked,&dialog,[&]{
        const QString gradePath=grade->text().trimmed();
        const QString mapaPath=mapa->text().trimmed();
        // Nunca ignorar silenciosamente uma das fontes da emissora.
        if(gradePath.isEmpty() || mapaPath.isEmpty()) {
            QMessageBox::warning(&dialog,"Exportação bloqueada",
                "Configure as DUAS pastas: GRADE e MAPA. Não exportamos apenas metade da programação.");
            return;
        }
        settings.setValue("txt/gradeFolder",gradePath);
        settings.setValue("txt/mapaFolder",mapaPath);
        const auto result=catarina::txt::readWindow(
            catarinaPathFromQt(gradePath),catarinaPathFromQt(mapaPath),
            date->date().toString("yyyy-MM-dd").toStdString(),period->currentData().toInt());
        catarina::catalog::Catalog catalog;
        catarina::catalog::FolderRegistry folders;
        catarina::catalog::SelectionJournal journal;
        std::string error;
        if(!catalog.load(catalogDataFile(),error)) {
            QMessageBox::critical(&dialog,"Cadastro indisponível",catarinaText(error));return;
        }
        if(!folders.load(registeredFoldersFile(),error)) {
            QMessageBox::critical(&dialog,"Pastas indisponíveis",catarinaText(error));return;
        }
        if(folders.folders().empty()) {
            QMessageBox::warning(&dialog,"Pastas não cadastradas","Cadastre as pastas uma a uma no ACERVO antes de exportar.");return;
        }
        if(!journal.load(fixedSelectionsFile(),error)) {
            QMessageBox::critical(&dialog,"Sorteios indisponíveis",catarinaText(error));return;
        }
        const auto prepared=catarina::staging::prepare(result,catalog,journal,&folders);
        if(!prepared.ready()) {
            QStringList problems;
            for(const auto& detail:prepared.errors) problems<<catarinaText(detail);
            errors->setPlainText("EXPORTAÇÃO BLOQUEADA — NADA FOI GERADO:\n"+problems.join("\n"));
            QMessageBox::warning(&dialog,"Exportação bloqueada",
                "Há erros graves de TXT, cadastro ou comandos não suportados. "
                "Nenhuma playlist insegura será criada. Confira a lista de alertas.");
            return;
        }
        if(prepared.missingCount>0 &&
           QMessageBox::warning(&dialog,"Áudios ausentes na exportação",
               QString("Existem %1 itens sem áudio. Eles continuarão aparecendo como ÁUDIO AUSENTE "
                       "na playlist, não serão substituídos e serão ignorados na reprodução.\n\n"
                       "Deseja gerar o JSON de laboratório mesmo assim?")
                  .arg(static_cast<qlonglong>(prepared.missingCount)),
               QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
        // Os sorteios devem ser persistidos ANTES de exportar o JSON.
        // Se falhar a gravação, bloqueamos para evitar outro sorteio na reabertura.
        if(journal.changed() && !journal.save(fixedSelectionsFile(),error)) {
            QMessageBox::critical(&dialog,"Falha ao salvar sorteios",
                catarinaText(error)+". Nenhum JSON foi gerado.");
            return;
        }
        const QString suggested=QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)+
            "/Catarina_TXT_TESTE_"+date->date().toString("yyyyMMdd")+
            QString("_%1dias.json").arg(period->currentData().toInt());
        const QString destination=QFileDialog::getSaveFileName(&dialog,
            "Salvar playlist PREPARADA (não será colocada no AR)",suggested,
            "Programação JSON (*.json)");
        if(destination.isEmpty())return;
        if(QFileInfo::exists(destination)) {
            QMessageBox::warning(&dialog,"Arquivo já existe",
                "Por segurança, escolha OUTRO nome. Nunca sobrescrevemos uma exportação anterior.");
            return;
        }
        QJsonArray blocks;
        for(const auto& b:prepared.timeline.blocks()) {
            QJsonArray items;
            for(const auto& i:b.items) {
                items.push_back(QJsonObject{
                    {"id",catarinaText(i.id)}, {"code",catarinaText(i.code)},
                    {"title",catarinaText(i.title)}, {"path",catarinaText(i.path)},
                    {"type",static_cast<int>(i.type)}, {"duration",i.durationSeconds}});
            }
            blocks.push_back(QJsonObject{
                {"id",catarinaText(b.id)}, {"date",catarinaText(b.date)},
                {"minute",b.minuteOfDay}, {"type",static_cast<int>(b.type)},
                {"label",catarinaText(b.label)}, {"items",items}});
        }
        QJsonObject doc{{"schema",1},{"blocks",blocks}};
        QSaveFile save(destination);
        if(!save.open(QIODevice::WriteOnly)) {
            QMessageBox::critical(&dialog,"Não foi possível salvar",save.errorString());return;
        }
        const QByteArray payload=QJsonDocument(doc).toJson(QJsonDocument::Indented);
        if(save.write(payload)!=payload.size() || !save.commit()) {
            QMessageBox::critical(&dialog,"Falha na gravação",
                "Nenhuma alteração foi feita na playlist operacional.");
            return;
        }
        QMessageBox::information(&dialog,"JSON de teste preparado",
            QString("%1 blocos e %2 itens foram preparados e exportados para:\n%3\n\n"
                    "A programação atual NÃO foi modificada. Para testar a reprodução, "
                    "feche esta janela, PARE o AR e use IMPORTAR JSON no estúdio."
                    "\nO arquivo será importado apenas após sua confirmação.")
                .arg(static_cast<qlonglong>(prepared.blockCount))
                .arg(static_cast<qlonglong>(prepared.itemCount)).arg(destination));
    });

    dialog.exec();
    QObject::disconnect(previewWatcher,nullptr,&dialog,nullptr);
}
