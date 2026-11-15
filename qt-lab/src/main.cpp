#include <QApplication>
#include <QAudioDevice>
#include <QAudioOutput>
#include <QComboBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QMainWindow>
#include <QMediaDevices>
#include <QMediaPlayer>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QSlider>
#include <QSplitter>
#include <QTableWidget>
#include <QTimer>
#include <QUrl>
#include <QVariantAnimation>
#include <QVBoxLayout>
#include <algorithm>

class CatarinaLab : public QMainWindow {
    QMediaPlayer* ar = new QMediaPlayer(this);
    QMediaPlayer* pre = new QMediaPlayer(this);
    QMediaPlayer* buttons = new QMediaPlayer(this);
    QAudioOutput* arOutput = new QAudioOutput(this);
    QAudioOutput* preOutput = new QAudioOutput(this);
    QAudioOutput* buttonsOutput = new QAudioOutput(this);
    QMediaDevices* media = new QMediaDevices(this);
    QTableWidget* table = new QTableWidget(this);
    QLabel* now = new QLabel("NO AR: aguardando", this);
    QLabel* nextLabel = new QLabel("PRÓXIMO: —", this);
    QLabel* status = new QLabel("Laboratório: não conectar à transmissão ao vivo", this);
    QComboBox* arDevice = new QComboBox(this);
    QComboBox* preDevice = new QComboBox(this);
    QComboBox* buttonsDevice = new QComboBox(this);
    QSlider* arVolume = new QSlider(Qt::Horizontal, this);
    QSlider* preVolume = new QSlider(Qt::Horizontal, this);
    QSlider* buttonsVolume = new QSlider(Qt::Horizontal, this);
    QPushButton* pauseButton = new QPushButton("PAUSAR", this);
    QStringList paths;
    QStringList quickPaths;
    QVector<QPushButton*> quick;
    QVariantAnimation* fade = new QVariantAnimation(this);
    int current = -1;
    bool fading = false;
    bool scheduledPause = false;

    void persist() {
        QSettings s;
        s.setValue("grade/arquivos", paths);
        s.setValue("disparos/arquivos", quickPaths);
        s.setValue("volumes/ar", arVolume->value());
        s.setValue("volumes/pre", preVolume->value());
        s.setValue("volumes/botoes", buttonsVolume->value());
    }
    QString labelFor(const QString& path) const {
        if (path == "<PAUSA>") return "PAUSA PROGRAMADA";
        if (path.startsWith("<BLOCO>")) return path.mid(7);
        return QFileInfo(path).fileName();
    }
    void redraw() {
        table->setRowCount(paths.size());
        for (int i=0; i<paths.size(); ++i) {
            auto* index = new QTableWidgetItem(QString::number(i+1));
            auto* title = new QTableWidgetItem(labelFor(paths[i]));
            auto* situation = new QTableWidgetItem(
                i == current ? (scheduledPause ? "PAUSA" : "NO AR") :
                paths[i] == "<PAUSA>" ? "PAUSA" :
                paths[i].startsWith("<BLOCO>") ? "BLOCO" :
                QFileInfo::exists(paths[i]) ? "PRÓXIMO" : "ITEM NÃO ENCONTRADO");
            for (auto* cell : {index,title,situation}) {
                cell->setFlags(cell->flags() & ~Qt::ItemIsEditable);
                if (i==current) cell->setBackground(QColor("#694715"));
            }
            table->setItem(i,0,index);
            table->setItem(i,1,title);
            table->setItem(i,2,situation);
        }
        if (current>=0 && current<paths.size()) table->selectRow(current);
        now->setText(current>=0 && current<paths.size() ?
                     "NO AR: " + labelFor(paths[current]) : "NO AR: aguardando");
        const int next=current+1;
        nextLabel->setText(next>=0 && next<paths.size()
             ? "PRÓXIMO: " + labelFor(paths[next]) : "PRÓXIMO: —");
    }
    void playFrom(int index) {
        fading=false;
        fade->stop();
        arOutput->setVolume(arVolume->value()/100.0);
        ar->stop();
        scheduledPause=false;
        pauseButton->setText("PAUSAR");
        for (int i=index; i<paths.size(); ++i) {
            current=i;
            const auto path=paths[i];
            if (path.startsWith("<BLOCO>")) continue;
            if (path=="<PAUSA>") {
                scheduledPause=true;
                status->setText("PAUSA PROGRAMADA: pressione PRÓXIMO para continuar");
                redraw();
                return;
            }
            if (!QFileInfo(path).isFile()) {
                status->setText("ITEM NÃO ENCONTRADO: "+labelFor(path)+" — ignorado");
                continue;
            }
            ar->setSource(QUrl::fromLocalFile(path));
            ar->play();
            status->setText("Executando áudio pelo canal AR de teste");
            redraw();
            return;
        }
        current=-1;
        status->setText("FIM DA GRADE — sem reinício automático");
        redraw();
    }
    void advance(bool fadeOut) {
        if (current<0 || fading) return;
        if (fadeOut && ar->playbackState()==QMediaPlayer::PlayingState) {
            fading=true;
            fade->setStartValue(arOutput->volume());
            fade->setEndValue(0.0);
            fade->setDuration(900);
            fade->start();
        } else playFrom(current+1);
    }
    void addAudio() {
        const auto files=QFileDialog::getOpenFileNames(this,"Adicionar áudios",{},
                            "Áudio (*.mp3 *.wav *.flac *.ogg *.aac *.m4a);;Todos (*)");
        if (files.isEmpty()) return;
        int pos=table->currentRow();
        if (pos<0) pos=paths.size();
        else if (current>=0 && pos<=current) {
            status->setText("Inserção anterior ao item em execução não permitida");
            return;
        }
        for (const auto& file:files) paths.insert(pos++,file);
        persist(); redraw();
    }
    void removeSelected() {
        const int row=table->currentRow();
        if(row<0 || row>=paths.size()) return;
        if (current>=0 && row<=current) {
            status->setText("Histórico e áudio no ar protegidos");
            return;
        }
        paths.removeAt(row);
        persist(); redraw();
    }
    void insertPause() {
        int row=table->currentRow();
        if(row<0) row=paths.size();
        if(current>=0 && row<=current) {
            status->setText("Pausa deve ficar após o áudio no ar");
            return;
        }
        paths.insert(row,"<PAUSA>");
        persist(); redraw();
    }
    void refreshDevices() {
        auto update=[this](QComboBox* combo,QAudioOutput* output) {
            const QByteArray old=combo->currentData().toByteArray();
            QSignalBlocker guard(combo);
            combo->clear();
            const auto outputs=media->audioOutputs();
            for (const auto& d:outputs) combo->addItem(d.description(),d.id());
            int idx=combo->findData(old);
            if(idx<0) idx=combo->findData(output->device().id());
            if(idx<0 && !outputs.isEmpty()) idx=0;
            combo->setCurrentIndex(idx);
            if(idx>=0) output->setDevice(outputs[idx]);
        };
        update(arDevice,arOutput);
        update(preDevice,preOutput);
        update(buttonsDevice,buttonsOutput);
    }
    void wireDevice(QComboBox* combo,QAudioOutput* output) {
        connect(combo,&QComboBox::currentIndexChanged,this,[this,combo,output](int){
            for(const auto& d:media->audioOutputs())
                if(d.id()==combo->currentData().toByteArray()) {
                    output->setDevice(d);
                    return;
                }
        });
    }
    void channel(QGridLayout* grid,int row,const QString& name,QSlider* volume,
                 QComboBox* selector,QAudioOutput* output,int preset) {
        auto* text=new QLabel(name,this);
        volume->setRange(0,100); volume->setValue(preset);
        selector->setMinimumWidth(200);
        auto* mute=new QPushButton("MUTE",this);
        mute->setCheckable(true);
        connect(mute,&QPushButton::toggled,output,&QAudioOutput::setMuted);
        connect(volume,&QSlider::valueChanged,this,[this,output,volume]{
            if(output!=arOutput || !fading) output->setVolume(volume->value()/100.0);
            persist();
        });
        output->setVolume(preset/100.0);
        wireDevice(selector,output);
        grid->addWidget(text,row,0);
        grid->addWidget(volume,row,1);
        grid->addWidget(selector,row,2);
        grid->addWidget(mute,row,3);
    }
    QWidget* buildQuick() {
        auto* panel=new QGroupBox("DISPAROS",this);
        auto* grid=new QGridLayout(panel);
        for(int i=0;i<6;++i) {
            auto* b=new QPushButton(QString("BOTÃO %1\nAtribuir arquivo").arg(i+1),panel);
            b->setMinimumHeight(75);
            b->setContextMenuPolicy(Qt::CustomContextMenu);
            connect(b,&QPushButton::clicked,this,[this,i]{
                if(quickPaths[i].isEmpty()) {
                    const auto file=QFileDialog::getOpenFileName(this,"Áudio do botão");
                    if(file.isEmpty()) return;
                    quickPaths[i]=file; persist(); redrawQuick();
                } else if(QFileInfo::exists(quickPaths[i])) {
                    buttons->setSource(QUrl::fromLocalFile(quickPaths[i]));
                    buttons->play();
                } else status->setText("Arquivo do botão não encontrado");
            });
            connect(b,&QPushButton::customContextMenuRequested,this,[this,i]{
                const auto file=QFileDialog::getOpenFileName(this,"Trocar arquivo do botão");
                if(file.isEmpty()) return;
                quickPaths[i]=file; persist(); redrawQuick();
            });
            quick.push_back(b);
            grid->addWidget(b,i/2,i%2);
        }
        auto* stop=new QPushButton("PARAR DISPAROS",panel);
        connect(stop,&QPushButton::clicked,buttons,&QMediaPlayer::stop);
        grid->addWidget(stop,3,0,1,2);
        return panel;
    }
    void redrawQuick(){
        for(int i=0;i<quick.size();++i)
            quick[i]->setText(QString("BOTÃO %1\n%2").arg(i+1).arg(
                quickPaths[i].isEmpty()?"Atribuir arquivo":labelFor(quickPaths[i])));
    }
public:
    CatarinaLab() {
        setWindowTitle("Catarina Automação FM | Qt 6 — Laboratório V0.3");
        resize(1400,850);
        setMinimumSize(900,620);
        setStyleSheet(R"(
            QWidget {background:#151d28;color:#e2ebf3;font:10pt 'Segoe UI';}
            QGroupBox {border:1px solid #46556a;border-radius:7px;margin-top:12px;padding:10px;}
            QGroupBox::title {subcontrol-origin:margin;left:12px;color:#94c6ed;}
            QPushButton {background:#2b3c50;border:1px solid #526379;border-radius:5px;padding:9px;}
            QPushButton:hover {background:#365473;}
            QTableWidget {background:#1c2938;alternate-background-color:#233346;gridline-color:#4c5b6a;}
            QHeaderView::section {background:#2a3b50;padding:7px;}
            QComboBox {background:#2a3b50;padding:6px;}
            QLabel#ar {color:#ffbe55;font-size:17px;font-weight:bold;}
            QLabel#next {color:#6fe1a4;font-size:13px;}
        )");
        QSettings s;
        paths=s.value("grade/arquivos").toStringList();
        quickPaths=s.value("disparos/arquivos").toStringList();
        while(quickPaths.size()<6) quickPaths.append(QString());
        ar->setAudioOutput(arOutput);
        pre->setAudioOutput(preOutput);
        buttons->setAudioOutput(buttonsOutput);
        fade->setDuration(900);
        connect(fade,&QVariantAnimation::valueChanged,this,[this](const QVariant& val){
            if(fading) arOutput->setVolume(val.toDouble());
        });
        connect(fade,&QVariantAnimation::finished,this,[this]{if(fading) playFrom(current+1);});
        connect(ar,&QMediaPlayer::mediaStatusChanged,this,[this](QMediaPlayer::MediaStatus state){
            if(state==QMediaPlayer::EndOfMedia && !fading && !scheduledPause && current>=0)
                playFrom(current+1);
        });
        connect(ar,&QMediaPlayer::errorOccurred,this,[this](QMediaPlayer::Error error,const QString& msg){
            if(error!=QMediaPlayer::NoError && current>=0) {
                status->setText("Falha na reprodução: "+msg);
                playFrom(current+1);
            }
        });

        auto* root=new QWidget(this);
        auto* vertical=new QVBoxLayout(root);
        auto* brand=new QLabel("CATARINA FM 87.9  |  AUTOMAÇÃO EM C++ / Qt 6",root);
        brand->setStyleSheet("font-size:21px;font-weight:700;padding:8px;");
        vertical->addWidget(brand);
        now->setObjectName("ar"); nextLabel->setObjectName("next");
        vertical->addWidget(now); vertical->addWidget(nextLabel);
        auto* toolbar=new QHBoxLayout;
        auto command=[this,toolbar](const QString& title, auto callback) {
            auto* b=new QPushButton(title,this);
            toolbar->addWidget(b);
            connect(b,&QPushButton::clicked,this,callback);
        };
        command("+ ÁUDIOS",[this]{addAudio();});
        command("+ PAUSA",[this]{insertPause();});
        command("EXCLUIR",[this]{removeSelected();});
        command("INICIAR",[this]{
            if(current>=0) {status->setText("AR em execução; use PAUSAR ou PRÓXIMO");return;}
            playFrom(table->currentRow()>=0?table->currentRow():0);
        });
        toolbar->addWidget(pauseButton);
        connect(pauseButton,&QPushButton::clicked,this,[this]{
            if(scheduledPause) {advance(false);return;}
            if(ar->playbackState()==QMediaPlayer::PlayingState) {ar->pause();pauseButton->setText("CONTINUAR");}
            else if(ar->playbackState()==QMediaPlayer::PausedState) {ar->play();pauseButton->setText("PAUSAR");}
        });
        command("PRÓXIMO (FADE)",[this]{advance(true);});
        command("STOP",[this]{
            fading=false;fade->stop();ar->stop();current=-1;scheduledPause=false;
            arOutput->setVolume(arVolume->value()/100.0);pauseButton->setText("PAUSAR");
            status->setText("AR parado pelo operador");redraw();
        });
        vertical->addLayout(toolbar);
        auto* split=new QSplitter(Qt::Horizontal,root);
        auto* grade=new QGroupBox("PLAYLIST OPERACIONAL — TESTE",split);
        auto* gradeLayout=new QVBoxLayout(grade);
        table->setColumnCount(3);
        table->setHorizontalHeaderLabels({"#","ÁUDIO / PAUSA","ESTADO"});
        table->horizontalHeader()->setSectionResizeMode(0,QHeaderView::ResizeToContents);
        table->horizontalHeader()->setSectionResizeMode(1,QHeaderView::Stretch);
        table->horizontalHeader()->setSectionResizeMode(2,QHeaderView::ResizeToContents);
        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        table->setSelectionMode(QAbstractItemView::SingleSelection);
        table->setAlternatingRowColors(true);
        connect(table,&QTableWidget::cellDoubleClicked,this,[this](int row,int){
            if(row<0 || row>=paths.size() || !QFileInfo(paths[row]).isFile())return;
            pre->setSource(QUrl::fromLocalFile(paths[row]));
            pre->play();status->setText("PRÉ-ESCUTA: "+labelFor(paths[row]));
        });
        gradeLayout->addWidget(table);
        split->addWidget(grade);
        split->addWidget(buildQuick());
        split->setStretchFactor(0,4); split->setStretchFactor(1,1);
        vertical->addWidget(split,1);
        auto* outputs=new QGroupBox("MIXER / SAÍDAS INDEPENDENTES",root);
        auto* grid=new QGridLayout(outputs);
        channel(grid,0,"AR",arVolume,arDevice,arOutput,s.value("volumes/ar",80).toInt());
        channel(grid,1,"PRÉ-ESCUTA",preVolume,preDevice,preOutput,s.value("volumes/pre",80).toInt());
        channel(grid,2,"BOTÕES",buttonsVolume,buttonsDevice,buttonsOutput,s.value("volumes/botoes",80).toInt());
        vertical->addWidget(outputs);
        vertical->addWidget(status);
        setCentralWidget(root);
        connect(media,&QMediaDevices::audioOutputsChanged,this,[this]{refreshDevices();});
        refreshDevices();
        redrawQuick(); redraw();
    }
};
int main(int argc,char** argv){
    QApplication app(argc,argv);
    QCoreApplication::setOrganizationName("Radio Catarina FM");
    QCoreApplication::setApplicationName("CatarinaQtLab");
    CatarinaLab window;
    window.show();
    return app.exec();
}
