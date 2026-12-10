#include "programacaodialog.hpp"
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QDir>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QTimeEdit>
#include <QVBoxLayout>
#include <QScrollArea>
#include <algorithm>
#include <cctype>

using catarina::radio::Program;

static QJsonObject toObject(const Program& p){
    return {{"codigo",QString::fromStdString(p.code)},{"nome",QString::fromStdString(p.name)},
        {"inicio",p.startMinute},{"fim",p.endMinute},{"dias",int(p.daysMask)},
        {"trilhas",QString::fromStdString(p.bgFolder)},
        {"vozHoraCerta",QString::fromStdString(p.horaVoiceCode)},
        {"volumeBg",p.bgDb},{"duckDb",p.duckDb},{"intro",p.introMs},
        {"outro",p.outroMs},{"ataque",p.attackMs},{"recuperacao",p.releaseMs},
        {"pausa",p.pauseMs},{"duck",p.ducking},{"ativo",p.enabled},
        {"vinhetaAbertura",QString::fromStdString(p.openingAudioPath)},
        {"monitorarPontualidade",p.monitorPunctuality},
        {"toleranciaPontualidade",p.punctualityToleranceMinutes}};
}
std::vector<Program> readRadioPrograms(){
    const auto raw=QSettings().value("radio_programas/lista_json").toByteArray();
    QJsonParseError err{};
    const auto doc=QJsonDocument::fromJson(raw,&err);
    std::vector<Program> result;
    if(err.error!=QJsonParseError::NoError||!doc.isArray())return result;
    for(const auto& value:doc.array()){
        if(!value.isObject())continue;
        const auto o=value.toObject();
        Program p;
        p.code=o.value("codigo").toString().toStdString();
        p.name=o.value("nome").toString().toStdString();
        p.startMinute=o.value("inicio").toInt(0);p.endMinute=o.value("fim").toInt(0);
        p.daysMask=unsigned(o.value("dias").toInt(127));
        p.bgFolder=o.value("trilhas").toString().toStdString();
        p.horaVoiceCode=o.value("vozHoraCerta").toString().toStdString();
        p.bgDb=o.value("volumeBg").toInt(-20);p.duckDb=o.value("duckDb").toInt(8);
        p.introMs=o.value("intro").toInt(2000);p.outroMs=o.value("outro").toInt(2000);
        p.attackMs=o.value("ataque").toInt(180);p.releaseMs=o.value("recuperacao").toInt(650);
        p.pauseMs=o.value("pausa").toInt(700);p.ducking=o.value("duck").toBool(true);
        p.enabled=o.value("ativo").toBool(true);
        // Importacao de preferencias R21Z18D previas, somente para cadastros
        // ainda sem o campo no JSON. Depois o cadastro passa a ser a fonte unica.
        const auto oldRoot="pontualidade/programas/"+
            QString::fromLatin1(QByteArray::fromStdString(p.code).toHex())+"/";
        const QSettings previous;
        p.monitorPunctuality=o.contains("monitorarPontualidade")?
            o.value("monitorarPontualidade").toBool(true):
            previous.value(oldRoot+"monitorar",true).toBool();
        p.punctualityToleranceMinutes=std::clamp(o.contains("toleranciaPontualidade")?
            o.value("toleranciaPontualidade").toInt(2):
            previous.value(oldRoot+"tolerancia_min",2).toInt(),0,120);
        p.openingAudioPath=(o.contains("vinhetaAbertura")?
            o.value("vinhetaAbertura").toString():
            previous.value(oldRoot+"abertura_audio").toString()).toStdString();
        result.push_back(std::move(p));
    }
    return result;
}
QString radioAutomaticVoiceFolder(){
    return QSettings().value("radio_programas/locucoes_automaticas").toString().trimmed();
}
void showProgramacaoRadioDialog(QWidget* parent){
    QDialog dialog(parent);
    dialog.setWindowTitle("CATARINA R21Z18D | Programação da Rádio e Pontualidade");
    dialog.resize(1060,800);
    dialog.setMinimumSize(860,650);
    dialog.setStyleSheet(R"CSS(
       QDialog {background:#101b2b;color:#e5f6ff;}
       QLabel,QCheckBox,QGroupBox{color:#d6e9f5;}
       QLineEdit,QTimeEdit,QSpinBox,QListWidget {background:#192c40;color:#e9f8ff;
         border:1px solid #41617a;border-radius:7px;padding:7px;}
       QPushButton {background:#245b65;border:1px solid #438c9b;border-radius:7px;
         padding:9px 13px;color:#ffffff;font-weight:600;}
       QPushButton:hover {background:#367987;}
       QGroupBox {border:1px solid #446076;border-radius:10px;margin-top:13px;
         padding-top:14px;font-weight:700;}
       QGroupBox::title {subcontrol-origin:margin;left:12px;}
    )CSS");
    auto programs=readRadioPrograms();
    auto* root=new QVBoxLayout(&dialog);
    auto* title=new QLabel("PROGRAMACAO SEMANAL • IDENTIDADE SONORA",&dialog);
    title->setStyleSheet("font-size:21px;font-weight:800;color:#83dfc6;");root->addWidget(title);
    auto* help=new QLabel("Cada faixa identifica trilhas, volume, ducking e voz da Hora Certa pelo horario PROGRAMADO do bloco, nao pelo relogio do AR.\n"
      "Para uma locucao automatica, salve DDMMHHMMA.mp3 (inicio) ou DDMMHHMMB.mp3 (final).",&dialog);
    help->setWordWrap(true);root->addWidget(help);
    auto* folderRow=new QHBoxLayout;
    auto* folder=new QLineEdit(radioAutomaticVoiceFolder(),&dialog);
    folder->setPlaceholderText("Pasta monitorada: LOCUCOES AUTOMATICAS (arquivos gravados e TTS)");
    auto* chooseFolder=new QPushButton("ESCOLHER PASTA",&dialog);
    folderRow->addWidget(new QLabel("Locucoes automaticas:",&dialog));folderRow->addWidget(folder,1);folderRow->addWidget(chooseFolder);
    root->addLayout(folderRow);
    QObject::connect(chooseFolder,&QPushButton::clicked,&dialog,[&]{
        const auto selected=QFileDialog::getExistingDirectory(&dialog,"Pasta de locucoes automaticas",folder->text());
        if(!selected.isEmpty())folder->setText(selected);
    });
    auto* body=new QHBoxLayout;
    auto* left=new QVBoxLayout;
    auto* list=new QListWidget(&dialog);list->setMinimumWidth(240);left->addWidget(list,1);
    auto* leftBtns=new QHBoxLayout;
    auto* add=new QPushButton("+ PROGRAMA",&dialog);
    auto* del=new QPushButton("EXCLUIR",&dialog);
    leftBtns->addWidget(add);leftBtns->addWidget(del);left->addLayout(leftBtns);
    body->addLayout(left,1);
    auto* scroll=new QScrollArea(&dialog);scroll->setWidgetResizable(true);
    scroll->setStyleSheet("QScrollArea{border:0;background:transparent;}");
    auto* formPanel=new QWidget(scroll);
    auto* vertical=new QVBoxLayout(formPanel);
    auto* form=new QFormLayout;
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    auto* name=new QLineEdit(formPanel);
    auto* code=new QLineEdit(formPanel);
    code->setMaxLength(16);code->setPlaceholderText("AC, BD87, CM, TOP10...");
    form->addRow("Nome do programa:",name);form->addRow("Codigo do programa:",code);
    auto* times=new QHBoxLayout;
    auto* start=new QTimeEdit(QTime(5,0),formPanel);
    auto* end=new QTimeEdit(QTime(8,0),formPanel);
    start->setDisplayFormat("HH:mm");end->setDisplayFormat("HH:mm");
    times->addWidget(new QLabel("Inicio",formPanel));times->addWidget(start);
    times->addSpacing(12);times->addWidget(new QLabel("Fim",formPanel));times->addWidget(end);
    form->addRow("Faixa horaria:",times);
    const QStringList dayLabels={"Dom","Seg","Ter","Qua","Qui","Sex","Sab"};
    auto* days=new QHBoxLayout;
    std::vector<QCheckBox*> dayChecks;
    for(const auto& day:dayLabels){
        auto* cb=new QCheckBox(day,formPanel);cb->setChecked(true);
        days->addWidget(cb);dayChecks.push_back(cb);
    }
    form->addRow("Dias da semana:",days);
    auto* bgRow=new QHBoxLayout;
    auto* bgFolder=new QLineEdit(formPanel);
    bgFolder->setPlaceholderText("Pasta com as trilhas exclusivas deste programa");
    auto* bgPick=new QPushButton("PASTA BG",formPanel);
    bgRow->addWidget(bgFolder,1);bgRow->addWidget(bgPick);
    form->addRow("Trilhas / BG:",bgRow);
    QObject::connect(bgPick,&QPushButton::clicked,&dialog,[&]{
        const auto selected=QFileDialog::getExistingDirectory(&dialog,"Pasta de trilhas do programa",bgFolder->text());
        if(!selected.isEmpty())bgFolder->setText(selected);
    });
    auto spin=[&](int minimum,int maximum,int initial,const QString& suffix){
        auto* s=new QSpinBox(formPanel);s->setRange(minimum,maximum);s->setValue(initial);s->setSuffix(suffix);return s;
    };
    auto* vol=spin(-45,0,-20," dB");auto* reduction=spin(0,24,8," dB");
    auto* intro=spin(0,15000,2000," ms");auto* outro=spin(0,15000,2000," ms");
    auto* attack=spin(30,2000,180," ms");auto* release=spin(100,5000,650," ms");
    auto* pause=spin(100,5000,700," ms");
    auto* duck=new QCheckBox("Ducking dinamico (BG sobe nas pausas)",formPanel);duck->setChecked(true);
    form->addRow("Volume normal BG:",vol);form->addRow("Ducking:",duck);
    form->addRow("Reducao enquanto fala:",reduction);
    form->addRow("Pausa minima da voz:",pause);
    form->addRow("Velocidade de queda:",attack);
    form->addRow("Recuperacao do BG:",release);
    form->addRow("Introducao BG:",intro);form->addRow("Encerramento BG:",outro);
    auto* horaVoice=new QLineEdit(formPanel);
    horaVoice->setPlaceholderText("Codigo de voz cadastrada no Acervo (ex.: VOZ_CARLOS)");
    form->addRow("Voz da Hora Certa:",horaVoice);
    // A vinheta e CADASTRADA NO PROGRAMA EXISTENTE, nao em uma segunda tela.
    auto* punctualityGroup=new QGroupBox("CONTROLE DE PONTUALIDADE / ABERTURA",formPanel);
    auto* punctualityLayout=new QFormLayout(punctualityGroup);
    auto* monitor=new QCheckBox("Acompanhar o início deste programa na Playlist",punctualityGroup);
    monitor->setChecked(true);
    punctualityLayout->addRow("Pontualidade:",monitor);
    auto* tolerance=spin(0,120,2," min");
    punctualityLayout->addRow("Tolerância de horário:",tolerance);
    auto* openingRow=new QHBoxLayout;
    auto* opening=new QLineEdit(punctualityGroup);
    opening->setPlaceholderText("Vinheta / áudio que IDENTIFICA o começo do programa");
    opening->setToolTip("O Catarina encontra este mesmo arquivo na GRADE de cada dia. "
       "A escolha é individual por programa e não modifica o arquivo MP3.");
    auto* openingPick=new QPushButton("SELECIONAR ÁUDIO",punctualityGroup);
    openingRow->addWidget(opening,1);openingRow->addWidget(openingPick);
    punctualityLayout->addRow("Áudio de abertura:",openingRow);
    auto* openingHelp=new QLabel("Exemplo: a vinheta de abertura do Chega Mais. "
        "A previsão considera a entrada DESSE áudio, mesmo após programas gravados. "
        "Se a mesma vinheta aparecer 2 vezes no mesmo dia, escolha a ocorrência correta "
        "no painel de Pontualidade (Marco deste dia). Sem vinheta configurada, "
        "usa o primeiro item do bloco musical no horário cadastrado.",punctualityGroup);
    openingHelp->setWordWrap(true);openingHelp->setStyleSheet("color:#aed9e8;");
    punctualityLayout->addRow(openingHelp);
    QObject::connect(openingPick,&QPushButton::clicked,&dialog,[&]{
        const QString file=QFileDialog::getOpenFileName(&dialog,
          "Escolher a vinheta de abertura do programa",opening->text(),
          "Áudio (*.mp3 *.wav *.flac *.ogg *.m4a *.aac *.wma);;Todos os arquivos (*)");
        if(!file.isEmpty())opening->setText(QDir::cleanPath(file));
    });
    form->addRow(punctualityGroup);
    auto* active=new QCheckBox("Programa habilitado",formPanel);active->setChecked(true);
    form->addRow("Situacao:",active);
    vertical->addLayout(form);vertical->addStretch();scroll->setWidget(formPanel);
    body->addWidget(scroll,3);root->addLayout(body,1);
    auto* note=new QLabel("A VINHETA DE ABERTURA e a tolerância ficam cadastradas neste próprio programa. "
        "A opção de marco específico no painel de Pontualidade serve somente como EXCEÇÃO para um dia. "
        "Locuções/TTS mantêm identidade por horário; faixas sobrepostas são recusadas ao salvar.",&dialog);
    note->setWordWrap(true);root->addWidget(note);
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel,&dialog);
    buttons->button(QDialogButtonBox::Save)->setText("SALVAR PROGRAMACAO");
    buttons->button(QDialogButtonBox::Cancel)->setText("CANCELAR");root->addWidget(buttons);
    auto shown=-1;
    auto collect=[&](Program& p){
        p.name=name->text().trimmed().toStdString();
        p.code=code->text().trimmed().toUpper().toStdString();
        p.startMinute=start->time().hour()*60+start->time().minute();
        p.endMinute=end->time().hour()*60+end->time().minute();
        p.daysMask=0;
        for(unsigned i=0;i<dayChecks.size();++i)if(dayChecks[i]->isChecked())p.daysMask|=1u<<i;
        p.bgFolder=bgFolder->text().trimmed().toStdString();
        p.bgDb=vol->value();p.ducking=duck->isChecked();p.duckDb=reduction->value();
        p.pauseMs=pause->value();p.attackMs=attack->value();p.releaseMs=release->value();
        p.introMs=intro->value();p.outroMs=outro->value();
        p.horaVoiceCode=horaVoice->text().trimmed().toStdString();
        p.monitorPunctuality=monitor->isChecked();
        p.punctualityToleranceMinutes=tolerance->value();
        p.openingAudioPath=opening->text().trimmed().toStdString();
        p.enabled=active->isChecked();
    };
    auto display=[&](const Program& p){
        name->setText(QString::fromStdString(p.name));code->setText(QString::fromStdString(p.code));
        start->setTime(QTime(p.startMinute/60,p.startMinute%60));
        end->setTime(QTime(p.endMinute/60,p.endMinute%60));
        for(unsigned i=0;i<dayChecks.size();++i)dayChecks[i]->setChecked((p.daysMask&(1u<<i))!=0);
        bgFolder->setText(QString::fromStdString(p.bgFolder));vol->setValue(p.bgDb);
        duck->setChecked(p.ducking);reduction->setValue(p.duckDb);
        pause->setValue(p.pauseMs);attack->setValue(p.attackMs);release->setValue(p.releaseMs);
        intro->setValue(p.introMs);outro->setValue(p.outroMs);
        horaVoice->setText(QString::fromStdString(p.horaVoiceCode));active->setChecked(p.enabled);
        monitor->setChecked(p.monitorPunctuality);
        tolerance->setValue(p.punctualityToleranceMinutes);
        opening->setText(QString::fromStdString(p.openingAudioPath));
    };
    auto flush=[&]{if(shown>=0 && shown<int(programs.size()))collect(programs[shown]);};
    auto refresh=[&]{
        list->blockSignals(true);list->clear();
        for(const auto& p:programs){
            auto* item=new QListWidgetItem(QString::fromStdString(p.name)+"  ["+QString::fromStdString(p.code)+"]",list);
            item->setToolTip(QString("%1 - %2").arg(QTime(p.startMinute/60,p.startMinute%60).toString("HH:mm"),
                                                     QTime(p.endMinute/60,p.endMinute%60).toString("HH:mm")));
        }
        list->blockSignals(false);
    };
    QObject::connect(list,&QListWidget::currentRowChanged,&dialog,[&](int row){
        flush();shown=row;
        if(row>=0 && row<int(programs.size()))display(programs[row]);
    });
    QObject::connect(add,&QPushButton::clicked,&dialog,[&]{
        flush();Program p;
        p.name="Novo programa";p.code="NOVO";
        if(!programs.empty())p.startMinute=0,p.endMinute=60;
        else p.startMinute=300,p.endMinute=480;
        programs.push_back(p);refresh();list->setCurrentRow(int(programs.size())-1);
        name->setFocus();name->selectAll();
    });
    QObject::connect(del,&QPushButton::clicked,&dialog,[&]{
        const int row=list->currentRow();if(row<0||row>=int(programs.size()))return;
        if(QMessageBox::question(&dialog,"Excluir programa","Excluir somente este cadastro de programa? "
                "A GRADE e os MP3 nao serao apagados.")!=QMessageBox::Yes)return;
        shown=-1;programs.erase(programs.begin()+row);refresh();
        if(!programs.empty())list->setCurrentRow(std::min(row,int(programs.size())-1));
        else display(Program{});
    });
    QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    QObject::connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{
        flush();
        for(std::size_t i=0;i<programs.size();++i){
            const auto& p=programs[i];
            if(p.name.empty()||p.code.empty()||p.daysMask==0||p.startMinute==p.endMinute){
                QMessageBox::warning(&dialog,"Cadastro incompleto","Informe nome, codigo, dias e horarios diferentes para cada programa.");return;
            }
            const auto valid=std::all_of(p.code.begin(),p.code.end(),[](unsigned char c){return std::isalnum(c)||c=='_';});
            if(!valid){QMessageBox::warning(&dialog,"Codigo invalido","Use apenas letras, numeros e _ no codigo do programa.");return;}
            for(std::size_t j=0;j<i;++j){
                if(p.code==programs[j].code){QMessageBox::warning(&dialog,"Codigo repetido","Cada programa precisa de um codigo proprio.");return;}
                if(catarina::radio::overlapsWeekly(p,programs[j])){
                    QMessageBox::warning(&dialog,"Horarios sobrepostos",
                        QString::fromStdString(programs[j].name)+" e "+QString::fromStdString(p.name)+
                        " ocupam pelo menos um mesmo dia/horario. Ajuste a programacao.");return;
                }
            }
        }
        // Caminho persistente, utilizado na previsao pelos dias/horarios.
        // Nao exigir existencia no momento: a unidade pode ser reconectada
        // depois; um arquivo ausente aparece como "abertura não encontrada".
        QJsonArray arr;for(const auto& p:programs)arr.append(toObject(p));
        QSettings settings;
        settings.setValue("radio_programas/lista_json",QJsonDocument(arr).toJson(QJsonDocument::Compact));
        settings.setValue("radio_programas/locucoes_automaticas",folder->text().trimmed());
        settings.sync();
        if(settings.status()!=QSettings::NoError){
            QMessageBox::warning(&dialog,"Nao foi possivel salvar","Verifique permissao de escrita nas configuracoes.");return;
        }
        dialog.accept();
    });
    refresh();if(!programs.empty())list->setCurrentRow(0);
    dialog.exec();
}
