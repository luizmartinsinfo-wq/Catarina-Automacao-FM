#include "punctuality_panel.hpp"
#include "programacaodialog.hpp"
#include <QDateTime>
#include <QHeaderView>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QInputDialog>
#include <QDialogButtonBox>
#include <QSettings>
#include <QTime>
#include <QBrush>
#include <QFileInfo>
#include <QFontMetrics>
#include <QMessageBox>
#include <QDir>
#include <algorithm>
#include <cmath>
#include <cstdlib>

using catarina::punctuality::PunctualityState;
using catarina::punctuality::QtBridge;
PunctualityPanel::PunctualityPanel(QWidget* parent):QWidget(parent){
    setMinimumWidth(132);
    setSizePolicy(QSizePolicy::Fixed,QSizePolicy::Fixed);
    auto* box=new QVBoxLayout(this);box->setContentsMargins(0,0,0,0);box->setSpacing(0);
    button_=new QPushButton(this);
    button_->setCursor(Qt::PointingHandCursor);
    button_->setFixedHeight(90);
    button_->setStyleSheet("QPushButton{background:#1a344a;color:#f3fbff;border:1px solid #5382a4;"
         "border-radius:9px;text-align:center;padding:2px;}"
         "QPushButton:hover{background:#254d67;border-color:#8eb9da;}");
    button_->setToolTip("Abrir previsao de pontualidade (12 a 72 horas)");
    auto* inner=new QVBoxLayout(button_);inner->setContentsMargins(5,5,5,4);inner->setSpacing(2);
    title_=new QLabel("PONTUALIDADE",button_);
    title_->setAlignment(Qt::AlignCenter);
    title_->setStyleSheet("color:#a9d7e9;font-size:9px;font-weight:800;background:transparent;");
    status_=new QLabel("—",button_);
    status_->setAlignment(Qt::AlignCenter);
    status_->setStyleSheet("color:#f4fcff;font-size:20px;font-weight:900;background:transparent;");
    footnote_=new QLabel("SEM PROGRAMAS",button_);
    footnote_->setAlignment(Qt::AlignCenter);
    footnote_->setStyleSheet("color:#acc6d7;font-size:9px;font-weight:700;background:transparent;");
    inner->addWidget(title_);
    inner->addWidget(status_,1);
    inner->addWidget(footnote_);
    box->addWidget(button_);
    connect(button_,&QPushButton::clicked,this,[this]{openDetails();});
    refreshLabels();
}
void PunctualityPanel::setDashboard(const catarina::punctuality::Dashboard& dashboard){
    dashboard_=dashboard;
    refreshLabels();
    if(details_){
        // Atualização em tempo real, preservando a escolha do operador.
        if(!table_)return;
        table_->setRowCount(int(dashboard_.programs.size()));
        for(int index=0;index<int(dashboard_.programs.size());++index){
            const auto& r=dashboard_.programs[index];
            const QString date=QString::fromStdString(r.source.localDate);
            const auto time=QTime(0,0).addSecs(r.source.startMinute*60).toString("HH:mm");
            QString markerSource;
            if(r.anchor==catarina::punctuality::AnchorKind::ExactMusicalBlock)
                markerSource="AUTOMÁTICO";
            else if(r.anchor==catarina::punctuality::AnchorKind::Explicit)
                markerSource="MANUAL DO DIA";
            else if(r.anchor==catarina::punctuality::AnchorKind::OpeningAudio)
                markerSource="ÁUDIO DE ABERTURA";
            else markerSource="DEFINIR MARCO";
            QString markerAudio=QString::fromStdString(r.anchorItemId);
            for(const auto& m:markers_)if(m.id==markerAudio){
                markerAudio=m.title;break;
            }
            const QStringList cells={QString::fromStdString(r.source.programName),date,time,
                r.predictedUnixMs?formatTime(*r.predictedUnixMs):"—",
                formatDeviation(r.deviationMs),describeStatus(r),markerSource};
            for(int c=0;c<cells.size();++c){
                auto* item=new QTableWidgetItem(cells[c]);
                if(c>=4 && r.state==PunctualityState::Late)item->setForeground(QColor("#e99272"));
                if(c>=4 && r.state==PunctualityState::Ahead)item->setForeground(QColor("#70d9b4"));
                item->setToolTip((c==6?"Marco: "+markerAudio+"\n":"")+
                    QString::fromStdString(r.warning));
                table_->setItem(index,c,item);
            }
        }
    }
}
void PunctualityPanel::setRegisteredPrograms(
    const std::vector<catarina::punctuality::ProgramSchedule>& programs){
    registeredPrograms_=programs;
}
void PunctualityPanel::setTimelineMarkers(const catarina::Timeline& timeline){
    const auto content=timeline.contentToken();
    if(markersContent_==content)return;
    markers_.clear();
    for(const auto& block:timeline.blocks()){
        for(const auto& item:block.items){
            if(item.id.empty())continue;
            markers_.push_back({QString::fromStdString(item.id),
                 QString::fromStdString(item.title),QString::fromStdString(block.date),
                 block.minuteOfDay,block.type==catarina::BlockType::Musical,
                 QString::fromStdString(item.path)});
        }
    }
    markersContent_=content;
}
QString PunctualityPanel::formatTime(std::int64_t unixMs){
    return QDateTime::fromMSecsSinceEpoch(unixMs).toString("dd/MM HH:mm:ss");
}
QString PunctualityPanel::formatDeviation(std::optional<std::int64_t> ms){
    if(!ms)return "—";
    const qint64 sec=qRound64(double(*ms)/1000.);
    const QString sign=sec>0?"+":sec<0?"−":"";
    return sign+QString::number(std::abs(sec)/60)+"m "+QString::number(std::abs(sec)%60)+"s";
}
QString PunctualityPanel::describeStatus(const catarina::punctuality::ProgramRow& r){
    switch(r.state){
        case PunctualityState::OnTime:return "NO HORÁRIO";
        case PunctualityState::Ahead:return "ADIANTADO";
        case PunctualityState::Late:return "ATRASADO";
        case PunctualityState::Approximate:return "≈ ESTIMATIVA";
        case PunctualityState::Conditional:return "CONDICIONAL — PAUSA/TRILHA";
        case PunctualityState::MissingMarker:return "MARCO DE INÍCIO AUSENTE";
        case PunctualityState::OutOfHorizon:return "NÃO CARREGADO / ALÉM DO HORIZONTE";
    }
    return "SEM PREVISÃO";
}
void PunctualityPanel::setCompact(bool compact){
    if(compact_==compact)return;
    compact_=compact;
    setMinimumWidth(compact?36:132);
    refreshLabels();
}
void PunctualityPanel::refreshLabels(){
    QString primary="—";
    QString foot="SEM PROGRAMAS";
    QString tip="Clique para acompanhar os programas cadastrados e seus horarios de entrada.";
    QColor signal("#f4fcff");
    if(dashboard_.nextProgram && *dashboard_.nextProgram<dashboard_.programs.size()){
        const auto& r=dashboard_.programs[*dashboard_.nextProgram];
        const QString name=QString::fromStdString(r.source.programName);
        const QString scheduled=QTime(0,0).addSecs(r.source.startMinute*60).toString("HH:mm");
        const QString date=QDate::fromString(QString::fromStdString(r.source.localDate),"yyyy-MM-dd")
                    .toString("dd/MM");
        primary=r.predictedUnixMs?QDateTime::fromMSecsSinceEpoch(*r.predictedUnixMs).toString("HH:mm"):"—";
        foot=name;
        if(r.state==PunctualityState::Late)signal=QColor("#ff9a78");
        else if(r.state==PunctualityState::Ahead || r.state==PunctualityState::OnTime)signal=QColor("#76e0b1");
        else signal=QColor("#ffd18a");
        tip=name+" | Programado: "+date+" "+scheduled+"\n"+
            "Previsao: "+(r.predictedUnixMs?formatTime(*r.predictedUnixMs):QStringLiteral("Indisponivel"))+
            "\n"+describeStatus(r)+" "+formatDeviation(r.deviationMs);
        if(!r.warning.empty())tip+="\n"+QString::fromStdString(r.warning);
    }else if(!dashboard_.programs.empty()){
        primary="—";foot="SEM PRÓXIMO";
        tip="Nao ha inicio futuro conhecido no horizonte; abra os detalhes para verificar.";
    }
    if(!dashboard_.warning.empty())tip+="\n"+QString::fromStdString(dashboard_.warning);
    if(compact_){
        title_->hide();status_->hide();footnote_->hide();
        button_->setText(QStringLiteral("⏱"));
        button_->setStyleSheet("QPushButton{background:#1a344a;color:#f3fbff;border:1px solid #5382a4;"
            "border-radius:8px;font-size:18px;font-weight:800;padding:2px;}QPushButton:hover{background:#254d67;}");
    }else{
        title_->show();status_->show();footnote_->show();button_->setText({});
        button_->setStyleSheet("QPushButton{background:#1a344a;color:#f3fbff;border:1px solid #5382a4;"
            "border-radius:9px;padding:2px;}QPushButton:hover{background:#254d67;border-color:#8eb9da;}");
        status_->setText(primary);
        status_->setStyleSheet(QString("color:%1;font-size:20px;font-weight:900;background:transparent;")
                               .arg(signal.name()));
        footnote_->setText(QFontMetrics(footnote_->font()).elidedText(foot,Qt::ElideRight,116));
    }
    button_->setToolTip(tip+"\nClique para abrir a previsao de 12 a 72 horas.");
}
void PunctualityPanel::openDetails(){
    if(!details_){
        details_=new QDialog(this);
        details_->setWindowTitle("Catarina FM | Pontualidade de toda a programação");
        details_->resize(940,590);
        auto* root=new QVBoxLayout(details_);
        auto* controls=new QHBoxLayout;
        controls->addWidget(new QLabel("Prever até:",details_));
        horizon_=new QComboBox(details_);
        for(const int hours:{12,24,48,72})horizon_->addItem(QString::number(hours)+" horas",hours);
        const int horizon=QtBridge::readHorizon(QSettings());
        horizon_->setCurrentIndex(horizon_->findData(horizon));
        controls->addWidget(horizon_);controls->addStretch(1);
        auto* configure=new QPushButton("EDITAR PROGRAMAS / VINHETAS",details_);
        controls->addWidget(configure);
        auto* chooseAnchor=new QPushButton("Marco deste dia",details_);
        controls->addWidget(chooseAnchor);root->addLayout(controls);
        auto* note=new QLabel("A vinheta padrão, a tolerância e os programas monitorados ficam em "
           "AJUSTES → PROGRAMAÇÃO DA RÁDIO → CADASTRAR PROGRAMAS. "
           "O MARCO DESTE DIA é apenas para exceções, como abertura repetida. "
           "PAUSA, TRILHA em loop e TXT tornam a previsão CONDICIONAL.",details_);
        note->setWordWrap(true);root->addWidget(note);
        table_=new QTableWidget(details_);
        table_->setColumnCount(7);
        table_->setHorizontalHeaderLabels({"PROGRAMA","DATA","AGENDADO","PREVISÃO","DIFERENÇA","SITUAÇÃO","MARCO"});
        table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        table_->setSelectionBehavior(QAbstractItemView::SelectRows);
        table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
        root->addWidget(table_,1);
        auto* close=new QDialogButtonBox(QDialogButtonBox::Close,details_);
        connect(close,&QDialogButtonBox::rejected,details_,&QDialog::close);
        root->addWidget(close);
        connect(horizon_,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this](int idx){
            if(idx<0)return;
            const int h=horizon_->itemData(idx).toInt();
            QSettings s;QtBridge::writeHorizon(s,h);
            if(onHorizonChange)onHorizonChange(h);
        });
        connect(chooseAnchor,&QPushButton::clicked,this,[this]{
            const int selected=table_?table_->currentRow():-1;
            if(selected<0||selected>=int(dashboard_.programs.size()))return;
            const auto& program=dashboard_.programs[selected].source;
            struct Choice{QString title,id;};
            std::vector<Choice> choices;
            choices.push_back({"SEM EXCEÇÃO: usar a abertura padrão ou o primeiro item do bloco musical",{}});
            for(const auto& m:markers_){
                if(m.localDate!=QString::fromStdString(program.localDate)||!m.musical)continue;
                choices.push_back({QString("%1 %2  •  %3  [%4]")
                    .arg(m.localDate)
                    .arg(QTime(0,0).addSecs(m.minute*60).toString("HH:mm"))
                    .arg(m.title.left(65),m.id),m.id});
                if(choices.size()>3000)break;
            }
            QStringList labels;for(const auto& c:choices)labels<<c.title;
            bool ok=false;
            const QString selectedName=QInputDialog::getItem(details_,"Marco exato do programa",
                "Selecione a VINHETA ou PRIMEIRO AUDIO que identifica o INÍCIO do programa:\n"
                "Marcos antigos excluídos não são associados automaticamente.",labels,0,false,&ok);
            if(!ok)return;
            const int index=labels.indexOf(selectedName);
            if(index<0)return;
            QSettings settings;
            QtBridge::setExplicitMarker(settings,QString::fromStdString(program.programId),
                QString::fromStdString(program.localDate),choices[std::size_t(index)].id);
            if(onProgramSettingsChange)onProgramSettingsChange();
        });
        connect(configure,&QPushButton::clicked,this,[this]{
            showProgramacaoRadioDialog(details_);
            if(onProgramSettingsChange)onProgramSettingsChange();
        });
    }
    setDashboard(dashboard_);
    details_->show();details_->raise();details_->activateWindow();
}
