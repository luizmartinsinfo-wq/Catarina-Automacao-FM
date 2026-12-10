#include "quickboard.hpp"
#include "audio_processing.hpp"
#include "stamp_audio.hpp"
#include "studiovisual.hpp"
#include "iconbank.hpp"
#include "button_navigation.hpp"

#include <QAudioBuffer>
#include <QAudioDecoder>
#include <QDebug>
#include <QAudioFormat>
#include <QAudioOutput>
#include <QComboBox>
#include <QColorDialog>
#include <QContextMenuEvent>
#include <QFrame>
#include <QLinearGradient>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDrag>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontMetrics>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeySequenceEdit>
#include <QKeySequence>
#include <QShortcut>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMediaPlayer>
#include <QSizePolicy>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QLineF>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QTabBar>
#include <QTabWidget>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

namespace {
const QString kFilter=QStringLiteral("Áudios (*.mp3 *.wav *.flac *.ogg *.aac *.m4a *.wma *.opus *.aif *.aiff)");
QString droppedAudio(const QMimeData* mime){
    if(!mime||!mime->hasUrls())return {};
    for(const auto& url:mime->urls()){
        if(!url.isLocalFile())continue;
        const auto path=url.toLocalFile();
        const auto suffix=QFileInfo(path).suffix().toLower();
        static const QStringList accepted={"mp3","wav","flac","ogg","aac","m4a","wma","opus","aif","aiff"};
        if(accepted.contains(suffix)&&QFileInfo(path).isFile())return path;
    }
    return {};
}
QString stamp(qint64 ms){
    ms=std::max<qint64>(0,ms/1000);
    return QString("%1:%2").arg(ms/60,2,10,QChar('0')).arg(ms%60,2,10,QChar('0'));
}
QString actionLabel(const QString& action){
    if(action=="grade")return QStringLiteral("↪ GRADE");
    if(action=="down")return QStringLiteral("↓ ABAIXO");
    if(action=="up")return QStringLiteral("↑ ACIMA");
    if(action=="right")return QStringLiteral("→ DIREITA");
    if(action=="left")return QStringLiteral("← ESQUERDA");
    if(action=="loop")return QStringLiteral("↻ LOOP");
    return QStringLiteral("■ PARAR");
}
QStringList splitCardTitle(const QString& input,const QFontMetrics& fm,int width){
    const QString whole=input.simplified();
    if(whole.isEmpty())return {QStringLiteral("ÁUDIO SEM NOME")};
    if(fm.horizontalAdvance(whole)<=width)return {whole};
    int fit=1;
    while(fit<whole.size()&&fm.horizontalAdvance(whole.left(fit+1))<=width)++fit;
    // Dar prioridade a palavras completas, mas também quebrar nomes de arquivo
    // separados por underline ou hifen quando nao ha espacos.
    int split=-1;
    for(int i=1;i<=fit && i<whole.size();++i)
        if(whole.at(i-1).isSpace() || whole.at(i-1)=='_' || whole.at(i-1)=='-')split=i;
    if(split<fit/2)split=fit;
    const QString first=whole.left(split).trimmed();
    const QString rest=whole.mid(split).trimmed();
    return {first,fm.elidedText(rest,Qt::ElideRight,width)};
}
float peak(const QAudioBuffer& buffer,qsizetype frame,int channel){
    const auto fmt=buffer.format();
    const int channels=fmt.channelCount();
    if(channels<=0 || frame<0 || frame>=buffer.frameCount())return 0.f;
    const qsizetype offset=frame*channels+std::min(channel,channels-1);
    switch(fmt.sampleFormat()){
        case QAudioFormat::Int16:return std::abs(float(buffer.constData<qint16>()[offset])/32768.f);
        case QAudioFormat::Int32:return float(std::abs(double(buffer.constData<qint32>()[offset])/2147483648.));
        case QAudioFormat::Float:return std::abs(buffer.constData<float>()[offset]);
        default:return 0.f;
    }
}
}

class QuickCard final : public QPushButton {
public:
    QuickCard(QWidget* parent=nullptr):QPushButton(parent){
        applyVisual();
        setMinimumWidth(0);
        setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        setAcceptDrops(true);setCursor(Qt::PointingHandCursor);
        setToolTip("Clique: tocar/parar • Direito: editar • Arraste áudio: substituir");
    }
    void applyVisual(){const QSettings s;
        setFixedHeight(catarina::visual::number(s,"visual/botoneira_altura",122,25,200));
        fontPx=catarina::visual::number(s,"visual/botoneira_fonte",13,10,18);
        bold=s.value("visual/botoneira_negrito",true).toBool();
        waveTint=QColor(catarina::visual::color(s,"visual/botoneira_onda","#7de6f6"));waveTint.setAlpha(170);
        textOverride=QColor(s.value("visual/botoneira_texto").toString());update();}
    int fontPx=13;bool bold=true;QColor waveTint,textOverride;
    QString title,path,icon="music",action="stop";
    QColor color=QColor("#25465e");
    QVector<float> wave;
    QVector<QLineF> waveLines;
    QRect waveRect;
    void setWave(const QVector<float>& peaks){wave=peaks;waveLines.clear();}
    qint64 position=0,duration=0;
    bool playing=false, fileAvailable=true;
    int waveStatus=0; // 0: analisando, 1: onda real recebida, -1: indisponivel
    int output=1;
    QString shortcut,outputName;
    std::function<void(const QString&)> dropped;
    std::function<void(int)> moveTo;
    std::function<void(const QPoint&)> context;
    int tab=0,index=0;
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::TextAntialiasing);
        const QRect r=rect().adjusted(1,1,-1,-1);
        if(r.width()<20||r.height()<20)return;
        QPainterPath clipping;clipping.addRoundedRect(r,11,11);
        p.setClipPath(clipping);
        QLinearGradient backdrop(r.topLeft(),r.bottomRight());
        const QColor chosen=color; // A cor gravada de cada botao sempre prevalece.
        backdrop.setColorAt(0,chosen.lighter(115));
        backdrop.setColorAt(1,chosen.darker(150));
        p.fillRect(r,QBrush(backdrop));
        const double fraction=duration>0?std::clamp(double(position)/double(duration),0.,1.):0.;
        if(playing){
            // Avanco na superficie INTEIRA, inclusive por tras da onda, titulo e icone.
            QRectF fill(r.left(),r.top(),r.width()*fraction,r.height());
            p.fillRect(fill,QColor(36,210,225,82));
            if(fraction>0.001)
                p.fillRect(QRectF(fill.right()-2,r.top(),2,r.height()),QColor(166,249,255,195));
        }
        if(r.height()<76){
            const int side=std::min(24,r.height()-6);
            const QRect iconBox(r.left()+4,r.center().y()-side/2,side,side);
            catarina::icons::icon(icon).paint(&p,iconBox);
            QFont f=p.font();f.setBold(bold);f.setPixelSize(std::min(fontPx,r.height()-6));
            p.setFont(f);p.setPen(textOverride.isValid()?textOverride:QColor("#f6fcff"));
            const QRect nameBox(iconBox.right()+5,r.top(),std::max(1,r.right()-iconBox.right()-12),r.height());
            p.drawText(nameBox,Qt::AlignVCenter|Qt::AlignLeft,
                p.fontMetrics().elidedText(title,Qt::ElideRight,nameBox.width()));
            return;
        }
        // Forma de onda calculada a partir do PCM decodificado do arquivo.
        // Na ausencia de decoder suportado, NUNCA fabricar picos.
        if(!wave.isEmpty()){
            if(waveLines.isEmpty()||waveRect!=r){
            waveRect=r;waveLines.clear();
            const float loudest=*std::max_element(wave.cbegin(),wave.cend());
            const double gain=loudest>0.001f?std::min(9.,0.89/double(loudest)):1.;
            const qreal mid=r.top()+48+(r.height()-48-25)/2.;
            const qreal amplitude=std::max(5.,(r.height()-48-25)/2.-2);
            const int samples=std::max(1,(r.width()-12)/3);
            const double per=double(wave.size())/samples;
            waveLines.reserve(samples);
            for(int i=0;i<samples;++i){
                const int from=std::min(int(i*per),int(wave.size())-1);
                const int to=std::min(int((i+1)*per)+1,int(wave.size()));
                float level=0.f;
                for(int j=from;j<to;++j)level=std::max(level,wave[j]);
                const qreal height=std::max(1.5,std::min(double(level)*gain,1.)*amplitude);
                const qreal x=r.left()+6+i*3;
                waveLines.append(QLineF(x,mid-height,x,mid+height));
            }
            }
            p.setPen(QPen(waveTint,1.4,Qt::SolidLine,Qt::RoundCap));
            p.drawLines(waveLines.constData(),int(waveLines.size()));
        }else{
            QFont hintFont=p.font();hintFont.setPixelSize(10);p.setFont(hintFont);
            p.setPen(QColor(185,209,222,142));
            p.drawText(QRect(r.left()+8,r.top()+48,r.width()-16,std::max(10,r.height()-73)),Qt::AlignCenter,
                waveStatus<0?QStringLiteral("ONDA INDISPONÍVEL"):QStringLiteral("ANALISANDO ONDA..."));
        }
        // Cabecalho alto o suficiente para o nome quebrar em ate duas linhas,
        // sem a antiga faixa que truncava quase todos os nomes.
        // Sem faixa opaca: onda integralmente entre titulo e rodape.
        const bool narrow=r.width()<245;
        const int iconSize=narrow?31:37;
        const QRect iconBox(r.left()+9,r.top()+11,iconSize,iconSize);
        catarina::icons::icon(icon).paint(&p,iconBox);
        const int textLeft=iconBox.right()+8;
        const int playWidth=24;
        const int textWidth=std::max(18,r.right()-textLeft-playWidth-9);
        QFont font=p.font();font.setBold(bold);font.setPixelSize(narrow?std::max(10,fontPx-2):fontPx);
        p.setFont(font);p.setPen(textOverride.isValid()?textOverride:QColor("#f6fcff"));
        const QFontMetrics fm(font);
        const QStringList lines=splitCardTitle(title,fm,textWidth);
        const int firstLineY=r.top()+(lines.size()>1?10:20);
        for(int i=0;i<lines.size() && i<2;++i)
            p.drawText(QRect(textLeft,firstLineY+i*18,textWidth,18),Qt::AlignLeft|Qt::AlignVCenter,lines.at(i));
        p.setPen(playing?QColor("#87efff"):QColor("#ffdb94"));
        font.setPixelSize(16);p.setFont(font);
        p.drawText(QRect(r.right()-30,r.top()+17,21,24),Qt::AlignCenter,playing?QStringLiteral("■"):QStringLiteral("▶"));
        // Rodape sempre informa a SEQUENCIA programada, saida e duracao.
        const QRect foot(r.left(),r.bottom()-24,r.width(),25);
        font=p.font();font.setPixelSize(10);font.setBold(true);p.setFont(font);
        const QString destination=actionLabel(action);
        const QString timeText=duration>0?stamp(playing?position:duration):QStringLiteral("--:--");
        QFontMetrics footFm(font);
        const int rightSpace=footFm.horizontalAdvance(timeText)+12;
        const int routeSpace=std::min(r.width()/3,footFm.horizontalAdvance(outputName)+12);
        const int actionWidth=std::max(12,r.width()-rightSpace-routeSpace-20);
        const QString actionText=footFm.elidedText(destination,Qt::ElideRight,actionWidth);
        p.setPen(textOverride.isValid()?textOverride:(action=="loop"?QColor("#74e7ff"):QColor("#d8f0f6")));
        p.drawText(QRect(r.left()+8,foot.top()+1,actionWidth,20),Qt::AlignLeft|Qt::AlignVCenter,actionText);
        p.setPen(QColor("#ffdb9e"));
        p.drawText(QRect(r.right()-rightSpace,foot.top()+1,rightSpace-7,20),Qt::AlignRight|Qt::AlignVCenter,timeText);
        if(routeSpace>=20 && actionWidth>=20){
            p.setPen(QColor(184,237,249));
            p.drawText(QRect(r.right()-rightSpace-routeSpace-3,foot.top()+1,routeSpace,20),
                Qt::AlignCenter,footFm.elidedText(outputName,Qt::ElideRight,routeSpace-4));
        }
        if(!fileAvailable){
            p.fillRect(QRect(r.left()+4,r.top()+48,r.width()-8,23),QColor(146,37,46,235));
            p.setPen(QColor("#fff3db"));
            p.drawText(QRect(r.left()+7,r.top()+48,r.width()-14,23),
                       Qt::AlignCenter,QStringLiteral("ARQUIVO AUSENTE"));
        }
        p.setClipping(false);
        p.setPen(QPen(playing?QColor("#67e5fa"):QColor("#527e94"),1.4));
        p.setBrush(Qt::NoBrush);p.drawRoundedRect(r,11,11);
    }
    void contextMenuEvent(QContextMenuEvent* e)override{
        if(context)context(e->globalPos());
    }
    void dragEnterEvent(QDragEnterEvent* e)override{
        if(!droppedAudio(e->mimeData()).isEmpty() || e->mimeData()->hasFormat("application/x-catarina-quickcard"))
            e->acceptProposedAction();
    }
    void dropEvent(QDropEvent* e)override{
        const auto path=droppedAudio(e->mimeData());
        if(!path.isEmpty()&&dropped){dropped(path);e->acceptProposedAction();return;}
        if(e->mimeData()->hasFormat("application/x-catarina-quickcard")&&moveTo){
            const auto data=e->mimeData()->data("application/x-catarina-quickcard");
            const auto parts=QString::fromUtf8(data).split(':');
            if(parts.size()==2 && parts[0].toInt()==tab){moveTo(parts[1].toInt());e->acceptProposedAction();}
        }
    }
    void mousePressEvent(QMouseEvent* e)override{
        if(e->button()==Qt::LeftButton)pressPoint_=e->pos();
        QPushButton::mousePressEvent(e);
    }
    void mouseMoveEvent(QMouseEvent* e)override{
        if(!(e->buttons()&Qt::LeftButton)|| (e->pos()-pressPoint_).manhattanLength()<18)return;
        QDrag drag(this);auto* data=new QMimeData;
        data->setData("application/x-catarina-quickcard",QString("%1:%2").arg(tab).arg(index).toUtf8());
        drag.setMimeData(data);drag.exec(Qt::MoveAction);
    }
private:
    QPoint pressPoint_;
};

class QuickDropCanvas final : public QWidget {
public:
    explicit QuickDropCanvas(QWidget* parent=nullptr):QWidget(parent){
        setAcceptDrops(true);setMinimumHeight(210);
        setSizePolicy(QSizePolicy::Expanding,QSizePolicy::MinimumExpanding);
    }
    std::function<void(const QString&)> dropped;
protected:
    void dragEnterEvent(QDragEnterEvent* e)override{
        if(!droppedAudio(e->mimeData()).isEmpty())e->acceptProposedAction();
    }
    void dropEvent(QDropEvent* e)override{
        const auto path=droppedAudio(e->mimeData());
        if(!path.isEmpty()&&dropped){dropped(path);e->acceptProposedAction();}
    }
};

void QuickBoard::setEditAllowed(bool allowed){
    editAllowed_=allowed;
    for(auto* mode:playbackModes_)mode->setEnabled(allowed);
    for(auto* p:pages_){
        if(p->columnsBox)p->columnsBox->setEnabled(allowed);
        if(p->canvas)p->canvas->setAcceptDrops(allowed);
        for(auto* e:p->entries)if(e->card)e->card->setAcceptDrops(allowed);
    }
}

QuickBoard::QuickBoard(QWidget* parent):QWidget(parent){
    for(int route=0;route<catarina::audio_routes::count;++route)routeNames_[route]=catarina::audio_routes::name(route);
    auto* root=new QVBoxLayout(this);root->setContentsMargins(2,2,2,2);root->setSpacing(4);
    tabs_=new QTabWidget(this);tabs_->setDocumentMode(true);
    tabs_->setToolTip("Duplo clique no nome da aba para renomear");
    root->addWidget(tabs_,1);
    for(int i=0;i<3;++i)buildPage(i);
    connect(tabs_->tabBar(),&QTabBar::tabBarDoubleClicked,this,[this](int i){
        if(!editAllowed_||i<0||i>=pages_.size())return;
        bool ok=false;QString newName=QInputDialog::getText(this,"Renomear aba","Nome da aba:",
                QLineEdit::Normal,pages_[i]->name,&ok).trimmed();
        if(ok && !newName.isEmpty()){
            pages_[i]->name=newName.left(28);tabs_->setTabText(i,pages_[i]->name);savePage(i);
        }
    });
    animation_=new QTimer(this);animation_->setInterval(40);
    connect(animation_,&QTimer::timeout,this,[this]{
        if(!isVisible()||tabs_->currentIndex()<0||tabs_->currentIndex()>=pages_.size())return;
        auto* page=pages_[tabs_->currentIndex()];
        for(auto* e:page->entries){
            if(e->player->playbackState()!=QMediaPlayer::PlayingState||!e->card->isVisible())continue;
            e->card->position=e->player->position();e->card->duration=e->player->duration();
            e->card->update();
        }
    });
    connect(tabs_,&QTabWidget::currentChanged,this,[this](int){updateAnimationState();});
    decoder_=new QAudioDecoder(this);
    connect(decoder_,&QAudioDecoder::bufferReady,this,[this]{
        const QAudioBuffer b=decoder_->read();
        if(!b.isValid()||b.format().sampleRate()<=0||decodingPath_.isEmpty())return;
        const int rate=b.format().sampleRate();
        const auto stride=std::max<qsizetype>(1,rate/350);
        for(qsizetype f=0;f<b.frameCount();f+=stride){
            const qint64 ms=b.startTime()/1000+qint64(f)*1000/rate;
            const qint64 bin=ms/95;
            if(bin<0||bin>180000)continue;
            if(bin>=decodingPeaks_.size())decodingPeaks_.resize(int(bin+1));
            decodingPeaks_[int(bin)]=std::max(decodingPeaks_[int(bin)],
                std::max(peak(b,f,0),peak(b,f,1)));
        }
        // A onda aparece progressivamente, sem esperar decodificar o arquivo todo.
        if(++waveBufferCounter_%12==0 && !decodingPeaks_.isEmpty()){
            for(auto* page:pages_)for(auto* entry:page->entries){
                if(entry->path!=decodingPath_ || !entry->card)continue;
                entry->card->setWave(decodingPeaks_);
                entry->card->waveStatus=1;
                entry->card->update();
            }
        }
    });
    // Nao iniciar o proximo arquivo ainda dentro do sinal finished/error:
    // certos backends Qt/FFmpeg terminam de liberar o decoder so no event loop.
    const auto finishAnalysis=[this](bool backendError){
        if(decodingPath_.isEmpty())return; // erro tardio do arquivo anterior
        const QString path=decodingPath_;
        const auto peaks=decodingPeaks_;
        decodingPath_.clear();decodingPeaks_.clear();
        if(!wavePathInUse(path)){
            waveformAttempts_.remove(path);
        }else if(peaks.isEmpty() && waveformAttempts_.value(path,0)<2){
            // Uma tentativa extra, em vez de eternizar cache vazio.
            waitingWavePaths_.prepend(path);
        }else{
            // As ondas dos cartoes continuam validas mesmo se o cache expulsar uma entrada.
            waveformAttempts_.remove(path);
            waveformCache_.insert(path,new QVector<float>(peaks),std::max<qsizetype>(1,peaks.size()));
            applyWave(path);
        }
        if(backendError)qWarning() << "Catarina Botoneira: decodificacao sem onda" << path
                                  << decoder_->errorString();
        // Adia o inicio para garantir que o backend foi liberado por completo.
        QTimer::singleShot(100,this,[this]{startWaveDecode();});
    };
    connect(decoder_,&QAudioDecoder::finished,this,[finishAnalysis]{finishAnalysis(false);});
    connect(decoder_,static_cast<void(QAudioDecoder::*)(QAudioDecoder::Error)>(&QAudioDecoder::error),
        this,[finishAnalysis](QAudioDecoder::Error){finishAnalysis(true);});
    exclusive_=QSettings().value("botoneira_r21q/exclusivo",false).toBool();
    for(auto* mode:playbackModes_){mode->blockSignals(true);mode->setCurrentIndex(exclusive_?1:0);mode->blockSignals(false);}
    restore();
}
QuickBoard::~QuickBoard(){
    stopAll();
    for(auto* p:pages_){for(auto* e:p->entries)delete e;delete p;}
}

void QuickBoard::buildPage(int i){
    auto* page=new Page;
    page->name=QString("ABA %1").arg(i+1);
    pages_.push_back(page);
    auto* widget=new QWidget(this);
    auto* layout=new QVBoxLayout(widget);
    layout->setContentsMargins(3,3,3,3);
    layout->setSpacing(4);
    auto* scroll=new QScrollArea(widget);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setMinimumWidth(0);
    auto* body=new QuickDropCanvas(scroll);
    page->canvas=body;
    auto* grid=new QGridLayout(body);
    grid->setContentsMargins(3,3,3,3);
    grid->setHorizontalSpacing(5);
    grid->setVerticalSpacing(6);
    page->layout=grid;
    auto* hint=new QLabel("Arraste áudios para criar cartões nesta aba",body);
    hint->setAlignment(Qt::AlignCenter);
    hint->setWordWrap(true);
    hint->setStyleSheet("QLabel{color:#9db8c9;background:transparent;padding:14px;}");
    hint->setAttribute(Qt::WA_TransparentForMouseEvents);
    page->emptyHint=hint;
    grid->addWidget(hint,0,0,1,2);
    grid->setRowStretch(1,1);
    body->dropped=[this,i](const QString& file){attachFile(i,file);};
    scroll->setWidget(body);
    layout->addWidget(scroll,1);

    // Uma unica faixa compacta NO RODAPE, sem desperdiçar espaco sobre os audios.
    auto* footer=new QHBoxLayout;
    footer->setContentsMargins(0,2,0,0);
    footer->setSpacing(2);
    auto* add=new QPushButton("+ ÁUDIO",widget);
    add->setToolTip("Adicionar botão escolhendo áudio. Também aceita arrastar e soltar.");
    add->setMinimumWidth(0);add->setStyleSheet("QPushButton{padding:4px 1px;font-size:10px;}");
    add->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
    auto* rename=new QPushButton("✎",widget);
    rename->setFixedWidth(29);
    rename->setToolTip("Renomear esta aba (ou dê dois cliques no título da aba)");
    auto* cols=new QComboBox(widget);
    cols->addItem("1 COL.",1);
    cols->addItem("2 COL.",2);
    cols->setToolTip("Uma coluna ocupa a largura inteira; duas dividem a largura igualmente");
    cols->setMinimumWidth(0);cols->setStyleSheet("QComboBox{padding:3px 1px;font-size:10px;}");
    cols->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
    page->columnsBox=cols;
    auto* stopAllButton=new QPushButton("■ PARAR",widget);
    stopAllButton->setToolTip("Parar TODOS os disparos nas 3 abas; não interfere na GRADE");
    stopAllButton->setMinimumWidth(0);
    stopAllButton->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
    stopAllButton->setStyleSheet(
        "QPushButton{background:#76333a;color:#fff3f3;border:1px solid #bb626b;"
        "border-radius:5px;padding:4px 1px;font-weight:700;font-size:10px;}"
        "QPushButton:hover{background:#a5444f;}"
        "QPushButton:pressed{background:#54222a;}");
    footer->addWidget(add,2);
    footer->addWidget(rename,0);
    footer->addWidget(cols,2);
    footer->addWidget(stopAllButton,2);
    auto* mode=new QComboBox(widget);
    mode->addItem("JUNTOS",false);mode->addItem("1 POR VEZ",true);
    mode->setMinimumWidth(0);mode->setStyleSheet("QComboBox{padding:3px 1px;font-size:10px;}");mode->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
    mode->setToolTip("Modo global das três abas: disparos manuais e automáticos. Não para a GRADE.");
    playbackModes_.push_back(mode);footer->addWidget(mode,2);layout->addLayout(footer);
    connect(mode,&QComboBox::currentIndexChanged,this,[this,mode](int){
        if(!editAllowed_){mode->blockSignals(true);mode->setCurrentIndex(exclusive_?1:0);mode->blockSignals(false);return;}
        exclusive_=mode->currentData().toBool();++dispatchSerial_;
        QSettings().setValue("botoneira_r21q/exclusivo",exclusive_);
        for(auto* other:playbackModes_){other->blockSignals(true);other->setCurrentIndex(exclusive_?1:0);other->blockSignals(false);}
        if(exclusive_){ // apply to already-playing buttons; retain one deterministically
            bool kept=false;
            for(int p=0;p<pages_.size();++p)for(int j=0;j<pages_[p]->entries.size();++j){
                auto* entry=pages_[p]->entries[j];
                if(!entry->endArmed&&entry->player->playbackState()==QMediaPlayer::StoppedState)continue;
                if(kept)stop(p,j);else kept=true;
            }
        }
    });
    connect(stopAllButton,&QPushButton::clicked,this,[this]{stopAll();});
    connect(add,&QPushButton::clicked,this,[this,i]{if(editAllowed_)addFileDialog(i);});
    connect(rename,&QPushButton::clicked,this,[this,i]{
        if(!editAllowed_)return;
        bool ok=false;
        auto name=QInputDialog::getText(this,"Nome da aba","Novo nome:",
             QLineEdit::Normal,pages_[i]->name,&ok).trimmed();
        if(ok&&!name.isEmpty()){
            pages_[i]->name=name.left(28);
            tabs_->setTabText(i,pages_[i]->name);
            savePage(i);
        }
    });
    connect(cols,&QComboBox::currentIndexChanged,this,[this,i](int){
        if(!editAllowed_)return;
        pages_[i]->columns=pages_[i]->columnsBox->currentData().toInt();
        relayout(i);savePage(i);
    });
    tabs_->addTab(widget,page->name);
}

void QuickBoard::restore(){
    restoring_=true;
    const QSettings s;
    // Namespace novo: botoneira inicia VAZIA, sem recuperar os 12 botoes legados.
    for(int i=0;i<pages_.size();++i){
        Page* p=pages_[i];
        const QString key=QString("botoneira_r21q/aba_%1/").arg(i);
        p->name=s.value(key+"nome",p->name).toString();
        p->columns=std::clamp(s.value(key+"colunas",2).toInt(),1,2);
        tabs_->setTabText(i,p->name);p->columnsBox->blockSignals(true);
        p->columnsBox->setCurrentIndex(p->columns-1);p->columnsBox->blockSignals(false);
        const auto doc=QJsonDocument::fromJson(s.value(key+"cartoes").toByteArray());
        if(!doc.isArray())continue;
        for(const auto& v:doc.array()){
            const auto obj=v.toObject();const QString file=obj.value("path").toString();
            if(file.isEmpty())continue;
            attachFile(i,file);
            auto* e=p->entries.last();
            e->title=obj.value("title").toString();
            e->icon=obj.value("icon").toString("music");
            e->action=obj.value("action").toString("stop");
            e->keySequence=obj.value("shortcut").toString();
            e->output=std::clamp(obj.value("output").toInt(1),0,catarina::audio_routes::count-1);
            const QColor c(obj.value("color").toString());if(c.isValid())e->color=c;
            setRoute(e);configureShortcut(i,e);updateCard(i,p->entries.size()-1);
        }
        relayout(i);
    }
    restoring_=false;
}
void QuickBoard::savePage(int page){
    if(restoring_ || page<0||page>=pages_.size())return;
    auto* p=pages_[page];QJsonArray array;
    for(const auto* e:p->entries){
        QJsonObject obj;obj.insert("path",e->path);obj.insert("title",e->title);
        obj.insert("icon",e->icon);obj.insert("color",e->color.name());
        obj.insert("output",e->output);obj.insert("action",e->action);
        obj.insert("shortcut",e->keySequence);array.append(obj);
    }
    const QString key=QString("botoneira_r21q/aba_%1/").arg(page);
    QSettings s;s.setValue(key+"nome",p->name);s.setValue(key+"colunas",p->columns);
    s.setValue(key+"cartoes",QJsonDocument(array).toJson(QJsonDocument::Compact));
}
void QuickBoard::relayout(int page){
    auto* p=pages_.at(page);auto* grid=p->layout;
    while(auto* item=grid->takeAt(0))delete item;
    if(p->entries.isEmpty())grid->addWidget(p->emptyHint,0,0,1,p->columns);
    else{
        p->emptyHint->hide();
        for(int i=0;i<p->entries.size();++i){
            auto* e=p->entries[i];e->card->tab=page;e->card->index=i;
            grid->addWidget(e->card,i/p->columns,i%p->columns);e->card->show();
        }
    }
    p->emptyHint->setVisible(p->entries.isEmpty());
    // Limpar tambem os stretches de linhas que desapareceram ao excluir
    // botoes. Do contrario, sobra uma faixa vazia em posicoes antigas.
    const int rowsToReset=std::max(grid->rowCount(),int(p->entries.size())+3);
    for(int row=0;row<rowsToReset;++row)grid->setRowStretch(row,0);
    grid->setRowStretch((p->entries.size()+p->columns-1)/p->columns,1);
    // IMPORTANTE: zerar a coluna fantasma que sobrava ao alternar 2 -> 1.
    // Uma coluna passa a ocupar toda a largura do scroll.
    grid->setColumnStretch(0,1);
    grid->setColumnStretch(1,p->columns==2?1:0);
    grid->setColumnMinimumWidth(0,0);
    grid->setColumnMinimumWidth(1,0);
    for(auto* e:p->entries){
        e->card->setMinimumWidth(0);
        e->card->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
    }
}
void QuickBoard::attachFile(int page,const QString& path,int replace){
    if(!editAllowed_)return;
    if(page<0||page>=pages_.size() || path.trimmed().isEmpty() ||
       (!restoring_&&!QFileInfo(path).isFile()))return;
    auto* p=pages_[page];
    if(replace>=0 && replace<p->entries.size()){
        auto* e=p->entries[replace];
        if(QMessageBox::question(this,"Substituir áudio?",
                "Substituir o áudio de '"+e->card->title+"' por '"+
                QFileInfo(path).completeBaseName()+"'?\n\n"
                "Nome personalizado, ícone, saída e sequência serão mantidos.",
                QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
        e->endArmed=false;e->player->stop();e->player->setSource(QUrl());
        const QString oldPath=e->path;
        e->path=path;e->card->setWave({});e->card->waveStatus=0;
        releaseUnusedWave(oldPath);
        e->player->setSource(QUrl::fromLocalFile(path));
        // Apresentar o novo nome somente quando o titulo não foi personalizado.
        if(e->title.isEmpty())e->card->title=QFileInfo(path).completeBaseName();
        updateCard(page,replace);queueWave(path);savePage(page);return;
    }
    auto* e=new Entry;
    e->path=path;e->player=new QMediaPlayer(this);e->audio=new QAudioOutput(this);
    e->player->setAudioOutput(e->audio);e->card=new QuickCard(p->canvas);
    // Um atalho por cartao, ativo em qualquer aba da mesma janela de Estudio.
    // Sem auto-repeat para nao disparar em rajadas quando a tecla fica pressionada.
    e->shortcut=new QShortcut(this);e->shortcut->setContext(Qt::WindowShortcut);
    e->shortcut->setAutoRepeat(false);e->shortcut->setEnabled(false);
    connect(e->shortcut,&QShortcut::activated,this,[this,page,e]{
        const int index=indexOf(page,e);
        if(index>=0)play(page,index);
    });
    p->entries.push_back(e);
    connect(e->card,&QPushButton::clicked,this,[this,page,e]{
        const int index=indexOf(page,e);if(index>=0)play(page,index);
    });
    e->card->dropped=[this,page,e](const QString& file){
        const int index=indexOf(page,e);if(index>=0)attachFile(page,file,index);
    };
    e->card->moveTo=[this,page,e](int from){
        const int index=indexOf(page,e);if(index>=0)reorderEntry(page,from,index);
    };
    e->card->context=[this,page,e](const QPoint& point){
        const int index=indexOf(page,e);if(index>=0)contextEntry(page,index,point);
    };
    connect(e->player,&QMediaPlayer::playbackStateChanged,this,[this,page,e](QMediaPlayer::PlaybackState){
        const int i=indexOf(page,e);if(i>=0)updateCard(page,i);
        updateAnimationState();
    });
    connect(e->player,&QMediaPlayer::durationChanged,this,[this,page,e](qint64){
        const int i=indexOf(page,e);if(i>=0)updateCard(page,i);
    });
    connect(e->player,&QMediaPlayer::mediaStatusChanged,this,[this,page,e](QMediaPlayer::MediaStatus status){
        if(status!=QMediaPlayer::EndOfMedia || !e->endArmed)return;
        e->endArmed=false; // uma conclusão, um disparo. Nunca em STOP manual.
        const auto serial=dispatchSerial_;
        QTimer::singleShot(0,this,[this,page,e,serial]{
            if(indexOf(page,e)>=0 && (!exclusive_||serial==dispatchSerial_))finish(page,e);
        });
    });
    connect(e->player,&QMediaPlayer::errorOccurred,this,[this,e](QMediaPlayer::Error error,const QString& why){
        if(error!=QMediaPlayer::NoError){
            e->endArmed=false;
            QMessageBox::warning(this,"Erro na botoneira",QFileInfo(e->path).fileName()+"\n"+why);
        }
    });
    setRoute(e);
    if(QFileInfo(path).isFile())e->player->setSource(QUrl::fromLocalFile(path));
    updateCard(page,p->entries.size()-1);relayout(page);
    if(QFileInfo(path).isFile())queueWave(path);
    savePage(page);
}
void QuickBoard::addFileDialog(int page){
    if(!editAllowed_)return;
    const auto file=QFileDialog::getOpenFileName(this,"Novo botão — selecionar áudio",{},kFilter);
    if(!file.isEmpty())attachFile(page,file);
}
void QuickBoard::applyAppearance(){for(auto* page:pages_)for(auto* e:page->entries)if(e->card)e->card->applyVisual();}
void QuickBoard::updateCard(int page,int index){
    if(page<0||page>=pages_.size()||index<0||index>=pages_[page]->entries.size())return;
    auto* e=pages_[page]->entries[index];
    auto* c=e->card;c->path=e->path;
    c->title=e->title.isEmpty()?QFileInfo(e->path).completeBaseName():e->title;
    c->icon=e->icon;c->color=e->color;c->action=e->action;
    c->output=e->output;c->outputName=routeNames_[e->output];c->shortcut=e->keySequence;
    // Nao perder o estado de falha se a entrada auxiliar foi expulsa do cache.
    if(!c->wave.isEmpty())c->waveStatus=1;
    c->fileAvailable=QFileInfo(e->path).isFile();
    c->playing=e->player->playbackState()==QMediaPlayer::PlayingState;
    c->position=e->player->position();c->duration=e->player->duration();
    c->setToolTip(c->title+"\n"+e->path+
        "\nAo terminar: "+actionLabel(e->action)+
        "\nSaída: "+routeNames_[e->output]+
        (c->duration>0?"\nDuração: "+stamp(c->duration):QString())+
        (e->keySequence.isEmpty()?QString():"\nAtalho: "+e->keySequence)+
        "\nClique: tocar/parar • Direito: editar");c->update();
}
void QuickBoard::setRoute(Entry* e){
    if(!e||!e->audio)return;
    const int idx=std::clamp(e->output,0,catarina::audio_routes::count-1);
    if(!devices_[idx].isNull() && e->audio->device().id()!=devices_[idx].id())e->audio->setDevice(devices_[idx]);
    e->audio->setVolume(catarina::filevolume::output(volumes_[idx],e->volumePercent));
    e->audio->setMuted(muted_[idx]||((idx==0||idx>=catarina::audio_routes::firstAux)&&devices_[idx].isNull()));
    e->player->setLoops(e->action=="loop"?QMediaPlayer::Infinite:QMediaPlayer::Once);
}
void QuickBoard::setChannelState(int route,const QAudioDevice& device,double volume,bool muted){
    if(route<0||route>=catarina::audio_routes::count)return;
    const bool changed=devices_[route].id()!=device.id();
    const double normalized=std::clamp(volume,0.,1.);
    if(!changed && volumes_[route]==normalized && muted_[route]==muted)return;
    devices_[route]=device;volumes_[route]=std::clamp(volume,0.,1.);muted_[route]=muted;
    for(int page=0;page<pages_.size();++page){
        for(int i=0;i<pages_[page]->entries.size();++i){
            auto* e=pages_[page]->entries[i];if(e->output!=route)continue;
            // Auxiliares nunca migram automaticamente para a placa padrão.
            if((route>=catarina::audio_routes::firstAux&&(changed||device.isNull())) || (route==0&&device.isNull())){
                e->endArmed=false;e->audio->setMuted(true);e->player->stop();
            }
            setRoute(e);
        }
    }
}
bool QuickBoard::routeActive(int route) const {
    for(const auto* page:pages_)for(const auto* e:page->entries)
        if(e->output==route && (e->endArmed || e->player->playbackState()!=QMediaPlayer::StoppedState))return true;
    return false;
}
void QuickBoard::refreshRouteNames(){
    for(int route=0;route<catarina::audio_routes::count;++route)routeNames_[route]=catarina::audio_routes::name(route);
    for(int page=0;page<pages_.size();++page)
        for(int i=0;i<pages_[page]->entries.size();++i)updateCard(page,i);
}
void QuickBoard::play(int page,int index,bool manualClick){
    auto* e=pages_[page]->entries[index];
    if(e->player->playbackState()==QMediaPlayer::PlayingState){
        stop(page,index);
        if(manualClick)return; // cadeia reinicia, nunca silencia o destino
    }
    if(!QFileInfo(e->path).isFile()){
        e->card->fileAvailable=false;e->card->update();
        QMessageBox::warning(this,"Áudio ausente",e->path);return;
    }
    if((e->output==0||e->output>=catarina::audio_routes::firstAux)&&devices_[e->output].isNull()){
        QMessageBox::warning(this,"Saída não configurada",routeNames_[e->output]+
            " — selecione um dispositivo em Ajustes > Áudio e Mixer.");return;
    }
    ++dispatchSerial_;
    if(exclusive_){
        for(int p=0;p<pages_.size();++p)for(int j=0;j<pages_[p]->entries.size();++j){
            auto* other=pages_[p]->entries[j];
            if(other!=e&&(other->endArmed||other->player->playbackState()!=QMediaPlayer::StoppedState))stop(p,j);
        }
    }
    const auto processed=catarina::processing::select(e->path,catarina::stampaudio::playbackFile(e->path));
    e->volumePercent=processed.volume;setRoute(e);e->endArmed=true;
    e->player->setSource(QUrl::fromLocalFile(processed.path));
    e->player->setPosition(0);e->player->play();
    updateCard(page,index);
}
void QuickBoard::stop(int page,int index){
    auto* e=pages_[page]->entries[index];e->endArmed=false;e->player->stop();updateCard(page,index);
}
void QuickBoard::stopAll(){
    ++dispatchSerial_;
    for(int page=0;page<pages_.size();++page)
        for(int i=0;i<pages_[page]->entries.size();++i)stop(page,i);
}
int QuickBoard::indexOf(int page,const Entry* e)const{
    if(page<0||page>=pages_.size())return -1;
    return int(pages_[page]->entries.indexOf(const_cast<Entry*>(e)));
}
void QuickBoard::finish(int page,Entry* e){
    if(page<0||page>=pages_.size()||indexOf(page,e)<0)return;
    const int i=indexOf(page,e),cols=pages_[page]->columns;
    const QString action=e->action;
    if(action=="grade"){
        if(activateGrade)activateGrade();return;
    }
    const int target=catarina::buttons::afterPlayback(
        i,cols,pages_[page]->entries.size(),action.toStdString());
    if(target>=0 && target<pages_[page]->entries.size())play(page,target,false);
}
void QuickBoard::contextEntry(int page,int index,const QPoint& at){
    auto* p=pages_[page];auto* e=p->entries[index];
    QMenu menu(this);
    const auto addPreviewAction=[this,&menu,path=e->path]{
        const bool active=previewActive && previewActive(path);
        menu.addAction(active?QStringLiteral("■ PARAR PRÉ-ESCUTA"):QStringLiteral("ESCUTAR NA PRÉ-ESCUTA"),
            this,[this,path,active]{if(active){if(stopPreviewAudio)stopPreviewAudio(path);}else if(previewAudio)previewAudio(path);});
        if(QFileInfo(path).suffix().compare("txt",Qt::CaseInsensitive)!=0)
            menu.addAction("♫ OUVIR REFRÃO",this,[this,path]{if(playRefrainFor)playRefrainFor(path);});
    };
    if(!editAllowed_){
        addPreviewAction();
        menu.addAction("■ PARAR ESTE BOTÃO",this,[this,page,index]{stop(page,index);});
        menu.exec(at);return;
    }
    menu.addAction("✎ EDITAR BOTÃO / ATALHO...",this,[this,page,index]{editEntry(page,index);});
    menu.addAction("SUBSTITUIR ÁUDIO...",this,[this,page,index]{
        const auto path=QFileDialog::getOpenFileName(this,"Substituir arquivo",{},kFilter);
        if(!path.isEmpty())attachFile(page,path,index);
    });
    addPreviewAction();
    menu.addAction("EDITAR MARCADORES DO ÁUDIO",this,[this,e]{if(editMarkers)editMarkers(e->path);});
    menu.addSeparator();
    menu.addAction("■ PARAR ESTE BOTÃO",this,[this,page,index]{stop(page,index);});
    menu.addAction("EXCLUIR BOTÃO (MANTER ÁUDIO)",this,[this,page,index]{removeEntry(page,index);});
    menu.exec(at);
}
void QuickBoard::editEntry(int page,int index){
    if(!editAllowed_)return;
    auto* e=pages_[page]->entries[index];
    QDialog dlg(this);dlg.setWindowTitle("CATARINA FM • CONFIGURAR BOTÃO");dlg.setMinimumWidth(430);
    QVBoxLayout root(&dlg);auto* form=new QFormLayout;
    QLineEdit name(e->title,&dlg);
    name.setPlaceholderText(QFileInfo(e->path).completeBaseName());
    form->addRow("Nome personalizado:",&name);
    auto* icon=new QPushButton("ESCOLHER ÍCONE GRANDE...",&dlg);
    QString chosenIcon=e->icon;
    QObject::connect(icon,&QPushButton::clicked,&dlg,[&]{
        const auto result=catarina::icons::choose(&dlg,chosenIcon);
        if(!result.isEmpty())chosenIcon=result;
    });
    form->addRow("Ícone:",icon);
    QComboBox output(&dlg);
    for(int route=0;route<catarina::audio_routes::count;++route){
        QString text=routeNames_[route];
        if(route>=catarina::audio_routes::firstAux&&devices_[route].isNull())text+=" (sem dispositivo)";
        output.addItem(text,route);
    }
    output.setCurrentIndex(output.findData(e->output));
    form->addRow("Saída deste botão:",&output);
    QComboBox next(&dlg);
    next.addItem("PARAR APÓS TOCAR","stop");next.addItem("ACIONAR GRADE PRINCIPAL","grade");
    next.addItem("BOTÃO ABAIXO","down");next.addItem("BOTÃO ACIMA","up");
    next.addItem("BOTÃO À DIREITA","right");next.addItem("BOTÃO À ESQUERDA","left");
    next.addItem("REPETIR EM LOOP","loop");
    const int selected=next.findData(e->action);next.setCurrentIndex(std::max(0,selected));
    form->addRow("Ao terminar:",&next);
    auto* color=new QPushButton("ESCOLHER COR...",&dlg);
    QColor chosenColor=e->color;
    QObject::connect(color,&QPushButton::clicked,&dlg,[&]{
        QColor chosen=QColorDialog::getColor(chosenColor,&dlg,"Cor do cartão");
        if(chosen.isValid())chosenColor=chosen;
    });
    form->addRow("Cor do botão:",color);
    auto* shortcutRow=new QWidget(&dlg);
    auto* shortcutLayout=new QHBoxLayout(shortcutRow);
    shortcutLayout->setContentsMargins(0,0,0,0);
    auto* shortcutField=new QKeySequenceEdit(shortcutRow);
    shortcutField->setKeySequence(QKeySequence::fromString(e->keySequence,QKeySequence::PortableText));
    shortcutField->setToolTip("Clique e pressione a combinação desejada: F1, Ctrl+1, etc.");
    auto* shortcutClear=new QPushButton("LIMPAR",shortcutRow);
    QObject::connect(shortcutClear,&QPushButton::clicked,&dlg,[shortcutField]{
        shortcutField->setKeySequence(QKeySequence());
    });
    shortcutLayout->addWidget(shortcutField,1);shortcutLayout->addWidget(shortcutClear);
    form->addRow("Atalho de teclado:",shortcutRow);

    root.addLayout(form);
    auto* note=new QLabel("A onda real e o progresso ocupam o fundo inteiro do botão.\n"
                          "A sequência atua somente após o término natural do áudio.",&dlg);
    note->setWordWrap(true);root.addWidget(note);
    QDialogButtonBox buttons(QDialogButtonBox::Save|QDialogButtonBox::Cancel,&dlg);
    QObject::connect(&buttons,&QDialogButtonBox::accepted,&dlg,&QDialog::accept);
    QObject::connect(&buttons,&QDialogButtonBox::rejected,&dlg,&QDialog::reject);
    root.addWidget(&buttons);
    // Reabrir a edição caso o atalho esteja em conflito. Nenhum ajuste e salvo
    // parcialmente quando o operador escolhe uma tecla protegida.
    while(dlg.exec()==QDialog::Accepted){
        const QString proposed=shortcutField->keySequence().toString(QKeySequence::PortableText);
        const QString issue=shortcutProblem(proposed,page,e);
        if(!issue.isEmpty()){
            QMessageBox::warning(&dlg,"Atalho não permitido",issue);
            continue;
        }
        e->title=name.text().trimmed();e->icon=chosenIcon;e->color=chosenColor;
        const int newRoute=output.currentData().toInt();
        if(newRoute!=e->output && (newRoute>=catarina::audio_routes::firstAux || e->output>=catarina::audio_routes::firstAux)){
            e->endArmed=false;e->audio->setMuted(true);e->player->stop();
        }
        e->output=newRoute;e->action=next.currentData().toString();
        e->keySequence=proposed;
        setRoute(e);configureShortcut(page,e);updateCard(page,index);savePage(page);
        break;
    }
}

QString QuickBoard::shortcutProblem(const QString& proposed,int page,const Entry* entry) const{
    if(proposed.isEmpty())return {};
    const QKeySequence keys=QKeySequence::fromString(proposed,QKeySequence::PortableText);
    if(keys.isEmpty()||keys.count()!=1)return "Escolha somente uma combinação de teclas.";
    const auto first=keys[0];
    const auto key=first.key();
    const auto mods=first.keyboardModifiers();
    if(key==Qt::Key_unknown || key==Qt::Key_Control || key==Qt::Key_Shift ||
       key==Qt::Key_Alt || key==Qt::Key_Meta)return "Escolha uma tecla válida.";
    if(mods.testFlag(Qt::MetaModifier))
        return "Atalhos com a tecla Windows são reservados ao sistema.";
    if(keys==QKeySequence::fromString("Alt+F4",QKeySequence::PortableText) ||
       keys==QKeySequence::fromString("Alt+Tab",QKeySequence::PortableText) ||
       keys==QKeySequence::fromString("Ctrl+Alt+Delete",QKeySequence::PortableText))
        return "Esta combinação é reservada ao Windows.";
    if(mods==Qt::NoModifier){
        if(key==Qt::Key_T || key==Qt::Key_Delete || key==Qt::Key_Backspace ||
           key==Qt::Key_Space || key==Qt::Key_Escape || key==Qt::Key_Tab ||
           key==Qt::Key_Return || key==Qt::Key_Enter)
            return "Esta tecla é protegida pela GRADE ou pela operação do programa.";
        if(key<Qt::Key_F1 || key>Qt::Key_F24)
            return "Use F1 a F24 ou uma combinação com Ctrl, Alt ou Shift.";
    }
    static const QStringList protectedCombos={
        "Ctrl+C","Ctrl+V","Ctrl+X","Ctrl+A","Ctrl+Z","Ctrl+Y","Ctrl+S","Ctrl+O"
    };
    for(const auto& reserved:protectedCombos)
        if(keys==QKeySequence::fromString(reserved,QKeySequence::PortableText))
            return "Esta combinação é reservada para comandos de edição ou do sistema.";
    for(int p=0;p<pages_.size();++p)for(const auto* other:pages_[p]->entries){
        if(p==page && other==entry)continue;
        if(!other->keySequence.isEmpty() &&
           keys==QKeySequence::fromString(other->keySequence,QKeySequence::PortableText))
            return QString("Já utilizado pelo botão '%1' na aba '%2'.")
                .arg(other->card->title,pages_[p]->name);
    }
    return {};
}

void QuickBoard::configureShortcut(int page,Entry* entry){
    if(!entry||!entry->shortcut)return;
    const QString issue=shortcutProblem(entry->keySequence,page,entry);
    if(!issue.isEmpty()){
        // Configuracao antiga inconsistente: nao acionar nenhum som por ambiguidade.
        entry->shortcut->setEnabled(false);
        entry->shortcut->setKey(QKeySequence());
        return;
    }
    const auto key=QKeySequence::fromString(entry->keySequence,QKeySequence::PortableText);
    entry->shortcut->setKey(key);
    entry->shortcut->setEnabled(!key.isEmpty());
}
void QuickBoard::removeEntry(int page,int index){
    if(!editAllowed_)return;
    auto* p=pages_[page];auto* e=p->entries[index];
    if(QMessageBox::question(this,"Excluir botão?","Excluir somente o cartão '"+
            e->card->title+"'? O arquivo de áudio será preservado.",
            QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
    const QString oldPath=e->path;
    stop(page,index);p->entries.removeAt(index);
    releaseUnusedWave(oldPath);
    updateAnimationState();
    delete e->shortcut;delete e->card;delete e->player;delete e->audio;delete e;
    relayout(page);savePage(page);
}
void QuickBoard::reorderEntry(int page,int from,int to){
    if(!editAllowed_)return;
    auto* p=pages_[page];
    if(from<0||from>=p->entries.size()||to<0||to>=p->entries.size()||from==to)return;
    p->entries.move(from,to);relayout(page);savePage(page);
}
bool QuickBoard::wavePathInUse(const QString& path) const{
    for(const auto* p:pages_)for(const auto* e:p->entries)if(e->path==path)return true;
    return false;
}
void QuickBoard::releaseUnusedWave(const QString& path){
    if(wavePathInUse(path))return;
    waveformCache_.remove(path);
    waitingWavePaths_.removeAll(path);
    if(path!=decodingPath_)waveformAttempts_.remove(path);
}
void QuickBoard::updateAnimationState(){
    if(!animation_)return;
    const int i=tabs_->currentIndex();
    bool playing=false;
    if(i>=0&&i<pages_.size())for(const auto* e:pages_[i]->entries)
        if(e->player->playbackState()==QMediaPlayer::PlayingState){playing=true;break;}
    if(playing){if(!animation_->isActive())animation_->start();}
    else animation_->stop();
}
void QuickBoard::queueWave(const QString& path){
    if(waveformCache_.contains(path)){applyWave(path);return;}
    if(path==decodingPath_ || waitingWavePaths_.contains(path))return;
    waitingWavePaths_.append(path);startWaveDecode();
}
void QuickBoard::startWaveDecode(){
    if(!decodingPath_.isEmpty()||!decoder_)return;
    while(!waitingWavePaths_.isEmpty()&&!wavePathInUse(waitingWavePaths_.first()))
        waveformAttempts_.remove(waitingWavePaths_.takeFirst());
    if(waitingWavePaths_.isEmpty())return;
    decodingPath_=waitingWavePaths_.takeFirst();decodingPeaks_.clear();
    waveformAttempts_[decodingPath_]=waveformAttempts_.value(decodingPath_,0)+1;
    waveBufferCounter_=0;
    decoder_->stop();
    decoder_->setSource(QUrl::fromLocalFile(decodingPath_));decoder_->start();
}
void QuickBoard::applyWave(const QString& path){
    const auto* peaks=waveformCache_.object(path);
    if(!peaks)return;
    for(auto* p:pages_)for(auto* e:p->entries){
        if(e->path==path&&e->card){
            e->card->setWave(*peaks);
            e->card->waveStatus=e->card->wave.isEmpty()?-1:1;
            e->card->update();
        }
    }
}
