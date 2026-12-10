#include "tts_shortcuts.hpp"
#include "useraccess.hpp"
#include "iconbank.hpp"
#include "studiovisual.hpp"
#include "tts_production/tts_integrated.hpp"
#include <QtWidgets>
#include <QJsonDocument>
#include <QFileDialog>
#include <QRegularExpression>
#include <QSettings>
#include <QDrag>
#include <QMimeData>
#include <QMouseEvent>
#include <QResizeEvent>
#include <QProcess>
#include <QSaveFile>
#include <QTimer>
#include <QUuid>
#include <QStandardPaths>

namespace {
constexpr auto kMime="application/x-catarina-tts-id";
class TtsDragButton:public QPushButton{
public:
    QString id;
    QPoint pressPosition;
    bool dragging=false;
    std::function<void()> onDoubleClick;
    explicit TtsDragButton(const QString& command,QWidget* parent):QPushButton(parent),id(command){
        setMinimumWidth(0);setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
    }
    void setFullText(const QString& value){fullText=value;fitText();}
    QSize minimumSizeHint() const override{return QSize(0,minimumHeight());}
protected:
    void resizeEvent(QResizeEvent* e) override{QPushButton::resizeEvent(e);fitText();}
private:
    QString fullText;
    void fitText(){
        const int available=qMax(12,width()-16-(icon().isNull()?0:iconSize().width()+5));
        QStringList lines;
        for(const auto& line:fullText.split('\n'))lines<<fontMetrics().elidedText(line,Qt::ElideRight,available);
        const auto fitted=lines.join('\n');if(text()!=fitted)setText(fitted);
    }
protected:
    void mousePressEvent(QMouseEvent* e)override{dragging=false;pressPosition=e->pos();QPushButton::mousePressEvent(e);}
    void mouseMoveEvent(QMouseEvent* e)override{
        if(!(e->buttons()&Qt::LeftButton)|| (e->pos()-pressPosition).manhattanLength()<QApplication::startDragDistance())return;
        dragging=true;
        auto* drag=new QDrag(this);auto* mime=new QMimeData;
        mime->setData(kMime,id.toUtf8());drag->setMimeData(mime);drag->exec(Qt::CopyAction);
    }
    void mouseDoubleClickEvent(QMouseEvent* e)override{
        if(e->button()==Qt::LeftButton){
            dragging=true;setDown(false);e->accept();
            if(onDoubleClick)onDoubleClick();
            return;
        }
        QPushButton::mouseDoubleClickEvent(e);
    }
    void mouseReleaseEvent(QMouseEvent* e)override{
        if(dragging){dragging=false;setDown(false);e->accept();return;}
        QPushButton::mouseReleaseEvent(e);
    }
};
QJsonObject lookupJsonObjectById(const QJsonArray& arr,const QString& id){
    for(const auto& v:arr){const auto o=v.toObject();if(o.value("id").toString()==id)return o;}
    return {};
}
}
TtsShortcuts::TtsShortcuts(QWidget* parent):QWidget(parent){
    auto* root=new QVBoxLayout(this);root->setContentsMargins(5,5,5,5);root->setSpacing(5);
    auto* heading=new QLabel("COMANDOS TTS",this);
    heading->setStyleSheet("color:#9fd8ef;font-weight:800;");root->addWidget(heading);
    // Cadastro na propria botoneira: nao exigir navegar ate PROMPTS nem digitar Codigo GRADE.
    auto* commandRow=new QHBoxLayout;
    commandRow->setContentsMargins(0,0,0,0);
    auto* create=new QPushButton("+ NOVO",this);
    auto* production=new QPushButton("ESTÚDIO TTS",this);
    for(auto* b:{create,production}){b->setMinimumWidth(0);b->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);}
    create->setMinimumHeight(34);
    production->setMinimumHeight(34);
    create->setToolTip("Cria um atalho TTS reutilizavel e seu codigo GRADE automaticamente.");
    production->setToolTip("Locutores, prompts, producao e exportacao de audio.");
    commandRow->addWidget(create,1);
    commandRow->addWidget(production,1);
    root->addLayout(commandRow);
    connect(create,&QPushButton::clicked,this,[this]{createShortcut();});
    connect(production,&QPushButton::clicked,this,[this]{
        if(!CatarinaUsers::mayTts())return;
        showIntegratedTtsProduction();
        reloadIfChanged();
    });
    program_=new QComboBox(this);program_->setMinimumWidth(0);program_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);program_->setMinimumContentsLength(0);root->addWidget(program_);
    auto* area=new QScrollArea(this);area->setWidgetResizable(true);area->setFrameShape(QFrame::NoFrame);area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);area->setMinimumWidth(0);
    auto* inner=new QWidget;inner->setMinimumWidth(0);grid_=new QGridLayout(inner);grid_->setColumnStretch(0,1);grid_->setColumnStretch(1,1);grid_->setContentsMargins(1,3,1,3);
    grid_->setSpacing(5);area->setWidget(inner);root->addWidget(area,1);
    // Atualizacao automatica: nao exigir "Atualizar comandos" depois de criar/salvar.
    // Opcoes administrativas ficam em menu, fora do fluxo da locucao.
    auto* footerRow=new QHBoxLayout;
    footerRow->setContentsMargins(0,0,0,0);
    footerRow->addStretch(1);
    auto* adminButton=new QToolButton(this);
    adminButton->setText("⋯");
    adminButton->setToolTip("Opcoes TTS (dados e recarregar)");
    adminButton->setFixedSize(36,29);
    adminButton->setPopupMode(QToolButton::InstantPopup);
    auto* adminMenu=new QMenu(adminButton);
    auto* dataAction=adminMenu->addAction("Dados TTS...");
    auto* refreshAction=adminMenu->addAction("Recarregar lista");
    adminButton->setMenu(adminMenu);
    footerRow->addWidget(adminButton);
    root->addLayout(footerRow);
    status_=new QLabel("",this);status_->setWordWrap(true);
    status_->setStyleSheet("color:#f0cfa2;font-size:10px;");
    status_->hide();root->addWidget(status_);
    connect(refreshAction,&QAction::triggered,this,[this]{
        reload();if(onSettingsChanged)onSettingsChanged();
    });
    connect(dataAction,&QAction::triggered,this,[this]{
        QDialog dialog(this);dialog.setWindowTitle("Dados locais do TTS");dialog.resize(620,190);
        auto* layout=new QVBoxLayout(&dialog);
        auto* form=new QFormLayout;
        auto* catalog=new QLineEdit(catalogFile(),&dialog);catalog->setReadOnly(true);
        auto* audio=new QLineEdit(QSettings().value("tts_bridge/pasta_audios",
            QDir(QStandardPaths::writableLocation(QStandardPaths::MusicLocation))
                .filePath("CATARINA_FM/TTS_GERADOS")).toString(),&dialog);
        auto* choose=new QPushButton("...",&dialog);choose->setFixedWidth(34);
        auto* pathRow=new QHBoxLayout;pathRow->addWidget(audio,1);pathRow->addWidget(choose);
        form->addRow("Cadastro TTS:",catalog);form->addRow("Audios gerados:",pathRow);
        layout->addLayout(form);
        auto* actions=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel,&dialog);
        layout->addWidget(actions);
        connect(choose,&QPushButton::clicked,&dialog,[&]{
            const auto folder=QFileDialog::getExistingDirectory(&dialog,"Pasta dos WAV gerados",audio->text());
            if(!folder.isEmpty())audio->setText(folder);
        });
        connect(actions,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
        connect(actions,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
        if(dialog.exec()==QDialog::Accepted){
            const auto folder=audio->text().trimmed();
            if(!folder.isEmpty()){
                QSettings().setValue("tts_bridge/pasta_audios",folder);
                if(onSettingsChanged)onSettingsChanged();
            }
        }
    });
    connect(program_,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this](int){render();});
    reload();
    auto* syncTimer=new QTimer(this);
    connect(syncTimer,&QTimer::timeout,this,[this]{reloadIfChanged();});
    syncTimer->start(2500);
}
QString TtsShortcuts::ttsExe()const{return QCoreApplication::applicationFilePath();}
QString TtsShortcuts::catalogFile()const{return integratedTtsDataPath();}
void TtsShortcuts::note(const QString& s){
    // Nao manter contadores ou mensagens operacionais ocupando o rodape.
    status_->setText(s);
    status_->setVisible(!s.trimmed().isEmpty());
    QTimer::singleShot(8000,this,[this,s]{
        if(status_ && status_->text()==s)status_->hide();
    });
}
void TtsShortcuts::reloadIfChanged(){
    const QFileInfo file(catalogFile());
    if(file.absoluteFilePath()!=lastCatalogPath_ ||
       file.lastModified()!=lastCatalogModified_ ||
       file.size()!=lastCatalogSize_)reload();
}
void TtsShortcuts::reload(){
    commands_.clear();
    const QFileInfo file(catalogFile());
    lastCatalogPath_=file.absoluteFilePath();
    lastCatalogModified_=file.lastModified();
    lastCatalogSize_=file.size();
    if(!file.isFile() || file.size()>4*1024*1024){note("Nenhum comando ainda. Clique + NOVO para criar.");render();return;}
    QFile in(file.absoluteFilePath());if(!in.open(QIODevice::ReadOnly)){note("Não foi possível abrir o cadastro TTS.");render();return;}
    QJsonParseError p;const auto doc=QJsonDocument::fromJson(in.readAll(),&p);
    if(!doc.isObject()||p.error!=QJsonParseError::NoError){note("Dados TTS não são JSON válido.");render();return;}
    const auto root=doc.object();const auto programs=root.value("programas").toArray();
    const auto voices=root.value("locutores").toArray();
    for(const auto& v:root.value("comandos").toArray()){
        const auto o=v.toObject();
        Entry e;e.id=o.value("id").toString();e.title=o.value("nome").toString();
        e.isHour=o.value("tipoSistema").toString()=="hora_certa";
        // O codigo TTS de Hora Certa e distinto de HORA_CERTA do banco nativo.
        // Cadastros antigos (sem codigoGrade) recebem codigo estavel pelo ID.
        e.code=o.value("codigoGrade").toString().trimmed().toUpper();
        if(e.isHour && !e.code.startsWith("TTS_"))
            e.code="TTS_HORA_"+QString(e.id).remove('-').left(12).toUpper();
        static const QRegularExpression codePattern("^TTS_[A-Z0-9_]{3,28}$");
        if(!codePattern.match(e.code).hasMatch())continue;
        e.programId=o.value("programaId").toString();
        e.command=o;e.voice=lookupJsonObjectById(voices,o.value("locutorId").toString());
        e.program=lookupJsonObjectById(programs,e.programId);e.programName=e.program.value("nome").toString("SEM PROGRAMA");
        if(!e.id.isEmpty()&&!e.title.isEmpty())commands_.push_back(e);
    }
    // Public contract for Maker: only scheduling metadata, NEVER keys,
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
    QSignalBlocker blocker(program_);program_->clear();program_->addItem("TODOS OS PROGRAMAS","");
    QStringList names;
    for(const auto& e:commands_)if(!names.contains(e.programId+"|"+e.programName))names<<e.programId+"|"+e.programName;
    names.sort(Qt::CaseInsensitive);
    for(const auto& n:names){const int at=n.indexOf('|');program_->addItem(n.mid(at+1),n.left(at));}
    const int index=program_->findData(previous);program_->setCurrentIndex(index>=0?index:0);
    render();
    // Quantidade de atalhos fica no tooltip; nao ocupa uma linha fixa.
    program_->setToolTip(QString::number(commands_.size())+" comandos disponiveis.");
}
bool TtsShortcuts::byId(const QString& id,Entry& out)const{
    for(const auto& e:commands_)if(e.id==id){out=e;return true;}return false;
}
bool TtsShortcuts::byCode(const QString& code,Entry& out)const{
    int matches=0;
    for(const auto& e:commands_)if(e.code.compare(code,Qt::CaseInsensitive)==0){out=e;++matches;}
    return matches==1; // recusar ambiguidade em vez de escolher voz errada
}
bool TtsShortcuts::saveCommand(const QString& id,const QJsonObject& changed){
    QFile source(catalogFile());
    if(!source.open(QIODevice::ReadOnly))return false;
    QJsonParseError parse;
    auto doc=QJsonDocument::fromJson(source.readAll(),&parse);
    source.close(); // Windows: QSaveFile precisa substituir o destino sem handles abertos.
    if(parse.error!=QJsonParseError::NoError||!doc.isObject())return false;
    QJsonObject root=doc.object();
    QJsonArray commands=root.value("comandos").toArray();
    bool found=false;
    for(int i=0;i<commands.size();++i){
        if(commands.at(i).toObject().value("id").toString()!=id)continue;
        if(changed.isEmpty())commands.removeAt(i);
        else commands.replace(i,changed);
        found=true;break;
    }
    if(!found)return false;
    root["comandos"]=commands;
    QSaveFile output(catalogFile());
    const QByteArray bytes=QJsonDocument(root).toJson(QJsonDocument::Indented);
    if(!output.open(QIODevice::WriteOnly))return false;
    if(output.write(bytes)!=bytes.size()){output.cancelWriting();return false;}
    if(!output.commit())return false;
    reload();
    if(onSettingsChanged)onSettingsChanged();
    return true;
}
void TtsShortcuts::createShortcut(){
    if(!CatarinaUsers::mayTts())return;
    // Uma tela, tres controles: nome, texto, validade. Codigo e locutor sao automaticos.
    const QString path=catalogFile();
    QJsonObject root;
    {
        QFile source(path);
        if(source.exists()){
            if(!source.open(QIODevice::ReadOnly)){
                QMessageBox::warning(this,"Novo comando","Nao consegui abrir o cadastro TTS: "+source.errorString());
                return;
            }
            const QByteArray raw=source.readAll();
            source.close();
            QJsonParseError parse;
            const auto doc=QJsonDocument::fromJson(raw,&parse);
            if(!doc.isObject() || parse.error!=QJsonParseError::NoError){
                QMessageBox::warning(this,"Novo comando","Cadastro TTS invalido. Nao alterei seus dados.");return;
            }
            root=doc.object();
        }
    }
    const QJsonArray voices=root.value("locutores").toArray();
    QDialog dialog(this);
    dialog.setWindowTitle("Novo comando TTS");
    dialog.resize(530,355);
    auto* layout=new QVBoxLayout(&dialog);
    auto* name=new QLineEdit(&dialog);
    name->setPlaceholderText("Nome do botao");
    layout->addWidget(new QLabel("Nome",&dialog));
    layout->addWidget(name);
    auto* content=new QPlainTextEdit(&dialog);
    content->setPlaceholderText("Texto para leitura ao vivo ou geracao de voz (pode deixar vazio). ");
    layout->addWidget(new QLabel("Texto (opcional)",&dialog));
    layout->addWidget(content,1);
    auto* daily=new QCheckBox("Atualizar diariamente (noticia / boletim)",&dialog);
    daily->setChecked(false); // Comandos simples sao permanentes ate o operador escolher diario.
    daily->setToolTip("Ligado: nunca usar audio de dias anteriores. Desligado: vinhetas e drops fixos.");
    layout->addWidget(daily);
    auto* options=new QToolButton(&dialog);
    options->setText("Mais opcoes");
    options->setCheckable(true);
    options->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    options->setArrowType(Qt::RightArrow);
    layout->addWidget(options);
    auto* advanced=new QWidget(&dialog);
    auto* form=new QFormLayout(advanced);
    auto* voice=new QComboBox(advanced);
    voice->addItem("Sem locutor (somente texto)",QString());
    for(const auto& value:voices){
        const auto v=value.toObject();
        const QString id=v.value("id").toString();
        const QString title=v.value("nome").toString().trimmed();
        if(!id.isEmpty() && !title.isEmpty())voice->addItem(title,id);
    }
    if(voice->count()>1)voice->setCurrentIndex(1);
    form->addRow("Locutor da voz:",voice);
    advanced->setVisible(false);
    layout->addWidget(advanced);
    connect(options,&QToolButton::toggled,&dialog,[=](bool open){
        advanced->setVisible(open);
        options->setArrowType(open?Qt::DownArrow:Qt::RightArrow);
    });
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel,&dialog);
    buttons->button(QDialogButtonBox::Save)->setText("SALVAR");
    layout->addWidget(buttons);
    connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{
        if(name->text().trimmed().isEmpty()){
            QMessageBox::information(&dialog,"Nome obrigatorio","Digite o nome do comando.");
            name->setFocus();return;
        }
        dialog.accept();
    });
    name->setFocus();
    if(dialog.exec()!=QDialog::Accepted)return;

    // Reabre o cadastro sem manter handles abertos durante QSaveFile::commit (Windows).
    {
        QFile current(path);
        if(current.exists()){
            if(!current.open(QIODevice::ReadOnly)){
                QMessageBox::warning(this,"Novo comando","Falha ao reler cadastro TTS: "+current.errorString());return;
            }
            const auto raw=current.readAll();
            current.close();
            QJsonParseError parse;
            const auto doc=QJsonDocument::fromJson(raw,&parse);
            if(!doc.isObject() || parse.error!=QJsonParseError::NoError){
                QMessageBox::warning(this,"Novo comando","O cadastro mudou e nao pode ser lido. Nada foi alterado.");return;
            }
            root=doc.object();
        }
    }
    QJsonArray commands=root.value("comandos").toArray();
    QString id,code;
    bool unique=false;
    for(int attempt=0;attempt<8 && !unique;++attempt){
        id=QUuid::createUuid().toString(QUuid::WithoutBraces);
        code="TTS_"+QString(id).remove('-').left(12).toUpper();
        unique=true;
        for(const auto& item:commands){
            const auto previous=item.toObject();
            if(previous.value("id").toString()==id ||
               previous.value("codigoGrade").toString().compare(code,Qt::CaseInsensitive)==0){
                unique=false;break;
            }
        }
    }
    if(!unique){QMessageBox::warning(this,"Novo comando","Nao consegui criar identificador exclusivo.");return;}
    const QString newText=content->toPlainText().trimmed();
    const QString today=QDate::currentDate().toString("yyyy-MM-dd");
    const QJsonObject command{
        {"id",id},{"nome",name->text().trimmed()},{"codigoGrade",code},
        {"categoria",QString()},{"modo",QStringLiteral("Programado")},
        {"locutorId",voice->currentData().toString()},{"programaId",QString()},
        {"validadeAudio",daily->isChecked()?QStringLiteral("diario"):QStringLiteral("permanente")},
        {"textoManual",newText},{"dataTexto",newText.isEmpty()?QString():today},
        {"atualizadoEm",QDateTime::currentDateTime().toString(Qt::ISODate)},
        {"prompt",QString()},{"exemplo",QString()},
        {"estiloTTS",QStringLiteral("natural")},{"instrucaoVoz",QString()}
    };
    commands.append(command);
    root["comandos"]=commands;
    if(!root.contains("locutores"))root["locutores"]=QJsonArray{};
    if(!root.contains("programas"))root["programas"]=QJsonArray{};
    if(!root.contains("textosSalvos"))root["textosSalvos"]=QJsonArray{};
    if(!root.contains("config"))root["config"]=QJsonObject{};
    if(!root.contains("versao"))root["versao"]=8;
    QSaveFile output(path);
    const QByteArray data=QJsonDocument(root).toJson(QJsonDocument::Indented);
    if(!output.open(QIODevice::WriteOnly)){
        QMessageBox::warning(this,"Nao salvou","Falha ao abrir arquivo de cadastro: "+output.errorString());return;
    }
    if(output.write(data)!=data.size()){
        const QString why=output.errorString();output.cancelWriting();
        QMessageBox::warning(this,"Nao salvou","Falha ao escrever cadastro: "+why);return;
    }
    if(!output.commit()){
        QMessageBox::warning(this,"Nao salvou","Falha ao concluir gravacao: "+output.errorString());return;
    }
    program_->setCurrentIndex(0);
    reload();
    note("Comando criado. Arraste para a GRADE; clique para editar.");
    if(onSettingsChanged)onSettingsChanged();
}
void TtsShortcuts::editShortcut(const QString& id){
    if(!CatarinaUsers::mayTts())return;
    Entry entry;if(!byId(id,entry))return;
    if(entry.isHour){
        showIntegratedTtsProduction(id);
        note("Hora Certa Google: arraste o atalho para a GRADE e escolha Automatico ou Manual.");
        return;
    }
    QDialog dialog(this);
    dialog.setWindowTitle("Atualizar comando TTS - "+entry.title);
    dialog.resize(620,500);
    auto* layout=new QVBoxLayout(&dialog);
    auto* form=new QFormLayout;
    auto* name=new QLineEdit(entry.title,&dialog);
    auto* validity=new QComboBox(&dialog);
    validity->addItem("Diario - valido somente na data da atualizacao","diario");
    validity->addItem("Permanente - vinheta, chamada ou spot","permanente");
    const QString stored=entry.command.value("validadeAudio").toString("diario");
    validity->setCurrentIndex(stored=="permanente"?1:0);
    form->addRow("Nome do botao:",name);
    form->addRow("Validade:",validity);
    layout->addLayout(form);
    auto* info=new QLabel("O mesmo botao pode ser arrastado varias vezes. Atualizar o texto gera nova versao para as futuras posicoes na GRADE.",&dialog);
    info->setWordWrap(true);layout->addWidget(info);
    auto* edit=new QPlainTextEdit(entry.command.value("textoManual").toString(),&dialog);
    edit->setPlaceholderText("Digite o texto confirmado para a locucao ou noticia. Sem texto atualizado no dia, o comando diario sera pulado.");
    layout->addWidget(edit,1);
    auto* stamp=new QLabel("Ultima atualizacao: "+entry.command.value("dataTexto").toString("nao gerada"),&dialog);
    layout->addWidget(stamp);
    auto* actions=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel,&dialog);
    layout->addWidget(actions);
    connect(actions,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
    connect(actions,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    if(dialog.exec()!=QDialog::Accepted)return;
    if(name->text().trimmed().isEmpty()){
        QMessageBox::warning(this,"Nome obrigatorio","O botao precisa ter um nome.");return;
    }
    QJsonObject changed=entry.command;
    const QString newText=edit->toPlainText().trimmed();
    const bool revised=true; // Salvar e a confirmacao explicita de conteudo valido para hoje.
    changed["nome"]=name->text().trimmed();
    changed["validadeAudio"]=validity->currentData().toString();
    changed["textoManual"]=newText;
    if(revised){
        changed["dataTexto"]=newText.isEmpty()?QString():QDate::currentDate().toString("yyyy-MM-dd");
        changed["atualizadoEm"]=QDateTime::currentDateTime().toString(Qt::ISODate);
    }
    if(!saveCommand(id,changed)){
        QMessageBox::warning(this,"Falha ao salvar","Nao foi possivel atualizar o comando TTS.");return;
    }
    note("Comando atualizado. Geracao solicitada para as ocorrencias futuras na GRADE.");
}
void TtsShortcuts::deleteShortcut(const QString& id){
    if(!CatarinaUsers::mayTts())return;
    Entry entry;if(!byId(id,entry))return;
    if(entry.isHour){
        QMessageBox::information(this,"Hora Certa","Gerencie o comando de Hora Certa pela aba Hora Certa do produtor TTS.");return;
    }
    if(QMessageBox::question(this,"Excluir comando",
       "Excluir '"+entry.title+"' do cadastro TTS?\n"
       "Os itens ja posicionados na GRADE continuarao cadastrados, mas nao tocarao ate receber um comando valido.",
       QMessageBox::Yes|QMessageBox::No)!=QMessageBox::Yes)return;
    if(!saveCommand(id,QJsonObject{}))
        QMessageBox::warning(this,"Falha ao excluir","O comando nao foi excluido.");
}
void TtsShortcuts::render(){
    while(auto* child=grid_->takeAt(0)){delete child->widget();delete child;}
    for(int i=0;i<grid_->rowCount();++i)grid_->setRowStretch(i,0);
    int n=0;
    QSettings visualPrefs;
    for(const auto& e:commands_){
        if(!program_->currentData().toString().isEmpty()&&e.programId!=program_->currentData().toString())continue;
        auto* button=new TtsDragButton(e.id,this);
        const bool permanent=e.command.value("validadeAudio").toString()=="permanente";
        const QString stamp=e.command.value("dataTexto").toString();
        const QString today=QDate::currentDate().toString("yyyy-MM-dd");
        const QString marker=e.isHour?"VOZ GOOGLE":permanent?"FIXO":
            stamp==today?"HOJE "+QDate::currentDate().toString("dd/MM"):"ATUALIZAR HOJE";
        const QString full=e.programId.isEmpty()?e.title:e.programName+" — "+e.title;
        const QString voice=e.voice.value("nome").toString("Voz nao definida");
        const QString colorKey="tts_visual/cores/"+(e.programId.isEmpty()?"avulso_"+e.id:"programa_"+e.programId);
        const QString iconKey="tts_visual/icones/"+e.id;
        const auto iconId=visualPrefs.value(iconKey).toString();
        if(!iconId.isEmpty()){button->setIcon(catarina::icons::icon(iconId));button->setIconSize(QSize(20,20));}
        button->setFullText((e.programId.isEmpty()?QString():e.programName+"\n")+e.title+"\n"+voice+" · "+marker);
        const int height=catarina::visual::number(visualPrefs,"visual/tts_altura",64,25,200);
        button->setFixedHeight(height);
        if(height<48)button->setFullText(e.title);
        button->setToolTip(full+"\n"+e.code+"\n"+
            "Situacao do texto cadastrado; o estado WAV e a duracao pertencem a cada ocorrencia na GRADE.\nDuplo clique: inserir na selecao da GRADE. Arraste para a GRADE. Botao direito: editar / atualizar e mais opcoes.\n"+
            (e.isHour?"Hora Certa Google: audio gerado para o minuto real; banco nativo e separado.":
             "Locutor: "+e.voice.value("nome").toString("NAO CADASTRADO")));
        QColor tint(visualPrefs.value(colorKey,"#254361").toString());if(!tint.isValid())tint=QColor("#254361");
        button->setStyleSheet(QString("QPushButton{background:%1;border:1px solid %2;color:%3;border-radius:7px;font-weight:650;padding:4px;}QPushButton:hover{border:2px solid %2;}")
            .arg(tint.name(),tint.lighter(145).name(),catarina::visual::foreground(tint.name())));
        button->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(button,&QWidget::customContextMenuRequested,this,[this,button,id=e.id,colorKey,iconKey,tint,iconId](const QPoint& position){
            if(!CatarinaUsers::mayTts())return;
            QMenu menu(this);
            auto* edit=menu.addAction("Atualizar texto / audio");
            auto* complete=menu.addAction("Editar no produtor TTS");
            auto* color=menu.addAction("Cor do programa / botão...");
            auto* resetColor=menu.addAction("Restaurar cor padrão");
            auto* customIcon=menu.addAction("Escolher ícone / imagem...");
            auto* resetIcon=menu.addAction("Remover ícone personalizado");
            menu.addSeparator();
            auto* remove=menu.addAction("Excluir comando");
            auto* selected=menu.exec(button->mapToGlobal(position));
            if(selected==edit)editShortcut(id);
            else if(selected==complete){showIntegratedTtsProduction(id);reloadIfChanged();}
            else if(selected==color){const QColor c=QColorDialog::getColor(tint,this,"Cor TTS");if(c.isValid()){QSettings().setValue(colorKey,c.name());QTimer::singleShot(0,this,[this]{render();});}}
            else if(selected==resetColor){QSettings().remove(colorKey);QTimer::singleShot(0,this,[this]{render();});}
            else if(selected==customIcon){const auto chosen=catarina::icons::choose(this,iconId);if(!chosen.isEmpty()){QSettings().setValue(iconKey,chosen);QTimer::singleShot(0,this,[this]{render();});}}
            else if(selected==resetIcon){QSettings().remove(iconKey);QTimer::singleShot(0,this,[this]{render();});}
            else if(selected==remove)deleteShortcut(id);
        });
        button->onDoubleClick=[this,id=e.id]{
            QTimer::singleShot(0,this,[this,id]{if(insertCommand)insertCommand(id);});
        };
        grid_->addWidget(button,n/2,n%2);++n;
    }
    grid_->setRowStretch(n/2+1,1);
}
