#include "librarypanel.hpp"
#include "library_groups.hpp"
#include "catalog_snapshot.hpp"
#include <QtConcurrent/QtConcurrentRun>
#include <QFutureWatcher>
#include <QApplication>
#include <QAction>
#include <memory>
#include "acervodialog.hpp"
#include "audio_catalog.hpp"
#include "iconbank.hpp"
#include "file_visual_bed.hpp"
#include "stream_sources.hpp"
#include "streaming_item.hpp"
#include <QClipboard>
#include "studiocommandbar.hpp"
#include "leituradialog.hpp"
#include "library_audio_files.hpp"
#include "registered_folders.hpp"

#include <QAbstractItemView>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QDrag>
#include <QEvent>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QFrame>
#include <QFontMetrics>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QSpinBox>
#include <QCheckBox>
#include <QComboBox>
#include <QColorDialog>
#include <QToolButton>
#include <QScrollArea>
#include <QSizePolicy>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QMap>
#include <QMediaPlayer>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSettings>
#include <QSet>
#include <QSlider>
#include <QStackedWidget>
#include <QStyledItemDelegate>
#include <QTextLayout>
#include <QTextOption>
#include <QStyle>
#include <QStyleOptionViewItem>
#include <cmath>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <algorithm>
#include <utility>

namespace {
constexpr int kPathRole=Qt::UserRole;
constexpr int kTypeRole=Qt::UserRole+1;
constexpr int kFoldedNameRole=Qt::UserRole+2;
constexpr int kFileStampRole=Qt::UserRole+3;
const QStringList kAudioFilters=catarina::libraryui::audioNameFilters();
QString fold(QString s){
    s=s.normalized(QString::NormalizationForm_D);
    static const QRegularExpression accents(QStringLiteral("[\\x{0300}-\\x{036F}]"));
    return s.remove(accents).toCaseFolded();
}
QString formatName(const QString& file,const QString& category){
    const QString name=QFileInfo(file).completeBaseName();
    if(category!="MUSICA")return name;
    // Artista - musica (observacoes): formatacao apenas no painel, nunca no arquivo.
    const qsizetype dash=name.indexOf(QRegularExpression(QStringLiteral("\\s+[-–—]\\s+")));
    if(dash<0)return name;
    const QString left=name.left(dash).trimmed();
    const QString right=name.mid(dash).replace(QRegularExpression(QStringLiteral("^\\s*[-–—]\\s*")),"").trimmed();
    if(left.isEmpty()||right.isEmpty())return name;
    return left.toUpper()+" - "+right.toLower();
}
QString timeString(qint64 ms){
    const qint64 total=std::max<qint64>(0,ms)/1000;
    return QString("%1:%2").arg(total/60,2,10,QChar('0')).arg(total%60,2,10,QChar('0'));
}
QString cacheKey(const QString& file){
    const QFileInfo f(file);
    const QByteArray bytes=file.toUtf8()+":"+QByteArray::number(f.size())+":"+
        QByteArray::number(f.lastModified().toMSecsSinceEpoch());
    return "biblioteca/tempo/"+QString::fromLatin1(QCryptographicHash::hash(bytes,QCryptographicHash::Sha1).toHex());
}
// A mesma medicao e pintura, sem depender do elide do estilo do Windows.
// Quebra entre palavras; identificadores sem espacos continuam inteiros no
// modelo, sendo exibidos em mais linhas somente quando necessario.
int layoutFullTitle(QTextLayout& layout,int width,Qt::Alignment alignment,int lineGap=0){
    QTextOption option;option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    option.setAlignment(alignment);layout.setTextOption(option);
    layout.beginLayout();qreal y=0;
    for(;;){auto line=layout.createLine();if(!line.isValid())break;
        line.setLineWidth(std::max(1,width));line.setPosition(QPointF(0,y));y+=line.height()+lineGap;}
    layout.endLayout();return int(std::ceil(std::max<qreal>(0,y-lineGap)));
}
// Preferencias exclusivamente visuais: nao alteram cadastro, arquivos ou AR.
struct FolderLook {
    int icon=38,width=98,height=0,font=12,gapX=1,gapY=1,pad=2,textGap=1,border=1,radius=4,categoryGap=0,columns=0,lineGap=0;
    bool bold=false,side=false,headings=true;
    QString background="#202b38",text="#e6edf5",outline="#35475a",selected="#315678",hover="#283e51";
    static FolderLook read(){QSettings s;FolderLook l;
        auto n=[&](const char* key,int def,int lo,int hi){return std::clamp(s.value(QString("visual/acervo_tiles/")+key,def).toInt(),lo,hi);};
        auto c=[&](const char* key,const QString& def){QColor color(s.value(QString("visual/acervo_tiles/")+key,def).toString());return color.isValid()?color.name():def;};
        l.icon=n("icon",38,12,100);l.width=n("width",98,45,320);l.height=n("height",0,0,300);l.font=n("font",12,8,28);
        l.gapX=n("gapX",1,0,40);l.gapY=n("gapY",1,0,40);l.pad=n("pad",2,0,24);l.textGap=n("textGap",1,0,24);l.border=n("border",1,0,6);l.radius=n("radius",4,0,24);l.categoryGap=n("categoryGap",0,0,30);l.columns=n("columns",0,0,20);l.lineGap=n("lineGap",0,0,12);
        l.bold=s.value("visual/acervo_tiles/bold",false).toBool();l.side=s.value("visual/acervo_tiles/side",false).toBool();l.headings=s.value("visual/acervo_tiles/headings",true).toBool();
        l.background=c("background",l.background);l.text=c("text",l.text);l.outline=c("outline",l.outline);l.selected=c("selected",l.selected);l.hover=c("hover",l.hover);return l;
    }
    void save()const{QSettings s;s.beginGroup("visual/acervo_tiles");
        s.setValue("icon",icon);s.setValue("width",width);s.setValue("height",height);s.setValue("font",font);s.setValue("gapX",gapX);s.setValue("gapY",gapY);s.setValue("pad",pad);s.setValue("textGap",textGap);s.setValue("border",border);s.setValue("radius",radius);s.setValue("categoryGap",categoryGap);s.setValue("columns",columns);s.setValue("lineGap",lineGap);s.setValue("bold",bold);s.setValue("side",side);s.setValue("headings",headings);s.setValue("background",background);s.setValue("text",text);s.setValue("outline",outline);s.setValue("selected",selected);s.setValue("hover",hover);}
    QFont titleFont(QFont f)const{f.setPixelSize(font);f.setBold(bold);return f;}
    int inset(int w)const{return std::min(pad+border,std::max(0,(w-12)/2));}
    int iconWidth(int w)const{return std::max(1,std::min(icon,side?std::max(1,w/3):w));}
};
class CompactFolderDelegate final:public QStyledItemDelegate{
public:
    explicit CompactFolderDelegate(QListWidget* view,const FolderLook& look):QStyledItemDelegate(view),view_(view),look_(look){}
    static int requiredHeight(const QString& text,const QFont& font,int width,const FolderLook& l){
        const int w=std::max(1,width-l.gapX),inset=l.inset(w),inner=std::max(1,w-2*inset),icon=l.iconWidth(inner);
        const int gap=l.side?std::min(l.textGap,std::max(0,inner-icon-1)):l.textGap;
        const int textWidth=std::max(1,inner-(l.side?icon+gap:0));
        QTextLayout layout(text,l.titleFont(font));const int th=layoutFullTitle(layout,textWidth,l.side?Qt::AlignLeft:Qt::AlignHCenter,l.lineGap);
        return l.gapY+std::max(l.height,2*inset+(l.side?std::max(icon,th):icon+l.textGap+th));
    }
    QSize sizeHint(const QStyleOptionViewItem&,const QModelIndex&)const override{return view_->gridSize();}
    void paint(QPainter* painter,const QStyleOptionViewItem& opts,const QModelIndex& idx)const override{
        QStyleOptionViewItem item(opts);initStyleOption(&item,idx);const auto& l=look_;
        painter->save();painter->setClipRect(item.rect);painter->setRenderHint(QPainter::Antialiasing,true);
        const QRect card=item.rect.adjusted(0,0,-std::min(l.gapX,item.rect.width()-1),-std::min(l.gapY,item.rect.height()-1));
        const bool sel=item.state.testFlag(QStyle::State_Selected),hover=item.state.testFlag(QStyle::State_MouseOver);
        painter->setBrush(QColor(sel?l.selected:hover?l.hover:l.background));painter->setPen(l.border?QPen(QColor(l.outline),l.border):QPen(Qt::NoPen));
        const qreal half=l.border/2.0;painter->drawRoundedRect(QRectF(card).adjusted(half,half,-half,-half),l.radius,l.radius);
        const int inset=l.inset(card.width());const QRect inner=card.adjusted(inset,inset,-inset,-inset);const int icon=l.iconWidth(inner.width());
        const QRect iconRect(l.side?inner.left():inner.center().x()-icon/2,inner.top(),icon,icon);
        item.icon.paint(painter,iconRect,Qt::AlignCenter,item.state.testFlag(QStyle::State_Enabled)?QIcon::Normal:QIcon::Disabled);
        const int gap=l.side?std::min(l.textGap,std::max(0,inner.width()-icon-1)):l.textGap;
        const QRect textRect=l.side?inner.adjusted(icon+gap,0,0,0):inner.adjusted(0,icon+gap,0,0);
        const QFont font=l.titleFont(item.font);painter->setFont(font);painter->setPen(QColor(l.text));
        QTextLayout layout(item.text,font);layoutFullTitle(layout,std::max(1,textRect.width()),l.side?Qt::AlignLeft:Qt::AlignHCenter,l.lineGap);layout.draw(painter,textRect.topLeft());painter->restore();
    }
private:
    QListWidget* view_;const FolderLook& look_;
};
class FolderRow final:public QListWidget{
    FolderLook look_=FolderLook::read();
public:
    explicit FolderRow(QWidget* parent):QListWidget(parent){
        setViewMode(QListView::IconMode);setResizeMode(QListView::Adjust);setFlow(QListView::LeftToRight);
        setMovement(QListView::Static);setWrapping(true);setWordWrap(true);setTextElideMode(Qt::ElideNone);
        setIconSize(QSize(look_.icon,look_.icon));setGridSize(QSize(look_.width,60));
        setItemDelegate(new CompactFolderDelegate(this,look_));setMouseTracking(true);
        setSpacing(0);setContentsMargins(0,0,0,0);setFrameShape(QFrame::NoFrame);setDragEnabled(true);
        setDragDropMode(QAbstractItemView::DragOnly);setSelectionMode(QAbstractItemView::SingleSelection);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
        setStyleSheet("QListWidget{background:transparent;border:0;margin:0;padding:0;}QListWidget::item{border:0;margin:0;padding:0;}");
    }
    void setLook(const FolderLook& look,int w){look_=look;setIconSize(QSize(look_.icon,look_.icon));fit(w);viewport()->update();}
    void fit(int availableWidth){
        const int usable=std::max(1,availableWidth-2*frameWidth());
        const int minCell=std::min(usable,std::max(45,look_.gapX+2*look_.pad+2*look_.border+2*look_.font+(look_.side?look_.icon+look_.textGap:0)));
        const int columns=std::clamp(look_.columns?look_.columns:usable/std::max(minCell,look_.width),1,std::max(1,usable/minCell));
        const int cellWidth=std::max(1,usable/columns);
        int cellHeight=1;for(int i=0;i<count();++i)if(const auto* entry=item(i))cellHeight=std::max(cellHeight,CompactFolderDelegate::requiredHeight(entry->text(),font(),cellWidth,look_));
        if(gridSize()!=QSize(cellWidth,cellHeight))setGridSize(QSize(cellWidth,cellHeight));
        const int lines=std::max(1,(count()+columns-1)/columns);const int wanted=lines*cellHeight+2*frameWidth();
        if(height()!=wanted)setFixedHeight(wanted);
    }
protected:
    void startDrag(Qt::DropActions) override{
        const auto* selected=currentItem();if(!selected)return;
        const auto kind=selected->data(kTypeRole).toString();
        QDrag drag(this);auto* mime=new QMimeData;
        if(kind=="pause")mime->setData("application/x-catarina-command","PAUSA");
        else if(kind=="clock")mime->setData("application/x-catarina-command",selected->data(kPathRole).toString().toUtf8());
        else if(kind=="stream")mime->setData("application/x-catarina-command","STREAMING");
        else if(kind=="stream-source")mime->setData("application/x-catarina-command",QByteArray("STREAMING:")+selected->data(kPathRole).toString().toUtf8());
        else if(kind=="folder"){
            const QString path=selected->data(kPathRole).toString();
            if(!QFileInfo(path).isDir()){delete mime;return;}
            // Sorteio somente ao SOLTAR na grade: mais robusto, sem confundir com áudio simples.
            mime->setData("application/x-catarina-library-folder",path.toUtf8());
        }else {delete mime;return;}
        drag.setMimeData(mime);drag.setPixmap(selected->icon().pixmap(QSize(44,44)));
        drag.exec(Qt::CopyAction);
    }
};
// Os áudios da pasta usam a MESMA enumeração QDir que já funciona no sorteio.
// Não dependem de índices assíncronos de QFileSystemModel / proxy.
class AudioList final:public QListWidget{
public:
    explicit AudioList(QWidget* parent):QListWidget(parent){
        setViewMode(QListView::ListMode);
        setDragEnabled(true);setDragDropMode(QAbstractItemView::DragOnly);
        setSelectionMode(QAbstractItemView::SingleSelection);
        setAlternatingRowColors(true);setSpacing(1);
        setUniformItemSizes(false);setWordWrap(true);setTextElideMode(Qt::ElideNone);
        setResizeMode(QListView::Adjust);
    }
protected:
    void startDrag(Qt::DropActions)override{
        const auto* selected=currentItem();if(!selected)return;
        if(selected->data(kTypeRole).toString()!="file")return;
        const QString path=selected->data(kPathRole).toString();
        if(!QFileInfo(path).isFile())return;
        QDrag drag(this);auto* mime=new QMimeData;
        mime->setUrls({QUrl::fromLocalFile(path)});
        drag.setMimeData(mime);drag.exec(Qt::CopyAction);
    }
};
class SearchList final:public QListWidget{
public:
    explicit SearchList(QWidget* p):QListWidget(p){
        setDragEnabled(true);setDragDropMode(QAbstractItemView::DragOnly);
        setAlternatingRowColors(true);setSpacing(1);
        setWordWrap(true);setTextElideMode(Qt::ElideNone);setResizeMode(QListView::Adjust);
    }
protected:
    void startDrag(Qt::DropActions)override{
        auto* selected=currentItem();if(!selected)return;
        const QString file=selected->data(kPathRole).toString();
        if(!QFileInfo(file).isFile())return;
        QDrag drag(this);auto* mime=new QMimeData;
        mime->setUrls({QUrl::fromLocalFile(file)});drag.setMimeData(mime);
        drag.exec(Qt::CopyAction);
    }
};
class DurationDelegate final:public QStyledItemDelegate{
public:
    explicit DurationDelegate(QListWidget* view):QStyledItemDelegate(view),view_(view){}
    std::function<QString(const QModelIndex&)> elapsed;
    static constexpr int Left=32,Right=70,Pad=3;
    QSize sizeHint(const QStyleOptionViewItem& opts,const QModelIndex& idx)const override{
        QStyleOptionViewItem item(opts);initStyleOption(&item,idx);
        const int width=std::max(Left+Right+12,view_->viewport()->width()-2*view_->spacing());
        QTextLayout layout(item.text,item.font);
        const int textHeight=layoutFullTitle(layout,width-Left-Right,Qt::AlignLeft);
        return QSize(width,std::max(25,textHeight+2*Pad));
    }
    void paint(QPainter* painter,const QStyleOptionViewItem& opts,const QModelIndex& idx)const override{
        QStyleOptionViewItem item(opts);initStyleOption(&item,idx);
        const QString title=item.text;const QIcon icon=item.icon;
        item.text.clear();item.icon=QIcon();
        item.features.setFlag(QStyleOptionViewItem::HasDisplay,false);
        item.features.setFlag(QStyleOptionViewItem::HasDecoration,false);
        const auto* style=item.widget?item.widget->style():QApplication::style();
        style->drawControl(QStyle::CE_ItemViewItem,&item,painter,item.widget);
        painter->save();painter->setClipRect(item.rect);painter->setFont(item.font);
        const bool selected=item.state.testFlag(QStyle::State_Selected);
        painter->setPen(item.palette.color(selected?QPalette::HighlightedText:QPalette::Text));
        icon.paint(painter,QRect(item.rect.left()+4,item.rect.center().y()-10,21,21));
        QTextLayout layout(title,item.font);
        const int height=layoutFullTitle(layout,item.rect.width()-Left-Right,Qt::AlignLeft);
        layout.draw(painter,QPointF(item.rect.left()+Left,item.rect.top()+std::max(Pad,(item.rect.height()-height)/2)));
        const QString label=elapsed?elapsed(idx):QString();
        if(!label.isEmpty())painter->drawText(QRect(item.rect.right()-Right+5,item.rect.top(),Right-10,item.rect.height()),Qt::AlignRight|Qt::AlignVCenter,label);
        painter->restore();
    }
private:
    QListWidget* view_;
};
}

LibraryPanel::LibraryPanel(QWidget* parent):QWidget(parent){
    auto* base=new QVBoxLayout(this);
    base->setContentsMargins(0,0,0,3);base->setSpacing(3);
    commandScroll_=new QScrollArea(this);commandScroll_->setFrameShape(QFrame::NoFrame);
    commandScroll_->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    commandScroll_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    commandScroll_->setWidgetResizable(true);commandScroll_->setMinimumWidth(0);
    commandScroll_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
    auto* strip=new QWidget(commandScroll_);auto* top=new QHBoxLayout(strip);commandLayout_=top;
    top->setContentsMargins(3,2,3,2);top->setSpacing(5);top->setSizeConstraint(QLayout::SetMinimumSize);
    auto tile=[&](const QString& id,const QString& name,const QString& tip,const QString& color){
        auto* b=new StudioCommandTile(id,strip);b->mimeType="application/x-catarina-preview-commandbar";b->customizeOnly=true;b->setText(name);b->setToolTip(tip);
        b->moved=[this](const QString& a,const QString& target){
            QStringList order;for(int i=0;i<commandLayout_->count();++i){auto* w=commandLayout_->itemAt(i)->widget();if(w&&w->property("commandId").isValid())order<<w->property("commandId").toString();}
            if(a==target||!order.contains(a)||!order.contains(target))return;order.removeAll(a);order.insert(order.indexOf(target),a);
            QSettings().setValue("visual/preview_ordem",order);applyCommandAppearance();};
        b->setProperty("commandId",id);b->setProperty("commandColor",color);
        b->setCursor(Qt::PointingHandCursor);top->addWidget(b);commandTiles_.push_back(b);return b;
    };
    auto* home=tile("home","INÍCIO","Voltar à raiz do Acervo","#79d6ff");
    durationToggle_=tile("duration","DURAÇÃO","Mostrar duração sob demanda (desligado: não examina áudios)","#f5cf77");
    durationToggle_->setCheckable(true);
    showDurations_=QSettings().value("biblioteca/tempos",false).toBool();
    durationToggle_->setChecked(showDurations_);
    auto* play=tile("play","PLAY","Reproduzir na pré-escuta (não altera o AR)","#54d566");
    auto* stop=tile("stop","STOP","Parar somente a pré-escuta","#54d566");
    auto* markers=tile("markers","MARCADORES","Abrir marcadores e carimbos do áudio selecionado (administrador)","#c6a0ff");
    auto* refrain=tile("refrain","REFRÃO","REFRÃO — ouvir direto o ponto salvo do áudio selecionado; botão direito para marcar ou apagar o ponto do áudio na pré-escuta","#79d6ff");
    auto* addRefrain=tile("refrainAdd","REFRÃO+","Adicionar somente o trecho do refrão antes do item selecionado na GRADE","#62d9bd");
    auto* add=tile("audio","+ GRADE","Inserir áudio selecionado na GRADE","#62d9bd");
    commandScroll_->setWidget(strip);base->addWidget(commandScroll_);
    search_=new QLineEdit(this);search_->setPlaceholderText("⌕  Pesquisar arquivos e pastas...");
    search_->setClearButtonEnabled(true);search_->setMinimumWidth(70);search_->setMinimumHeight(32);
    previewTitle_=new QLabel(this);previewTitle_->setMinimumWidth(50);
    previewTitle_->setMaximumWidth(210);
    previewTitle_->setText("");
    previewSeek_=new QSlider(Qt::Horizontal,this);previewSeek_->setRange(0,1000);
    previewSeek_->setEnabled(false);previewSeek_->setMinimumWidth(65);top->addWidget(previewSeek_,2);
    previewTime_=new QLabel("00:00 / 00:00",this);
    previewTime_->setStyleSheet("font-size:11px;color:#b1d0e8;");top->addWidget(previewTime_);
    previewTitle_->hide();
    previewControls_={play,stop,refrain,markers,previewTitle_,previewSeek_,previewTime_};

    stack_=new QStackedWidget(this);
    rootScroll_=new QScrollArea(stack_);rootScroll_->setWidgetResizable(true);
    rootScroll_->setFrameShape(QFrame::NoFrame);
    auto* contents=new QWidget(rootScroll_);
    rootLayout_=new QVBoxLayout(contents);
    rootLayout_->setContentsMargins(0,0,0,0);rootLayout_->setSpacing(0);rootLayout_->setAlignment(Qt::AlignTop);
    rootScroll_->setWidget(contents);
    rootScroll_->viewport()->installEventFilter(this);
    contents->installEventFilter(this);
    stack_->addWidget(rootScroll_);
    // Visão por lista própria. Enumeração direta de arquivos, sem modelo de
    // filesystem: elimina o falso "vazio" observado ao abrir pastas no Windows.
    fileList_=new AudioList(stack_);
    fileList_->setIconSize(QSize(23,23));
    // Forcar contraste legivel independentemente do tema global do Estudio.
    fileList_->setStyleSheet(
        "QListWidget{background:#1b2430;color:#e6ebf3;border:1px solid #334355;}"
        "QListWidget::item{color:#e6ebf3;padding:2px 5px;}"
        "QListWidget::item:selected{background:#315678;color:white;}");
    fileList_->viewport()->installEventFilter(this);
    stack_->addWidget(fileList_);
    searchResults_=new SearchList(stack_);
    searchResults_->viewport()->installEventFilter(this);
    stack_->addWidget(searchResults_);
    base->addWidget(stack_,1);
    auto* searchRow=new QHBoxLayout;searchRow->setContentsMargins(4,0,4,0);
    searchRow->addWidget(search_);
    auto* appearance=new QToolButton(this);appearance->setText("APARÊNCIA");appearance->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);appearance->setIcon(style()->standardIcon(QStyle::SP_FileDialogDetailedView));appearance->setToolTip("Personalizar tamanho, cores e espaçamento das pastas do Acervo");searchRow->addWidget(appearance);
    connect(appearance,&QToolButton::clicked,this,[this]{editFolderAppearance();});base->addLayout(searchRow);
    footer_=new QLabel(this);footer_->setStyleSheet("color:#9eb9d0;font-size:11px;");
    applyCommandAppearance();
    footer_->setWordWrap(true);base->addWidget(footer_);
    auto* fileDelegate=new DurationDelegate(fileList_);
    fileDelegate->elapsed=[this](const QModelIndex& idx){
        return durationText(idx.data(kPathRole).toString());
    };
    fileList_->setItemDelegate(fileDelegate);
    auto* searchDelegate=new DurationDelegate(searchResults_);
    searchDelegate->elapsed=[this](const QModelIndex& idx){
        return durationText(idx.data(kPathRole).toString());
    };
    searchResults_->setItemDelegate(searchDelegate);

    searchDebounce_=new QTimer(this);searchDebounce_->setSingleShot(true);
    connect(searchDebounce_,&QTimer::timeout,this,[this]{
        if(currentFolder_.isEmpty()&&!search_->text().trimmed().isEmpty()){
            cancelSearch();searchTerm_=fold(search_->text().trimmed());
            searchResults_->clear();searchFolderIndex_=0;searchMatches_=0;
            stack_->setCurrentWidget(searchResults_);
            footer_->setText("Pesquisando em todas as pastas...");searchTimer_->start(10);
        }
    });
    searchTimer_=new QTimer(this);searchTimer_->setInterval(0);
    connect(searchTimer_,&QTimer::timeout,this,[this]{searchStep();});
    durationProbe_=new QMediaPlayer(this);
    durationTimeout_=new QTimer(this);durationTimeout_->setSingleShot(true);
    connect(durationTimeout_,&QTimer::timeout,this,[this]{durationStep();});
    connect(durationProbe_,&QMediaPlayer::durationChanged,this,[this](qint64 ms){
        if(!durationRunning_||durationCurrent_.isEmpty()||ms<=0)return;
        const QString finished=durationCurrent_;durationCurrent_.clear();
        durationCache_.insert(finished,new qint64(ms));QSettings().setValue(cacheKey(finished),ms);
        durationTimeout_->stop();fileList_->viewport()->update();searchResults_->viewport()->update();
        QTimer::singleShot(0,this,[this]{durationStep();});
    });
    durationDebounce_=new QTimer(this);durationDebounce_->setSingleShot(true);
    durationDebounce_->setInterval(300);
    connect(durationDebounce_,&QTimer::timeout,this,[this]{queueDurations();});
    connect(fileList_->verticalScrollBar(),&QScrollBar::valueChanged,this,[this](int){
        if(showDurations_)durationDebounce_->start();
    });
    registryTimer_=new QTimer(this);registryTimer_->setInterval(15000);
    connect(registryTimer_,&QTimer::timeout,this,[this]{refreshRegistrations(false);});
    registryTimer_->start();
    // Watch only the currently open directory; periodic asynchronous polling
    // also covers network folders and replacements without directory events.
    openFolderWatcher_=new QFileSystemWatcher(this);
    openFolderDebounce_=new QTimer(this);openFolderDebounce_->setSingleShot(true);openFolderDebounce_->setInterval(450);
    connect(openFolderWatcher_,&QFileSystemWatcher::directoryChanged,this,[this](const QString&){openFolderDebounce_->start();});
    connect(openFolderDebounce_,&QTimer::timeout,this,[this]{refreshOpenFolder();});
    openFolderPoll_=new QTimer(this);openFolderPoll_->setInterval(10000);
    connect(openFolderPoll_,&QTimer::timeout,this,[this]{refreshOpenFolder();});openFolderPoll_->start();
    openFolderFxDebounce_=new QTimer(this);openFolderFxDebounce_->setSingleShot(true);openFolderFxDebounce_->setInterval(6000);
    connect(openFolderFxDebounce_,&QTimer::timeout,this,[this]{
        if(catarina::processing::scanChanged(openFolderChangedAudio_))openFolderChangedAudio_.clear();
        else openFolderFxDebounce_->start();
    });


    connect(home,&QToolButton::clicked,this,[this]{showRoot();});
    connect(play,&QToolButton::clicked,this,[this]{
        const auto path=selectedAudioPath();if(!path.isEmpty()&&previewAudio)previewAudio(path);
    });
    connect(stop,&QToolButton::clicked,this,[this]{
        if(stopPreview)stopPreview();setPreviewState({},0,0,false);
    });
    connect(markers,&QToolButton::clicked,this,[this]{const auto path=selectedAudioPath();if(isAdmin_&&!path.isEmpty()&&editMarkers)editMarkers(path);});
    connect(refrain,&QToolButton::clicked,this,[this]{if(playRefrainFor)playRefrainFor(selectedAudioPath());});
    refrain->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(refrain,&QWidget::customContextMenuRequested,this,[this,refrain](const QPoint& pos){
        QMenu menu(this);menu.addAction("MARCAR INÍCIO DO REFRÃO",this,[this]{if(saveRefrain)saveRefrain();});
        menu.addAction("MARCAR FINAL DO REFRÃO",this,[this]{if(saveRefrainEnd)saveRefrainEnd();});
        menu.addAction("DURAÇÃO PADRÃO DO REFRÃO...",this,[this]{if(configureRefrainDuration)configureRefrainDuration();});
        if(isAdmin_){auto* automatic=menu.addAction("PRÉ-ANALISAR MÚSICAS AUTOMATICAMENTE");automatic->setCheckable(true);automatic->setChecked(QSettings().value("biblioteca/refrainAuto",true).toBool());connect(automatic,&QAction::toggled,this,[](bool enabled){QSettings().setValue("biblioteca/refrainAuto",enabled);});}
        menu.addAction("APAGAR MARCADOR DE REFRÃO",this,[this]{if(clearRefrain)clearRefrain();});
        menu.exec(refrain->mapToGlobal(pos));
    });
    connect(addRefrain,&QToolButton::clicked,this,[this]{if(isAdmin_&&insertRefrainFor)insertRefrainFor(selectedAudioPath());});
    connect(add,&QToolButton::clicked,this,[this]{insertSelected();});
    connect(durationToggle_,&QToolButton::toggled,this,[this](bool active){
        showDurations_=active;QSettings().setValue("biblioteca/tempos",active);
        if(active)queueDurations();else stopDurationProbe();
        fileList_->viewport()->update();searchResults_->viewport()->update();
    });
    connect(previewSeek_,&QSlider::sliderPressed,this,[this]{userSeeking_=true;});
    connect(previewSeek_,&QSlider::sliderReleased,this,[this]{
        userSeeking_=false;
        const qint64 duration=previewSeek_->property("duration").toLongLong();
        if(seekPreview&&duration>0)seekPreview(duration*previewSeek_->value()/1000);
    });
    connect(fileList_,&QListWidget::itemDoubleClicked,this,[this](QListWidgetItem* item){
        if(!item)return;
        const auto path=item->data(kPathRole).toString();
        if(item->data(kTypeRole).toString()=="folder")openFolder(path);
        else if(isAdmin_&&item->data(kTypeRole).toString()=="file")insertSelected();
    });
    connect(searchResults_,&QListWidget::itemDoubleClicked,this,[this](QListWidgetItem*){
        if(isAdmin_)insertSelected();
    });
    connect(search_,&QLineEdit::textChanged,this,[this](const QString& term){
        if(currentFolder_.isEmpty())queueSearch();
        else filterFolderItems(term);
    });
    fileList_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(fileList_,&QWidget::customContextMenuRequested,this,[this](const QPoint& p){showAudioMenu(p,false);});
    searchResults_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(searchResults_,&QWidget::customContextMenuRequested,this,[this](const QPoint& p){showAudioMenu(p,true);});
    refreshRegistrations(true);
    // Verifica pastas cadastradas sem registro manual. Lote limitado para
    // nao travar a UI nem interferir no motor AR em bibliotecas grandes.
    autoCatalogTimer_=new QTimer(this);
    autoCatalogTimer_->setInterval(10000);
    connect(autoCatalogTimer_,&QTimer::timeout,this,[this]{autoRegisterNewAudio();});
    autoCatalogTimer_->start();
    QTimer::singleShot(2500,this,[this]{autoRegisterNewAudio();});
}
void LibraryPanel::applyCommandAppearance(){
    const QSettings s;const catarina::commands::TileLook look(s);const auto theme=catarina::visual::base(s);
    QStringList order=s.value("visual/preview_ordem").toStringList();int index=0;
    for(auto* b:commandTiles_){const auto id=b->property("commandId").toString();if(!order.contains(id)){if(id=="markers"&&order.contains("refrain"))order.insert(order.indexOf("refrain"),id);else if(id=="refrainAdd"&&order.contains("refrain"))order.insert(order.indexOf("refrain")+1,id);else order<<id;}}
    for(const auto& id:order)for(auto* b:commandTiles_)if(b->property("commandId").toString()==id){
        look.apply(b,id,QColor(catarina::visual::color(s,"visual/preview_icones",b->property("commandColor").toString())));
        b->setFixedWidth(look.width());static_cast<StudioCommandTile*>(b)->reorderEnabled=s.value("visual/preview_reordenar",false).toBool();
        if(commandLayout_){commandLayout_->removeWidget(b);commandLayout_->insertWidget(index++,b);}break;
    }
    if(commandScroll_)commandScroll_->setFixedHeight(look.stripHeight());
    const auto bg=catarina::visual::color(s,"visual/acervo_fundo",theme.panel),fg=catarina::visual::color(s,"visual/acervo_texto",theme.text),sel=catarina::visual::color(s,"visual/acervo_selecao",theme.selection);
    const auto css=QString("QListWidget{background:%1;color:%2;alternate-background-color:%3;border:1px solid %4;font-size:%5px;font-weight:%6;}QListWidget::item{color:%2;padding:2px 5px;}QListWidget::item:selected{background:%7;color:%8;}")
        .arg(bg,fg,theme.alternate,theme.border).arg(catarina::visual::number(s,"visual/acervo_fonte",12,10,20)).arg(s.value("visual/acervo_negrito",false).toBool()?700:400).arg(sel,catarina::visual::foreground(sel));
    if(fileList_)fileList_->setStyleSheet(css);if(searchResults_)searchResults_->setStyleSheet(css);
    if(previewTime_)previewTime_->setStyleSheet(QString("font-size:11px;color:%1;").arg(fg));
    if(footer_)footer_->setStyleSheet(QString("font-size:11px;color:%1;").arg(fg));
    if(rootScroll_)rootScroll_->setStyleSheet(QString("QWidget{background:%1;color:%2;}").arg(bg,fg));
    if(rootScroll_)for(auto* label:rootScroll_->findChildren<QLabel*>())if(label->property("catalogHeading").toBool())label->setStyleSheet(QString("font-weight:800;font-size:10px;color:%1;margin:0;").arg(catarina::visual::themeId(s)=="original"?QString("#91c0e4"):fg));
    if(search_)search_->setStyleSheet(QString("QLineEdit{background:%1;color:%2;border:1px solid %3;border-radius:4px;}").arg(bg,fg,theme.border));
}
LibraryPanel::~LibraryPanel(){cancelSearch();}
QString LibraryPanel::inheritedIcon(const QString& path) const {
    const auto normalized=QDir::cleanPath(path);const Folder* best=nullptr;
    for(const auto& f:folders_){const auto root=QDir::cleanPath(f.path);if((normalized.compare(root,Qt::CaseInsensitive)==0||normalized.startsWith(root+"/",Qt::CaseInsensitive))&&(!best||root.size()>QDir::cleanPath(best->path).size()))best=&f;}
    if(QFileInfo(path).suffix().compare("txt",Qt::CaseInsensitive)==0)return "txt";
    return best?catarina::icons::readFolder(best->id,best->category):catarina::icons::forCategory(currentCategory_);
}
void LibraryPanel::refreshVisibleIcons(){
    const QSettings s;
    for(auto* list:{fileList_,searchResults_})if(list){
        const bool updates=list->updatesEnabled();list->setUpdatesEnabled(false);
        for(int i=0;i<list->count();++i){auto* item=list->item(i);const auto path=item->data(kPathRole).toString();if(path.isEmpty())continue;
            if(item->data(kTypeRole).toString()=="folder"){item->setIcon(catarina::icons::icon("folder"));continue;}
            const auto custom=catarina::fileprefs::customIcon(path,s);item->setIcon(catarina::icons::icon(custom.isEmpty()?inheritedIcon(path):custom));
        }
        list->setUpdatesEnabled(updates);list->viewport()->update();
    }
}
void LibraryPanel::showAudioMenu(const QPoint& pos,bool searching){
    QString path;
    if(searching){
        auto* item=searchResults_->itemAt(pos);if(!item)return;
        searchResults_->setCurrentItem(item);path=item->data(kPathRole).toString();
    }else{
        auto* item=fileList_->itemAt(pos);if(!item)return;
        fileList_->setCurrentItem(item);
        path=item->data(kPathRole).toString();
    }
    if(QFileInfo(path).isDir()&&isAdmin_){QMenu menu(this);auto* fx=menu.addAction("PROPRIEDADES DA PASTA (VOLUME / TRATAMENTO)...");if(menu.exec(fileList_->viewport()->mapToGlobal(pos))==fx)catarina::fileprefs::editFolderFx(this,path);return;}
    if(!QFileInfo(path).isFile())return;
    QMenu menu(this);
    const bool active=previewActive&&previewActive(path);
    menu.addAction(active?QStringLiteral("■ PARAR PRÉ-ESCUTA"):QStringLiteral("▶ ESCUTAR NA PRÉ-ESCUTA"),this,[this,path]{if(previewAudio)previewAudio(path);});
    if(QFileInfo(path).suffix().compare("txt",Qt::CaseInsensitive)!=0)
        menu.addAction("♫ OUVIR REFRÃO",this,[this,path]{if(playRefrainFor)playRefrainFor(path);});
    if(isAdmin_){
        menu.addAction("◉ EDITAR MARCADORES",this,[this,path]{if(editMarkers)editMarkers(path);});
        if(QFileInfo(path).suffix().compare("txt",Qt::CaseInsensitive)!=0){
            menu.addAction("PROPRIEDADES DO ÁUDIO (VOLUME / TRILHA)...",this,[this,path]{catarina::fileprefs::editBed(this,path);});
            menu.addAction("ÍCONE / IMAGEM DO ÁUDIO...",this,[this,path,searching]{
                QSettings s;const auto k=catarina::fileprefs::key(path)+"icon";
                const auto chosen=catarina::icons::choose(this,s.value(k).toString());if(chosen.isEmpty())return;
                s.setValue(k,chosen);s.sync();refreshVisibleIcons();if(iconsChanged)iconsChanged();
            });
            menu.addAction("RESTAURAR ÍCONE DO ACERVO",this,[this,path,searching]{
                QSettings s;s.remove(catarina::fileprefs::key(path)+"icon");s.sync();refreshVisibleIcons();if(iconsChanged)iconsChanged();
            });
        }
        menu.addSeparator();
        menu.addAction("+ INSERIR NA GRADE",this,[this,path]{if(insertAudio)insertAudio(path);});
        menu.addAction("♫+ INSERIR REFRÃO NA GRADE",this,[this,path]{if(insertRefrainFor)insertRefrainFor(path);});
    }
    const QPoint global=searching?searchResults_->viewport()->mapToGlobal(pos):fileList_->viewport()->mapToGlobal(pos);
    menu.exec(global);
}
void LibraryPanel::populateRoot(){
    rows_.clear();
    while(auto* item=rootLayout_->takeAt(0)){
        if(auto* w=item->widget())delete w;
        delete item;
    }
    QSettings folderPrefs;
    const auto look=FolderLook::read();rootLayout_->setSpacing(look.categoryGap);
    const auto configuredGroups=catarina::librarygroups::groups(folderPrefs);
    QMap<QString,std::vector<const Folder*>> groups;
    for(const auto& f:folders_)if(f.category!="HORA_CERTA"&&(showRead_||f.category!="LEITURA"))
        groups[catarina::librarygroups::label(catarina::librarygroups::assigned(folderPrefs,f.id,f.category,configuredGroups))].push_back(&f);
    // Ordem escolhida pelo operador; pastas A-Z dentro de cada grupo.
    for(auto it=groups.begin();it!=groups.end();++it){
        std::stable_sort(it.value().begin(),it.value().end(),[](const Folder* a,const Folder* b){
            const QString an=fold(a->name),bn=fold(b->name);
            return an==bn?a->id<b->id:an<bn;
        });
    }
    QStringList order;
    for(const auto& group:configuredGroups)if(groups.contains(group)&&!order.contains(group))order.append(group);
    if(groups.contains("SEM GRUPO"))order.append("SEM GRUPO");
    // Comandos nativos nao sao pastas e continuam acessiveis mesmo quando
    // o operador remove ou renomeia o grupo visual COMANDOS.
    const QString commandGroup=configuredGroups.contains("COMANDOS")?QStringLiteral("COMANDOS"):QStringLiteral("COMANDOS DO SISTEMA");
    if((showPause_||showClock_||isAdmin_)&&!order.contains(commandGroup)){
        const int position=configuredGroups.indexOf(commandGroup);
        int insertAt=0;
        if(position>=0)for(const auto& title:order)if(configuredGroups.indexOf(title)>=0&&configuredGroups.indexOf(title)<position)++insertAt;
        order.insert(insertAt,commandGroup);
    }
    // A LEITURA/TXT padrao vem de refreshRegistrations, que respeita a
    // opcao individual Mostrar/Ocultar. Nao recriar pasta oculta aqui.
    int count=0;
    for(const auto& title:order){
        auto* heading=new QLabel(title,rootScroll_);
        heading->setWordWrap(true);
        heading->setTextFormat(Qt::PlainText);
        heading->setMinimumHeight(0);heading->setVisible(look.headings);
        heading->setProperty("catalogHeading",true);
        const auto theme=catarina::visual::base(folderPrefs);
        heading->setStyleSheet(QString("font-weight:800;font-size:10px;color:%1;margin:0;").arg(catarina::visual::themeId(folderPrefs)=="original"?QString("#91c0e4"):catarina::visual::color(folderPrefs,"visual/acervo_texto",theme.text)));
        rootLayout_->addWidget(heading);
        auto* list=new FolderRow(rootScroll_);
        list->setDragEnabled(isAdmin_);
        if(title==commandGroup){
            if(isAdmin_){auto* stream=new QListWidgetItem(catarina::icons::icon("radio"),"STREAMING",list);
                stream->setData(kTypeRole,"stream");stream->setToolTip("Duplo clique ou botão direito: cadastrar/editar fontes. Arraste uma fonte cadastrada para a GRADE ou MAPA.");
                stream->setFlags(stream->flags()|Qt::ItemIsDragEnabled);
                for(const auto& u:catarina::streamsources::urls(folderPrefs)){
                    auto* source=new QListWidgetItem(catarina::icons::icon("radio"),catarina::streamsources::name(folderPrefs,u),list);
                    source->setData(kTypeRole,"stream-source");source->setData(kPathRole,u);
                    source->setToolTip(QString("Fonte salva • %1 min. Duplo clique para editar; arraste para programar.").arg(catarina::streamsources::minutes(folderPrefs,u)));
                    source->setFlags(source->flags()|Qt::ItemIsDragEnabled);
                }}

            if(showPause_){auto* pause=new QListWidgetItem(catarina::icons::icon("pause"),"PAUSA",list);
            pause->setData(kTypeRole,"pause");
            if(isAdmin_)pause->setFlags(pause->flags()|Qt::ItemIsDragEnabled);
            }
            if(showClock_){auto* clock=new QListWidgetItem(catarina::icons::icon("clock"),"HORA CERTA",list);
            clock->setData(kTypeRole,"clock");clock->setData(kPathRole,"HORA_CERTA");
            clock->setToolTip("COMANDO DINAMICO: arraste para a GRADE, sem janela. Voz do programa ou sorteio. Anuncia a hora real ao entrar no AR. "
                "Precisa de pelo menos 1 banco de voz com HORA_XX/MIN_YY ou HXX/MYY em Ajustes > Acervo. "
                "Nao e uma segunda pasta de audios.");
            if(isAdmin_)clock->setFlags(clock->flags()|Qt::ItemIsDragEnabled);
            for(const auto& bank:clockBanks_){
                auto* tile=new QListWidgetItem(catarina::icons::icon("clock"),bank.name+" ["+bank.code+"]",list);
                tile->setData(kTypeRole,"clock");tile->setData(kPathRole,bank.code);
                tile->setToolTip("Hora Certa: "+bank.code+" — banco "+bank.path);
                if(isAdmin_)tile->setFlags(tile->flags()|Qt::ItemIsDragEnabled);
            }
            }
        }
        for(const auto* f:groups.value(title)){
            const auto key=catarina::icons::readFolder(f->id,f->category);
            const QString prefix="biblioteca/pastas/"+f->id+"/";
            QIcon displayIcon=catarina::icons::icon(key);
            if(folderPrefs.value(prefix+"modo","padrao").toString()=="compacto"){
                // O mesmo grid mantém as áreas de toque e arrastar; só o ícone é reduzido.
                QPixmap tile(49,49);tile.fill(Qt::transparent);
                QPainter painter(&tile);
                painter.drawPixmap(7,7,displayIcon.pixmap(35,35));painter.end();
                displayIcon=QIcon(tile);
            }
            const QString displayName=f->name;
            auto* item=new QListWidgetItem(displayIcon,displayName,list);
            const QColor accent(folderPrefs.value(prefix+"cor").toString());
            if(accent.isValid())item->setForeground(accent);
            item->setData(kPathRole,f->path);item->setData(kTypeRole,"folder");
            item->setToolTip(displayName+"\n"+f->path);
            if(isAdmin_)item->setFlags(item->flags()|Qt::ItemIsDragEnabled);
            if(!f->present)item->setForeground(QColor("#d3a4a4"));
            ++count;
        }
        list->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(list,&QWidget::customContextMenuRequested,this,[this,list](const QPoint& pos){
            auto* item=list->itemAt(pos);if(!isAdmin_||!item)return;
            const auto kind=item->data(kTypeRole).toString();
            if(kind=="stream"||kind=="stream-source"){
                const auto url=item->data(kPathRole).toString();QMenu menu(this);auto* configure=menu.addAction("CONFIGURAR RETRANSMISSÃO...");
                QAction* copy=nullptr;if(kind=="stream-source")copy=menu.addAction("COPIAR COMANDO PARA GRADE SEMANAL");
                auto* chosen=menu.exec(list->viewport()->mapToGlobal(pos));
                if(chosen==configure&&configureStreamingSource)configureStreamingSource(url);
                else if(copy&&chosen==copy){const QSettings s;catarina::Item source{"","@STREAMING",catarina::streamsources::name(s,url).toStdString(),url.toStdString(),catarina::ItemType::Other,catarina::streamsources::minutes(s,url)*60};
                    const auto token=catarina::streaming::token(source);if(!token.empty()){QApplication::clipboard()->setText(QString::fromStdString(token));footer_->setText("Comando copiado. Cole no bloco FIXO do modelo semanal.");}}
                return;
            }
            if(kind!="folder")return;
            const auto path=item->data(kPathRole).toString();QString id,category;for(const auto& f:folders_)if(f.path==path){id=f.id;category=f.category;break;}if(id.isEmpty())return;
            QMenu menu(this);auto* icon=menu.addAction("ÍCONE / IMAGEM DA PASTA...");auto* reset=menu.addAction("RESTAURAR ÍCONE DA CATEGORIA");auto* fx=menu.addAction("PROPRIEDADES DA PASTA (VOLUME / TRATAMENTO)...");
            const auto selected=menu.exec(list->viewport()->mapToGlobal(pos));if(selected==icon){const auto chosen=catarina::icons::choose(this,catarina::icons::readFolder(id,category));if(!chosen.isEmpty()){catarina::icons::saveFolder(id,chosen);QTimer::singleShot(0,this,[this]{refreshRegistrations(true);if(iconsChanged)iconsChanged();});}}
            else if(selected==reset){const auto chosen=catarina::icons::forCategory(category);catarina::icons::saveFolder(id,chosen);QTimer::singleShot(0,this,[this]{refreshRegistrations(true);if(iconsChanged)iconsChanged();});}
            else if(selected==fx)catarina::fileprefs::editFolderFx(this,path);
        });
        connect(list,&QListWidget::itemDoubleClicked,this,[this](QListWidgetItem* item){
            if(item->data(kTypeRole).toString()=="folder")openFolder(item->data(kPathRole).toString());
            else if(isAdmin_&&item->data(kTypeRole).toString()=="pause"&&insertPause)insertPause();
            else if(isAdmin_&&item->data(kTypeRole).toString()=="clock"&&insertHoraCerta)insertHoraCerta(item->data(kPathRole).toString());
            else if(isAdmin_&&(item->data(kTypeRole).toString()=="stream"||item->data(kTypeRole).toString()=="stream-source")&&configureStreamingSource)configureStreamingSource(item->data(kPathRole).toString());
        });
        list->clearSelection(); // Nenhuma pasta pré-selecionada ao montar a raiz.
        list->viewport()->installEventFilter(this);
        rootLayout_->addWidget(list);rows_.push_back(list);
    }
    // Exclusividade REAL entre todas as categorias e COMANDOS: cada faixa
    // tem sua QListWidget, mas so existe UMA pasta selecionada na Biblioteca.
    for(auto* activeRow:rows_){
        connect(activeRow,&QListWidget::itemSelectionChanged,this,[this,activeRow]{
            if(activeRow->selectedItems().isEmpty())return;
            for(auto* other:rows_){
                if(!other||other==activeRow)continue;
                QSignalBlocker guard(other);
                other->clearSelection();
                other->setCurrentRow(-1);
            }
        });
    }
    resizeFolderRows();
    if(appearancePreview_)appearancePreview_();
    footer_->setText(QString("%1 pastas • Arraste uma pasta para sortear na GRADE").arg(count));
}
void LibraryPanel::editFolderAppearance(){
    const FolderLook original=FolderLook::read();FolderLook editing=original;
    // Dialogo nao modal: as pastas reais ficam visiveis durante o ajuste.
    if(auto* open=findChild<QDialog*>("catarinaAcervoAppearance")){open->raise();open->activateWindow();return;}
    auto* d=new QDialog(this);d->setObjectName("catarinaAcervoAppearance");d->setWindowTitle("Aparência do Acervo");d->setAttribute(Qt::WA_DeleteOnClose);d->resize(420,650);
    auto state=std::make_shared<FolderLook>(editing);
    auto apply=[this](const FolderLook& look){
        rootLayout_->setSpacing(look.categoryGap);const int available=rootScroll_->viewport()->width();
        for(auto* row:rows_)if(row)static_cast<FolderRow*>(row)->setLook(look,available);
        for(int i=0;i<rootLayout_->count();++i)if(auto* w=rootLayout_->itemAt(i)->widget();w&&w->property("catalogHeading").toBool())w->setVisible(look.headings);
    };
    auto* outer=new QVBoxLayout(d);auto* note=new QLabel("Ajustes imediatos nas pastas. Altura 0 = automática. Colunas 0 = automático. Títulos sempre completos; a altura cresce se necessário.",d);note->setWordWrap(true);outer->addWidget(note);
    auto* sc=new QScrollArea(d);sc->setWidgetResizable(true);auto* page=new QWidget(sc);auto* form=new QFormLayout(page);sc->setWidget(page);outer->addWidget(sc,1);
    auto* preset=new QComboBox(page);preset->addItems({"Personalizado","Compacto","Ultra compacto","Grande"});form->addRow("Modelo",preset);
    using Field=int FolderLook::*;QList<QPair<QSpinBox*,Field>> spins;
    auto num=[&](const QString& label,Field field,int lo,int hi){auto* w=new QSpinBox(page);w->setRange(lo,hi);w->setValue((*state).*field);form->addRow(label,w);spins.append({w,field});connect(w,qOverload<int>(&QSpinBox::valueChanged),d,[state,field,apply,preset](int v){(*state).*field=v;QSignalBlocker b(preset);preset->setCurrentIndex(0);apply(*state);});};
    num("Ícone (px)",&FolderLook::icon,12,100);num("Largura de referência (px)",&FolderLook::width,45,320);num("Altura mínima (px)",&FolderLook::height,0,300);num("Fonte (px)",&FolderLook::font,8,28);num("Entre linhas (px)",&FolderLook::lineGap,0,12);num("Espaço horizontal (px)",&FolderLook::gapX,0,40);num("Espaço vertical (px)",&FolderLook::gapY,0,40);num("Margem interna (px)",&FolderLook::pad,0,24);num("Ícone / título (px)",&FolderLook::textGap,0,24);num("Contorno (px)",&FolderLook::border,0,6);num("Arredondamento (px)",&FolderLook::radius,0,24);num("Distância entre categorias (px)",&FolderLook::categoryGap,0,30);num("Colunas (0 = automático)",&FolderLook::columns,0,20);
    using Flag=bool FolderLook::*;QList<QPair<QCheckBox*,Flag>> checks;
    auto flag=[&](const QString& label,Flag field){auto* w=new QCheckBox(page);w->setChecked((*state).*field);form->addRow(label,w);checks.append({w,field});connect(w,&QCheckBox::toggled,d,[state,field,apply,preset](bool v){(*state).*field=v;QSignalBlocker b(preset);preset->setCurrentIndex(0);apply(*state);});};
    flag("Negrito",&FolderLook::bold);flag("Ícone ao lado do título",&FolderLook::side);flag("Mostrar categorias",&FolderLook::headings);
    using Color=QString FolderLook::*;QList<QPair<QPushButton*,Color>> colors;
    auto swatch=[](QPushButton* w,const QString& c){w->setText(c);w->setStyleSheet(QString("background:%1;color:%2;").arg(c,QColor(c).lightness()<128?"white":"black"));};
    auto color=[&](const QString& label,Color field){auto* w=new QPushButton(page);swatch(w,(*state).*field);form->addRow(label,w);colors.append({w,field});connect(w,&QPushButton::clicked,d,[d,w,state,field,apply,swatch,preset]{const auto c=QColorDialog::getColor(QColor((*state).*field),d,"Escolher cor");if(!c.isValid())return;(*state).*field=c.name();swatch(w,c.name());QSignalBlocker b(preset);preset->setCurrentIndex(0);apply(*state);});};
    color("Fundo",&FolderLook::background);color("Texto",&FolderLook::text);color("Cor do contorno",&FolderLook::outline);color("Seleção",&FolderLook::selected);color("Mouse sobre a pasta",&FolderLook::hover);
    auto load=[state,spins,checks,colors,swatch,apply](const FolderLook& look){*state=look;for(const auto& pair:spins){QSignalBlocker b(pair.first);pair.first->setValue(look.*pair.second);}for(const auto& pair:checks){QSignalBlocker b(pair.first);pair.first->setChecked(look.*pair.second);}for(const auto& pair:colors)swatch(pair.first,look.*pair.second);apply(look);};
    connect(preset,qOverload<int>(&QComboBox::currentIndexChanged),d,[load](int idx){if(idx==0)return;FolderLook l;if(idx==2){l.icon=30;l.width=78;l.font=10;l.pad=1;l.gapX=l.gapY=l.textGap=0;l.radius=2;}if(idx==3){l.icon=56;l.width=138;l.font=15;l.pad=5;l.gapX=l.gapY=3;}load(l);});
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel|QDialogButtonBox::RestoreDefaults,d);buttons->button(QDialogButtonBox::Save)->setText("SALVAR COMO PADRÃO");buttons->button(QDialogButtonBox::Cancel)->setText("CANCELAR");buttons->button(QDialogButtonBox::RestoreDefaults)->setText("RESTAURAR");outer->addWidget(buttons);
    connect(buttons->button(QDialogButtonBox::RestoreDefaults),&QPushButton::clicked,d,[load,preset]{load(FolderLook{});QSignalBlocker b(preset);preset->setCurrentIndex(1);});
    connect(buttons,&QDialogButtonBox::accepted,d,[state,d]{state->save();d->accept();});connect(buttons,&QDialogButtonBox::rejected,d,&QDialog::reject);connect(d,&QDialog::rejected,this,[apply,original]{apply(original);});
    if(currentFolder_.isEmpty()&&search_->text().isEmpty())stack_->setCurrentWidget(rootScroll_);
    appearancePreview_=[apply,state]{apply(*state);};
    connect(d,&QDialog::finished,this,[this](int){appearancePreview_={};});
    d->show();
}
void LibraryPanel::resizeFolderRows(){
    const int available=rootScroll_?rootScroll_->viewport()->width():width();
    for(auto* row:rows_)if(row)static_cast<FolderRow*>(row)->fit(available);
}
void LibraryPanel::resizeEvent(QResizeEvent* event){
    QWidget::resizeEvent(event);
    QTimer::singleShot(0,this,[this]{resizeFolderRows();});
}
bool LibraryPanel::eventFilter(QObject* object,QEvent* event){
    if(event->type()==QEvent::MouseButtonDblClick){
        const auto* mouse=static_cast<QMouseEvent*>(event);
        if(object==fileList_->viewport()){
            if(!fileList_->itemAt(mouse->pos())){showRoot();return true;}
        }else if(object==searchResults_->viewport()){
            if(!searchResults_->itemAt(mouse->pos())){showRoot();return true;}
        }else if(object==rootScroll_->widget()||object==rootScroll_->viewport()){
            showRoot();return true;
        }else for(auto* row:rows_){
            if(row&&object==row->viewport()&&!row->itemAt(mouse->pos())){
                showRoot();return true;
            }
        }
    }
    if(event->type()==QEvent::Resize && object==rootScroll_->viewport()){
        QTimer::singleShot(0,this,[this]{resizeFolderRows();});
    }
    return QWidget::eventFilter(object,event);
}
void LibraryPanel::autoRegisterNewAudio(){
    // Never compete with the operator's catalog dialog, or overlap scans.
    const auto* modal=QApplication::activeModalWidget();
    if(autoCatalogRunning_||(modal&&modal->objectName()!="catarinaTxtPreview101"))return;
    struct Result {
        catarina::catalog::CatalogSnapshot base;
        catarina::catalog::Catalog catalog;
        QHash<QString,QDateTime> modified;
        bool ok=false,changed=false;
    };
    const auto catalogPath=catalogDataFile(),foldersPath=registeredFoldersFile();
    const auto previous=autoCatalogFolderModified_;
    const auto generation=autoCatalogGeneration_;
    autoCatalogRunning_=true;
    footer_->setText("ACERVO: indexação em segundo plano — operação disponível.");
    auto* watcher=new QFutureWatcher<std::shared_ptr<Result>>(this);
    connect(watcher,&QFutureWatcherBase::finished,this,[this,watcher,catalogPath,foldersPath,generation]{
        autoCatalogRunning_=false;
        std::shared_ptr<Result> out;
        try{out=watcher->result();}catch(...){watcher->deleteLater();return;}
        watcher->deleteLater();
        const auto* modal=QApplication::activeModalWidget();
        if(!out||!out->ok||generation!=autoCatalogGeneration_||(modal&&modal->objectName()!="catarinaTxtPreview101"))return;
        if(!out->base.unchanged(catalogPath,foldersPath))return;
        std::string error;
        if(out->changed&&!out->catalog.save(catalogPath,error))return;
        autoCatalogFolderModified_=out->modified;
        if(out->changed)footer_->setText("ACERVO: novos áudios cadastrados automaticamente.");
        else footer_->setText("ACERVO: conferência automática concluída.");
    });
    watcher->setFuture(QtConcurrent::run([catalogPath,foldersPath,previous]{
        auto out=std::make_shared<Result>();
        try {
        out->base=catarina::catalog::CatalogSnapshot::read(catalogPath,foldersPath);
        if(!out->base.valid())return out;
        out->modified=previous;
    catarina::catalog::FolderRegistry registry;
    std::string error;
    if(!registry.load(foldersPath,error))return out;
    auto& catalog=out->catalog;
    if(!catalog.load(catalogPath,error))return out;
    if(!out->base.unchanged(catalogPath,foldersPath))return out;
    bool changed=false;
    for(const auto& f:registry.folders()){
        const QString folder=QDir::cleanPath(QString::fromUtf8(f.path.data(),static_cast<qsizetype>(f.path.size())));
        const QFileInfo dirInfo(folder);
        if(!dirInfo.isDir())continue;
        const auto modified=dirInfo.lastModified();
        if(out->modified.contains(folder) && out->modified.value(folder)==modified)continue;
        const auto result=catalog.scanRegistered(f,&registry,false,true);
        changed |= result.newRecords>0 || result.movedFiles>0 || result.transferred>0;
        // Se ha copia recente/erro, a pasta volta a ser examinada. As outras
        // tambem sao processadas, sem ficar presas na primeira pasta incompleta.
        if(!result.uncatalogued && result.warnings.empty())out->modified.insert(folder,modified);
    }
        out->changed=changed;out->ok=true;
        }catch(...){out->ok=false;}
        return out;
    }));
}

void LibraryPanel::setUserPermissions(bool isAdmin,const QStringList& allowedFolders,bool showPause,bool showClock,bool showRead,bool allowRead,bool showPreview){
    showPause_=showPause;showClock_=showClock;showRead_=showRead;allowRead_=allowRead;
    for(auto* control:previewControls_)control->setVisible(showPreview && control!=previewTitle_);
    isAdmin_=isAdmin;
    for(auto* b:commandTiles_)if(b->property("commandId").toString()=="refrainAdd"||b->property("commandId").toString()=="markers")b->setEnabled(isAdmin_);
    allowedFolderIds_=allowedFolders;
    cancelSearch();stopDurationProbe();
    currentFolder_.clear();currentCategory_.clear();watchOpenFolder();search_->clear();
    stack_->setCurrentWidget(rootScroll_);
    fileList_->clear();searchResults_->clear();
    fileList_->setDragEnabled(isAdmin_);
    searchResults_->setDragEnabled(isAdmin_);
    refreshRegistrations(true);
}

void LibraryPanel::refreshRegistrations(bool force){
    if(force){autoCatalogFolderModified_.clear();++autoCatalogGeneration_;QTimer::singleShot(500,this,[this]{autoRegisterNewAudio();});}
#ifdef _WIN32
    const QFileInfo src(QString::fromStdWString(registeredFoldersFile().wstring()));
#else
    const auto bytes=registeredFoldersFile().u8string();
    const QFileInfo src(QString::fromUtf8(reinterpret_cast<const char*>(bytes.data()),static_cast<qsizetype>(bytes.size())));
#endif
    if(!force&&src.exists()==lastRegistryExists_&&src.lastModified()==lastRegistryModified_)return;
    catarina::catalog::FolderRegistry registry;std::string error;
    if(!registry.load(registeredFoldersFile(),error)){
        footer_->setText("Cadastro protegido: "+QString::fromStdString(error));return;
    }
    lastRegistryExists_=src.exists();lastRegistryModified_=src.lastModified();
    folders_.clear();clockBanks_.clear();
    const auto hidden=QSettings().value("biblioteca/ocultas").toStringList();
    for(const auto& entry:registry.folders()){
        Folder f;f.id=QString::fromStdString(entry.id);
        if(hidden.contains(f.id))continue;
        if(!isAdmin_ && !allowedFolderIds_.contains(f.id))continue;
        f.code=QString::fromStdString(entry.code);
        f.category=QString::fromStdString(entry.category);
        if(!allowRead_&&f.category=="LEITURA")continue;
        f.path=QString::fromUtf8(entry.path.data(),static_cast<qsizetype>(entry.path.size()));
        f.name=QSettings().value("biblioteca/pastas/"+f.id+"/nome").toString().trimmed();
        if(f.name.isEmpty())f.name=QFileInfo(f.path).fileName();
        if(f.name.isEmpty())f.name=f.code;
        if(f.category=="HORA_CERTA"){clockBanks_.push_back(std::move(f));continue;}
        f.present=QFileInfo(f.path).isDir();folders_.push_back(std::move(f));
    }
    // LEITURA/TXT participa da busca global mesmo sem cadastro manual.
    const QString txt=leituraTxtFolder();
    const bool registeredTxt=std::any_of(registry.folders().cbegin(),registry.folders().cend(),
        [&](const catarina::catalog::FolderEntry& f){
            return QDir::cleanPath(QString::fromUtf8(f.path.data(),static_cast<qsizetype>(f.path.size())))
                .compare(QDir::cleanPath(txt),Qt::CaseInsensitive)==0;
        });
    if(allowRead_&&!registeredTxt&&!hidden.contains("LEITURA_TXT_PADRAO") &&
       (isAdmin_||allowedFolderIds_.contains("LEITURA_TXT_PADRAO"))){
        Folder f;f.id="LEITURA_TXT_PADRAO";f.code="";f.category="LEITURA";
        f.path=txt;f.name="LEITURA / TXT";
        QDir().mkpath(txt);f.present=QFileInfo(txt).isDir();folders_.push_back(std::move(f));
    }
    if(currentFolder_.isEmpty()){populateRoot();queueSearch();}
    else if(!QFileInfo(currentFolder_).isDir())footer_->setText("Pasta indisponível; cadastro preservado.");
    if(force)refreshVisibleIcons();
}
void LibraryPanel::populateFolder(){
    fileList_->clear();
    const QDir dir(currentFolder_);
    applyFolderSnapshot(dir.entryInfoList(QDir::Dirs|QDir::NoDotAndDotDot|QDir::Readable,QDir::Name|QDir::IgnoreCase),
                        catarina::libraryui::folderAudioFiles(currentFolder_),true);
    fileList_->clearSelection();fileList_->setCurrentRow(-1);
}
void LibraryPanel::watchOpenFolder(){
    ++openFolderGeneration_;openFolderDebounce_->stop();
    const auto previous=openFolderWatcher_->directories();
    if(!previous.isEmpty())openFolderWatcher_->removePaths(previous);
    if(!currentFolder_.isEmpty())openFolderWatcher_->addPath(currentFolder_);
}
void LibraryPanel::refreshOpenFolder(){
    if(currentFolder_.isEmpty()||stack_->currentWidget()!=fileList_||openFolderScanRunning_)return;
    if(QApplication::activeModalWidget()||QApplication::mouseButtons()!=Qt::NoButton){openFolderDebounce_->start();return;}
    struct Snapshot {QFileInfoList dirs,files;bool ok=false;};
    const auto path=currentFolder_;const auto generation=openFolderGeneration_;
    openFolderScanRunning_=true;
    auto* watcher=new QFutureWatcher<Snapshot>(this);
    connect(watcher,&QFutureWatcherBase::finished,this,[this,watcher,path,generation]{
        openFolderScanRunning_=false;Snapshot snap;
        try{snap=watcher->result();}catch(...){watcher->deleteLater();return;}
        watcher->deleteLater();
        if(generation!=openFolderGeneration_||path!=currentFolder_||stack_->currentWidget()!=fileList_)return;
        if(QApplication::activeModalWidget()||QApplication::mouseButtons()!=Qt::NoButton){openFolderDebounce_->start();return;}
        if(!snap.ok){footer_->setText("Pasta indisponível; aguardando reconexão.");return;}
        if(!openFolderWatcher_->directories().contains(path))openFolderWatcher_->addPath(path);
        applyFolderSnapshot(snap.dirs,snap.files);
    });
    watcher->setFuture(QtConcurrent::run([path]{
        Snapshot snap;const QFileInfo info(path);if(!info.isDir()||!info.isReadable())return snap;
        const QDir dir(path);
        snap.dirs=dir.entryInfoList(QDir::Dirs|QDir::NoDotAndDotDot|QDir::Readable,QDir::Name|QDir::IgnoreCase);
        snap.files=catarina::libraryui::folderAudioFiles(path);
        snap.ok=QFileInfo(path).isDir();return snap;
    }));
}
void LibraryPanel::applyFolderSnapshot(const QFileInfoList& subfolders,const QFileInfoList& files,bool initial){
    auto* list=fileList_;const auto selected=list->currentItem()?list->currentItem()->data(kPathRole).toString():QString();
    const auto scroll=list->verticalScrollBar()->value();
    QSet<QString> wanted;for(const auto& f:subfolders)wanted.insert(f.absoluteFilePath());for(const auto& f:files)wanted.insert(f.absoluteFilePath());
    if(wanted.isEmpty()&&list->count()==1&&list->item(0)->data(kPathRole).toString().isEmpty()){if(footer_->text().startsWith("Pasta indisponível"))filterFolderItems(search_->text());return;}
    bool changed=false,audioChanged=false;
    const QSignalBlocker blocker(list);
    list->setUpdatesEnabled(false);
    QHash<QString,QListWidgetItem*> existing;
    for(int i=list->count()-1;i>=0;--i){
        auto* item=list->item(i);const auto path=item->data(kPathRole).toString();
        if(path.isEmpty()||!wanted.contains(path)){
            if(item->data(kTypeRole).toString()=="file"){durationCache_.remove(path);openFolderChangedAudio_.remove(path);audioChanged=true;}
            delete list->takeItem(i);changed=true;
        }else existing.insert(path,item);
    }
    const QSettings itemPrefs;const auto inherited=inheritedIcon(currentFolder_);
    int row=0;
    auto update=[&](const QFileInfo& f,bool folder){
        const auto path=f.absoluteFilePath();auto* item=existing.value(path,nullptr);
        const auto stamp=folder?QString():QString::number(f.size())+":"+QString::number(f.lastModified().toMSecsSinceEpoch());
        if(!item){
            const auto baseIcon=folder?QStringLiteral("folder"):(f.suffix().compare("txt",Qt::CaseInsensitive)==0?QStringLiteral("txt"):inherited);
            const auto custom=folder?QString():catarina::fileprefs::customIcon(path,itemPrefs);
            item=new QListWidgetItem(catarina::icons::icon(custom.isEmpty()?baseIcon:custom),folder?f.fileName():formatName(path,currentCategory_));
            item->setData(kPathRole,path);item->setData(kTypeRole,folder?"folder":"file");item->setData(kFoldedNameRole,fold(f.fileName()));item->setToolTip(path);item->setData(kFileStampRole,stamp);
            list->insertItem(row,item);changed=true;if(!folder){audioChanged=true;durationCache_.remove(path);if(!initial&&(openFolderChangedAudio_.contains(path)||openFolderChangedAudio_.size()<256))openFolderChangedAudio_.insert(path,stamp);}
        }else{
            if(!folder&&item->data(kFileStampRole).toString()!=stamp){item->setData(kFileStampRole,stamp);durationCache_.remove(path);audioChanged=true;changed=true;if(!initial&&(openFolderChangedAudio_.contains(path)||openFolderChangedAudio_.size()<256))openFolderChangedAudio_.insert(path,stamp);}
            const int previous=list->row(item);if(previous!=row){list->insertItem(row,list->takeItem(previous));changed=true;}
        }
        ++row;
    };
    for(const auto& f:subfolders)update(f,true);for(const auto& f:files)update(f,false);
    if(list->count()==0){auto* empty=new QListWidgetItem("Nenhum arquivo de áudio ou TXT nesta pasta",list);empty->setFlags(Qt::NoItemFlags);}
    if(audioChanged){stopDurationProbe();if(!openFolderChangedAudio_.isEmpty())openFolderFxDebounce_->start();}
    list->setUpdatesEnabled(true);
    if(changed||wanted.isEmpty()||footer_->text().startsWith("Pasta indisponível")){
        filterFolderItems(search_->text());
        if(!selected.isEmpty())for(int i=0;i<list->count();++i)if(list->item(i)->data(kPathRole).toString()==selected){list->setCurrentItem(list->item(i));break;}
        list->verticalScrollBar()->setValue(scroll);
    }
}
void LibraryPanel::filterFolderItems(const QString& term){
    if(currentFolder_.isEmpty())return;
    const QString pattern=fold(term.trimmed());
    int visibleFiles=0;
    int visibleFolders=0;
    const bool updates=fileList_->updatesEnabled();
    fileList_->setUpdatesEnabled(false);
    for(int i=0;i<fileList_->count();++i){
        auto* item=fileList_->item(i);
        const QString type=item->data(kTypeRole).toString();
        if(type.isEmpty())continue; // Linha de pasta realmente vazia.
        const bool match=pattern.isEmpty()||item->data(kFoldedNameRole).toString().contains(pattern);
        if(item->isHidden()==match)item->setHidden(!match);
        if(match){if(type=="file")++visibleFiles;else if(type=="folder")++visibleFolders;}
    }
    fileList_->setUpdatesEnabled(updates);
    if(pattern.isEmpty()){
        if(visibleFiles==0&&visibleFolders==0){
            footer_->setText("Nenhum áudio nesta pasta: "+currentFolder_);
        }else{
            footer_->setText(QString("%1 áudio(s)/TXT • %2 subpasta(s) • 2 cliques no vazio: raiz • Direito: marcadores/pré-escuta")
                .arg(visibleFiles).arg(visibleFolders));
        }
    }else{
        footer_->setText(QString("%1 arquivo(s) e %2 subpasta(s) encontrados nesta pasta")
            .arg(visibleFiles).arg(visibleFolders));
    }
    if(showDurations_)durationDebounce_->start();
}
void LibraryPanel::openFolder(const QString& path){
    // Nao permitir navegar para caminhos ocultos apos troca de usuario.
    if(!isAdmin_){
        bool allowed=false;
        for(const auto& entry:folders_){
            const QString base=QDir::cleanPath(entry.path);
            const QString requested=QDir::cleanPath(path);
            if(requested.compare(base,Qt::CaseInsensitive)==0 ||
               requested.startsWith(base+"/",Qt::CaseInsensitive)){allowed=true;break;}
        }
        if(!allowed)return;
    }
    if(!QFileInfo(path).isDir()){
        QMessageBox::warning(this,"Pasta indisponível","Não foi possível abrir:\n"+path);return;
    }
    cancelSearch();stopDurationProbe();currentFolder_=QDir::cleanPath(path);
    currentCategory_.clear();
    for(const auto& f:folders_){
        const QString candidate=QDir::cleanPath(f.path);
        if(currentFolder_.compare(candidate,Qt::CaseInsensitive)==0||
           currentFolder_.startsWith(candidate+"/",Qt::CaseInsensitive)){
            currentCategory_=f.category;break;
        }
    }
    if(currentFolder_.compare(QDir::cleanPath(leituraTxtFolder()),Qt::CaseInsensitive)==0)
        currentCategory_="LEITURA";
    search_->clear();
    populateFolder();
    stack_->setCurrentWidget(fileList_);
    watchOpenFolder();
    // A lista foi preenchida ainda invisivel no QStackedWidget: sincronizar
    // geometria e repaint apos ela passar a ser a pagina ativa.
    QTimer::singleShot(0,fileList_,[list=fileList_]{
        list->doItemsLayout();
        list->viewport()->update();
    });
}
void LibraryPanel::showRoot(){
    cancelSearch();stopDurationProbe();currentFolder_.clear();currentCategory_.clear();watchOpenFolder();
    search_->clear();
    stack_->setCurrentWidget(rootScroll_);
    fileList_->clear();searchResults_->clear();populateRoot();
}
QString LibraryPanel::selectedAudioPath()const{
    if(stack_->currentWidget()==searchResults_){
        auto* item=searchResults_->currentItem();
        const auto path=item?item->data(kPathRole).toString():QString();
        return QFileInfo(path).isFile()?path:QString();
    }
    if(currentFolder_.isEmpty())return {};
    const auto* item=fileList_->currentItem();
    if(!item||item->data(kTypeRole).toString()!="file")return {};
    const QString path=item->data(kPathRole).toString();
    return QFileInfo(path).isFile()?path:QString();
}
void LibraryPanel::insertSelected(){
    const auto file=selectedAudioPath();if(!file.isEmpty()&&insertAudio)insertAudio(file);
}
void LibraryPanel::queueSearch(){
    cancelSearch();
    if(!currentFolder_.isEmpty())return;
    const auto typed=search_->text().trimmed();
    if(typed.isEmpty()){stopDurationProbe();stack_->setCurrentWidget(rootScroll_);searchResults_->clear();return;}
    stack_->setCurrentWidget(searchResults_);searchResults_->clear();
    footer_->setText("Buscando em todas as pastas...");searchDebounce_->start(200);
}
void LibraryPanel::cancelSearch(){
    if(searchDebounce_)searchDebounce_->stop();
    if(searchTimer_)searchTimer_->stop();
    delete searchIter_;searchIter_=nullptr;
}
void LibraryPanel::searchStep(){
    QElapsedTimer budget;budget.start();
    int visits=0;
    while(visits<200&&(visits==0||budget.elapsed()<8)){
        if(!searchIter_){
            if(searchFolderIndex_>=static_cast<int>(folders_.size())){
                searchTimer_->stop();footer_->setText(QString("%1 áudios encontrados").arg(searchMatches_));
                if(showDurations_)queueDurations();return;
            }
            ++visits;
            const auto& folder=folders_[static_cast<std::size_t>(searchFolderIndex_++)];
            if((!showRead_&&folder.category=="LEITURA")||!QFileInfo(folder.path).isDir())continue;
            searchIter_=new QDirIterator(folder.path,kAudioFilters,QDir::Files|QDir::Readable|QDir::NoDotAndDotDot);
        }
        if(!searchIter_->hasNext()){
            delete searchIter_;searchIter_=nullptr;continue;
        }
        const QString file=searchIter_->next();++visits;
        if(!fold(QFileInfo(file).fileName()).contains(searchTerm_))continue;
        const auto& folder=folders_[static_cast<std::size_t>(searchFolderIndex_-1)];
        const auto custom=catarina::fileprefs::customIcon(file,QSettings{});
        auto* item=new QListWidgetItem(catarina::icons::icon(custom.isEmpty()?inheritedIcon(file):custom),
            formatName(file,folder.category),searchResults_);
        item->setData(kPathRole,file);item->setToolTip(file);
        ++searchMatches_;
        if(searchMatches_>=3000){
            searchTimer_->stop();delete searchIter_;searchIter_=nullptr;
            footer_->setText("3.000 resultados exibidos. Refine a pesquisa.");
            if(showDurations_)queueDurations();return;
        }
    }
}
QString LibraryPanel::durationText(const QString& path)const{
    if(!showDurations_||path.isEmpty())return {};
    const auto* found=durationCache_.object(path);
    return found?timeString(*found):QStringLiteral("--:--");
}
void LibraryPanel::stopDurationProbe(){
    durationQueue_.clear();durationCurrent_.clear();durationRunning_=false;
    durationTimeout_->stop();durationProbe_->stop();durationProbe_->setSource(QUrl());
}
void LibraryPanel::queueDurations(){
    stopDurationProbe();if(!showDurations_)return;
    QStringList targets;
    if(stack_->currentWidget()==searchResults_){
        for(int i=0;i<std::min(searchResults_->count(),120);++i)
            targets<<searchResults_->item(i)->data(kPathRole).toString();
    }else if(!currentFolder_.isEmpty()){
        const int count=fileList_->count();
        const auto idx=fileList_->indexAt(QPoint(8,8));
        const int initial=idx.isValid()?std::max(0,idx.row()):0;
        for(int i=initial;i<std::min(initial+120,count);++i){
            const auto* item=fileList_->item(i);
            if(item&&!item->isHidden()&&item->data(kTypeRole).toString()=="file")
                targets<<item->data(kPathRole).toString();
        }
    }
    QSettings pref;
    for(const auto& file:targets){
        if(durationCache_.object(file))continue;
        const auto saved=pref.value(cacheKey(file));
        if(saved.isValid()&&saved.toLongLong()>0)durationCache_.insert(file,new qint64(saved.toLongLong()));
        else if(QFileInfo(file).suffix().compare("txt",Qt::CaseInsensitive)!=0)durationQueue_<<file;
    }
    fileList_->viewport()->update();searchResults_->viewport()->update();
    if(durationQueue_.isEmpty())return;
    durationRunning_=true;durationStep();
}
void LibraryPanel::durationStep(){
    if(!showDurations_||!durationRunning_)return;
    durationTimeout_->stop();durationProbe_->stop();durationCurrent_.clear();
    while(!durationQueue_.isEmpty()){
        const auto file=durationQueue_.takeFirst();
        if(!QFileInfo(file).isFile())continue;
        durationCurrent_=file;
        durationProbe_->setSource(QUrl::fromLocalFile(file));
        durationTimeout_->start(1300);return;
    }
    durationRunning_=false;durationProbe_->setSource(QUrl());
}
void LibraryPanel::setPreviewState(const QString& path,qint64 pos,qint64 duration,bool playing){
    if(path!=previewPath_ || playing!=previewPlaying_){
        previewPath_=path;previewPlaying_=playing;
        previewTitle_->setText(path.isEmpty()?QString():
            (playing?QStringLiteral("▶  "):QStringLiteral("Ⅱ  "))+formatName(path,""));
        previewTitle_->setToolTip(path);
    }
    const QString time=timeString(pos)+" / "+timeString(duration);
    if(previewTime_->text()!=time)previewTime_->setText(time);
    if(previewTime_->toolTip()!=path)previewTime_->setToolTip(path);
    if(previewSeek_->isEnabled()!=(duration>0))previewSeek_->setEnabled(duration>0);
    if(previewSeek_->property("duration").toLongLong()!=duration)previewSeek_->setProperty("duration",duration);
    if(!userSeeking_){
        const qint64 p=duration>0?pos*1000/std::max<qint64>(1,duration):0;
        previewSeek_->setValue(static_cast<int>(std::clamp<qint64>(p,0,1000)));
    }
}
