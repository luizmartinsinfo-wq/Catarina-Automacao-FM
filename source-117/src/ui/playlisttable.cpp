#include <QSettings>
#include "playlisttable.hpp"
#include <algorithm>
#include <QColor>
#include <QHeaderView>
#include <QHelpEvent>
#include <QEvent>
#include <QToolTip>
#include <QPaintEvent>
#include <QFontMetrics>
#include <QItemSelectionModel>
#include <QDrag>
#include <QCursor>
#include <QDragEnterEvent>
#include <QDragLeaveEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QFileInfo>
#include <QMimeData>
#include <QPainter>
#include <QResizeEvent>
#include <QTimer>
#include <QScrollBar>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QApplication>
#include <QUrl>

namespace {
class BlockRibbon final : public QHeaderView {
public:
    explicit BlockRibbon(QTableWidget* table):QHeaderView(Qt::Vertical,table),table_(table){
        setFixedWidth(20);setSectionsClickable(false);setSectionsMovable(false);
        setSectionResizeMode(QHeaderView::Fixed);setHighlightSections(false);
    }
    QSize sizeHint()const override{return QSize(20, QHeaderView::sizeHint().height());}
protected:
    void paintEvent(QPaintEvent*)override{
        QPainter p(viewport());p.fillRect(viewport()->rect(),table_->palette().base());
        p.setRenderHint(QPainter::TextAntialiasing);
        QFont font=table_->font();font.setPixelSize(11);font.setBold(true);p.setFont(font);
        const int count=table_->rowCount();
        int first=logicalIndexAt(0);
        if(first<0)first=0;
        while(first<count){
            int header=first;
            while(header>0){
                auto* c=table_->item(header,0);
                if(c && c->data(Qt::UserRole).toString()=="block")break;
                --header;
            }
            auto* h=table_->item(header,0);
            if(!h || h->data(Qt::UserRole).toString()!="block"){++first;continue;}
            int end=std::max(first+1,header+1);
            while(end<count){
                const auto* c=table_->item(end,0);
                if(!c || c->data(Qt::UserRole).toString()=="block")break;
                ++end;
            }
            const int top=sectionViewportPosition(header);
            const int bottom=sectionViewportPosition(end-1)+sectionSize(end-1);
            if(top>=viewport()->height())break;
            const int visibleTop=std::max(0,top), visibleBottom=std::min(viewport()->height(),bottom);
            if(visibleBottom>visibleTop){
                const QRect rect(0,visibleTop,viewport()->width(),visibleBottom-visibleTop);
                p.fillRect(rect,h->background().color());
                p.setPen(h->foreground().color());
                p.save();p.setClipRect(rect);
                p.translate(rect.center());p.rotate(-90);
                const int length=std::max(0,rect.height()-8);
                p.drawText(QRect(-length/2,-rect.width()/2,length,rect.width()),Qt::AlignCenter,
                    p.fontMetrics().elidedText(h->data(Qt::UserRole+20).toString(),Qt::ElideRight,length));
                p.restore();
                if(bottom<=viewport()->height()){
                    p.setPen(QColor(0,0,0,90));p.drawLine(0,bottom-1,viewport()->width(),bottom-1);
                }
            }
            first=end;
        }
    }
    bool viewportEvent(QEvent* e)override{
        if(e->type()==QEvent::ToolTip){
            auto* help=static_cast<QHelpEvent*>(e);
            int row=logicalIndexAt(help->pos().y());
            for(;row>=0;--row){
                const auto* c=table_->item(row,0);
                if(c && c->data(Qt::UserRole).toString()=="block"){
                    QToolTip::showText(help->globalPos(),c->toolTip(),this);return true;
                }
            }
            QToolTip::hideText();return true;
        }
        return QHeaderView::viewportEvent(e);
    }
private:QTableWidget* table_;
};
constexpr const char* kPlaylistItemMime="application/x-catarina-playlist-item";
constexpr const char* kLibraryCommandMime="application/x-catarina-command";
constexpr const char* kTtsMime="application/x-catarina-tts-id";
constexpr const char* kLibraryFolderMime="application/x-catarina-library-folder";
QStringList supportedFiles(const QMimeData* mime, bool verifyOnDisk=true) {
    QStringList files;
    if(!mime || !mime->hasUrls())return files;
    static const QStringList types={"mp3","wav","flac","ogg","aac","m4a","wma","txt"};
    for(const auto& url:mime->urls()) {
        if(!url.isLocalFile())continue;
        QFileInfo file(url.toLocalFile());
        if(types.contains(file.suffix().toLower()) && (!verifyOnDisk || file.isFile()))
            files.append(file.absoluteFilePath());
    }
    return files;
}
}

PlaylistTable::PlaylistTable(QWidget* parent):QTableWidget(parent) {
    setVerticalHeader(new BlockRibbon(this));
    setDragEnabled(true);
    setAcceptDrops(true);
    viewport()->setAcceptDrops(true);
    setDragDropMode(QAbstractItemView::DragDrop);
    setDefaultDropAction(Qt::MoveAction);
    setDropIndicatorShown(true);
    // Custom dragMoveEvent bypasses the native Qt autoscroll path.
    dragScroll_=new QTimer(this);dragScroll_->setInterval(45);
    connect(dragScroll_,&QTimer::timeout,this,[this]{
        if(!incomingDrag_)return;
        const QPoint p=viewport()->mapFromGlobal(QCursor::pos());
        const QRect rect=viewport()->rect();
        if(!rect.contains(p))return;
        const int margin=qMin(60,qMax(12,rect.height()/4));
        const int direction=p.y()<margin?-1:p.y()>=rect.height()-margin?1:0;
        if(!direction)return;
        const int depth=direction<0?margin-p.y():p.y()-(rect.height()-margin)+1;
        const int units=verticalScrollMode()==QAbstractItemView::ScrollPerPixel?
            qBound(5,depth/2,30):qBound(1,depth/20+1,3);
        auto* bar=verticalScrollBar();
        const int before=bar->value();bar->setValue(before+direction*units);
        if(bar->value()==before)return;
        if(onOperatorActivity)onOperatorActivity();
        indicator_=targetAt(p);viewport()->update();
    });
    installEventFilter(this);
    viewport()->installEventFilter(this);
    verticalScrollBar()->installEventFilter(this);
    connect(verticalScrollBar(),&QScrollBar::actionTriggered,this,[this](int){
        if(onOperatorActivity)onOperatorActivity();
    });
    auto* blink=new QTimer(this);blink->setInterval(520);
    connect(blink,&QTimer::timeout,this,[this]{
        blinkOn_=!blinkOn_;
        if(!viewport()->isVisible())return;
        for(int row=std::max(0,rowAt(0));row<rowCount();++row){
            const int top=rowViewportPosition(row);
            if(top>=viewport()->height())break;
            const auto* cell=item(row,0);
            if(cell && !cell->data(Qt::UserRole+7).toString().isEmpty())
                viewport()->update(QRect(0,top,viewport()->width(),rowHeight(row)));
        }
    });
    blink->start();
}

bool PlaylistTable::interactionInProgress() const {
    return seekGesture_ || ownDrag_ || incomingDrag_ || verticalScrollBar()->isSliderDown() ||
           QApplication::mouseButtons()!=Qt::NoButton;
}
bool PlaylistTable::eventFilter(QObject* watched,QEvent* event){
    if(watched==this || watched==viewport() || watched==verticalScrollBar()){
        const auto type=event->type();
        // Never renew on programmatic selection, repaint, or a stationary mouse hover.
        if(type==QEvent::MouseButtonPress || type==QEvent::MouseButtonRelease ||
           type==QEvent::Wheel || type==QEvent::KeyPress ||
           (type==QEvent::MouseMove && QApplication::mouseButtons()!=Qt::NoButton)){
            if(onOperatorActivity)onOperatorActivity();
        }
    }
    if(watched==viewport() && onSeekGesture){
        const auto type=event->type();
        if(type==QEvent::MouseButtonPress){auto* e=static_cast<QMouseEvent*>(event);if(e->button()==Qt::LeftButton && onSeekGesture(0,e->position().toPoint())){seekGesture_=true;return true;}}
        if(seekGesture_ && type==QEvent::MouseMove){onSeekGesture(1,static_cast<QMouseEvent*>(event)->position().toPoint());return true;}
        if(seekGesture_ && type==QEvent::MouseButtonRelease){seekGesture_=false;onSeekGesture(2,static_cast<QMouseEvent*>(event)->position().toPoint());return true;}
        if(type==QEvent::UngrabMouse||type==QEvent::Hide)seekGesture_=false;
    }
    return QTableWidget::eventFilter(watched,event);
}

void PlaylistTable::resizeEvent(QResizeEvent* event) {
    QTableWidget::resizeEvent(event);
    if(columnCount()<4)return;
    // Modo largo: HORÁRIO | NOME | ESTADO | DURAÇÃO.
    // Modo estreito (inclusive 160 px): HORÁRIO e DURAÇÃO no topo,
    // nome integral na segunda linha da mesma célula. Nunca ocultar o tempo.
    const int width=viewport()->width();
    const bool narrow=width<350;
    const bool hideState=width<500;
    const bool oldNarrow=isColumnHidden(1);
    setColumnHidden(1,narrow);
    setColumnHidden(2,narrow || hideState);
    setColumnHidden(3,narrow);
    if(narrow){
        setColumnWidth(0,std::max(1,width-2));
    }else{
        setColumnWidth(0,92);
        setColumnWidth(3,86);
    }
    if(oldNarrow!=narrow && onViewportModeChanged){
        const auto callback=onViewportModeChanged;
        QTimer::singleShot(0,this,[callback]{callback();});
    }
}

void PlaylistTable::startDrag(Qt::DropActions) {
    const int row=currentRow();
    if(row<0)return;
    const auto* cell=item(row,0);
    if(!cell || cell->data(Qt::UserRole).toString()!="item" ||
       cell->data(Qt::UserRole+6).toString()=="card-now")return;
    const QString id=cell->data(Qt::UserRole+2).toString();
    if(id.isEmpty())return;
    auto* data=new QMimeData;
    data->setData(kPlaylistItemMime,id.toUtf8());
    QDrag drag(this);
    drag.setMimeData(data);
    ownDrag_=true;
    if(onOperatorActivity)onOperatorActivity();
    drag.exec(Qt::MoveAction);
    ownDrag_=false;incomingDrag_=false;dragScroll_->stop();resetIndicator();
    if(onOperatorActivity)onOperatorActivity();
}

bool PlaylistTable::supportedMime(const QMimeData* mime) const {
    return mime && ((mime->hasFormat(kTtsMime) && !mime->data(kTtsMime).isEmpty()) ||
                    (mime->hasFormat(kPlaylistItemMime) &&
                      !mime->data(kPlaylistItemMime).isEmpty()) ||
                    (mime->hasFormat(kLibraryCommandMime) &&
                     (mime->data(kLibraryCommandMime)=="PAUSA" ||
                      mime->data(kLibraryCommandMime)=="HORA_CERTA" ||
                      mime->data(kLibraryCommandMime)=="STREAMING" ||
                      mime->data(kLibraryCommandMime).startsWith("STREAMING:"))) ||
                    (mime->hasFormat(kLibraryFolderMime) && !mime->data(kLibraryFolderMime).isEmpty()) ||
                    !supportedFiles(mime,false).isEmpty());
}

PlaylistTable::Target PlaylistTable::targetAt(const QPoint& point) const {
    int row=rowAt(point.y());
    if(row<0 || row>=rowCount())return {};
    auto* cell=item(row,0);
    if(!cell || cell->data(Qt::UserRole+1).toString().isEmpty())return {};
    const int top=rowViewportPosition(row);
    bool after=point.y()>top+rowHeight(row)/2;
    return {row,after};
}

void PlaylistTable::dragEnterEvent(QDragEnterEvent* event) {
    incomingDrag_=supportedMime(event->mimeData());
    if(incomingDrag_){
        dragScroll_->start();
        if(onOperatorActivity)onOperatorActivity();
        event->acceptProposedAction();
    }else event->ignore();
}
void PlaylistTable::dragMoveEvent(QDragMoveEvent* event) {
    if(incomingDrag_ && onOperatorActivity)onOperatorActivity();
    const Target next=targetAt(event->position().toPoint());
    if(!supportedMime(event->mimeData())) {
        resetIndicator();event->ignore();return;
    }
    if(next.row<0 && incomingDrag_){
        resetIndicator();event->acceptProposedAction();return;
    }
    if(next.row<0) {
        resetIndicator();event->ignore();return;
    }
    if(indicator_.row!=next.row || indicator_.after!=next.after){
        indicator_=next;
        viewport()->update();
    }
    event->setDropAction(event->mimeData()->hasFormat(kPlaylistItemMime)?Qt::MoveAction:Qt::CopyAction);
    event->accept();
}
void PlaylistTable::dragLeaveEvent(QDragLeaveEvent* event) {
    incomingDrag_=false;dragScroll_->stop();
    if(onOperatorActivity)onOperatorActivity();
    resetIndicator();event->accept();
}
void PlaylistTable::dropEvent(QDropEvent* event) {
    incomingDrag_=false;dragScroll_->stop();
    if(onOperatorActivity)onOperatorActivity();
    const Target target=targetAt(event->position().toPoint());
    resetIndicator();
    if(target.row<0 || !supportedMime(event->mimeData())) {event->ignore();return;}
    if(event->mimeData()->hasFormat(kPlaylistItemMime)) {
        const QString id=QString::fromUtf8(event->mimeData()->data(kPlaylistItemMime));
        if(onMoveItem)onMoveItem(id,target.row,target.after);
        event->setDropAction(Qt::MoveAction);event->accept();return;
    }
    if(event->mimeData()->hasFormat(kTtsMime)){
        if(onInsertTts)onInsertTts(QString::fromUtf8(event->mimeData()->data(kTtsMime)),target.row,target.after);
        event->setDropAction(Qt::CopyAction);event->accept();return;
    }
    if(event->mimeData()->hasFormat(kLibraryCommandMime)){
        if(onInsertCommand)onInsertCommand(QString::fromUtf8(event->mimeData()->data(kLibraryCommandMime)),
                                            target.row,target.after);
        event->setDropAction(Qt::CopyAction);event->accept();return;
    }
    if(event->mimeData()->hasFormat(kLibraryFolderMime)){
        const QString path=QString::fromUtf8(event->mimeData()->data(kLibraryFolderMime));
        if(onInsertFolder && QFileInfo(path).isDir())onInsertFolder(path,target.row,target.after);
        event->setDropAction(Qt::CopyAction);event->accept();return;
    }
    const auto paths=supportedFiles(event->mimeData());
    if(paths.isEmpty()){event->ignore();return;}
    if(onInsertFiles)onInsertFiles(paths,target.row,target.after);
    event->setDropAction(Qt::CopyAction);event->accept();
}
void PlaylistTable::resetIndicator() {
    indicator_={};viewport()->update();
}
void PlaylistTable::paintEvent(QPaintEvent* event) {
    QTableWidget::paintEvent(event);
    // Uma faixa translúcida pulsante, sem mexer nos dados, seleção ou scroll.
    if(blinkOn_ && rowCount()>0){
        QPainter glow(viewport());glow.setRenderHint(QPainter::Antialiasing);
        int first=std::max(0,rowAt(0));
        for(int row=first;row<rowCount();++row){
            const int top=rowViewportPosition(row);
            if(top>viewport()->height())break;
            auto* c=item(row,0);if(!c)continue;
            const QString kind=c->data(Qt::UserRole+7).toString();
            if(kind.isEmpty())continue;
            const QColor accent=kind=="pause"?QColor("#ffd257"):
                (kind=="track"?QColor("#63e6ed"):QColor("#d4a2ff"));
            QColor wash=accent;wash.setAlpha(35);
            QRect bar(0,top,viewport()->width(),rowHeight(row));
            glow.fillRect(bar,wash);
            glow.fillRect(QRect(0,top,5,rowHeight(row)),accent);
            QPen border(accent);border.setWidth(1);glow.setPen(border);
            glow.drawRect(bar.adjusted(1,1,-2,-2));
        }
    }
    // Fine block boundaries are visual only. Do not cover the selected row.
    if(QSettings().value("playlist/show_block_outline",true).toBool()){
        QPainter outline(viewport());
        const int first=qMax(0,rowAt(0));
        for(int row=first;row<rowCount();++row){
            const int y=rowViewportPosition(row);
            if(y>viewport()->height())break;
            const auto* c=item(row,0);
            if(!c)continue;
            const QColor color=c->data(Qt::UserRole+61).value<QColor>();
            const auto id=c->data(Qt::UserRole+1).toString();
            if(!color.isValid()||id.isEmpty())continue;
            const auto* prev=row>0?item(row-1,0):nullptr;
            const auto* next=row+1<rowCount()?item(row+1,0):nullptr;
            outline.setPen(QPen(color,1));
            const int bottom=y+rowHeight(row)-1,right=viewport()->width()-1;
            outline.drawLine(0,y,0,bottom);outline.drawLine(right,y,right,bottom);
            if(!prev||prev->data(Qt::UserRole+1).toString()!=id||c->data(Qt::UserRole).toString()=="block")
                outline.drawLine(0,y,right,y);
            if(!next||next->data(Qt::UserRole+1).toString()!=id)
                outline.drawLine(0,bottom,right,bottom);
        }
    }
    if(columnCount()>=4 && isColumnHidden(1)){
        QPainter painter(viewport());
        painter.setRenderHint(QPainter::TextAntialiasing);
        const int first=std::max(0,rowAt(0));
        for(int row=first;row<rowCount();++row){
            const int top=rowViewportPosition(row);
            if(top>viewport()->height())break;
            const auto* primary=item(row,0);
            if(!primary)continue;
            if(primary->data(Qt::UserRole).toString()=="block"){
                const auto* total=item(row,3);if(!total)continue;
                const bool selected=selectionModel()&&selectionModel()->isRowSelected(row,QModelIndex());
                const QColor bg=selected?palette().highlight().color():primary->background().color();
                const QColor fg=selected?palette().highlightedText().color():primary->foreground().color();
                const QRect area(0,top,viewport()->width(),rowHeight(row));
                painter.fillRect(area,bg);painter.setFont(primary->font());painter.setPen(fg);
                const int durationWidth=painter.fontMetrics().horizontalAdvance(total->text())+12;
                const int labelWidth=std::max(0,area.width()-durationWidth-12);
                painter.drawText(QRect(5,top,labelWidth,rowHeight(row)),Qt::AlignLeft|Qt::AlignVCenter,
                    painter.fontMetrics().elidedText(primary->text(),Qt::ElideRight,labelWidth));
                painter.drawText(QRect(area.width()-durationWidth-5,top,durationWidth,rowHeight(row)),Qt::AlignRight|Qt::AlignVCenter,total->text());
                continue;
            }
            if(primary->data(Qt::UserRole).toString()!="item")continue;
            const QString role=primary->data(Qt::UserRole+6).toString();
            if(role=="card-now"||role=="card-next")continue;
            const auto* name=item(row,1);
            const auto* duration=item(row,3);
            if(!name||!duration)continue;
            const int fullWidth=viewport()->width();
            const int rowHeightNow=rowHeight(row);
            if(rowHeightNow<35)continue;
            const QString time=primary->data(Qt::UserRole+9).toString();
            const bool selected=selectionModel() &&
                selectionModel()->isRowSelected(row,QModelIndex());
            const QColor normal=primary->foreground().color();
            const QColor selectedFg=property("catarinaSelectionForeground").value<QColor>();
            const QColor fg=selected?(selectedFg.isValid()?selectedFg:QColor("#18212c")):
                (normal.isValid()?normal:QColor("#d8e9f4"));
            const int left=8;
            const int right=std::max(left+4,fullWidth-8);
            QFont clockFont=painter.font();
            clockFont.setPointSizeF(8.5);
            clockFont.setBold(true);
            painter.setFont(clockFont);
            painter.setPen(selected?fg:QColor("#91dbe7"));
            painter.drawText(QRect(left,top+2,std::max(8,fullWidth/2-8),18),
                Qt::AlignLeft|Qt::AlignVCenter,
                time.isEmpty()?QStringLiteral("—"):time);
            painter.setPen(selected?fg:QColor("#e6dba5"));
            painter.drawText(QRect(fullWidth/2,top+2,std::max(8,right-fullWidth/2),18),
                Qt::AlignRight|Qt::AlignVCenter,duration->text());
            QFont nameFont=painter.font();nameFont.setBold(false);nameFont.setPointSizeF(9);
            painter.setFont(nameFont);
            painter.setPen(fg);
            const QString title=painter.fontMetrics().elidedText(name->text(),Qt::ElideRight,
                std::max(8,right-left));
            painter.drawText(QRect(left,top+22,std::max(8,right-left),rowHeightNow-23),
                Qt::AlignLeft|Qt::AlignVCenter,title);
        }
    }
    if(property("catarinaMusicHighlight").toBool()&&currentRow()>=0){
        const auto* chosen=item(currentRow(),0);
        if(chosen){
            const auto tracks=chosen->data(Qt::UserRole+23).toStringList();
            const auto artists=chosen->data(Qt::UserRole+24).toStringList();
            const auto intersects=[](const QStringList& a,const QStringList& b){
                for(const auto& key:a)if(b.contains(key))return true;
                return false;
            };
            if(!tracks.isEmpty()||!artists.isEmpty()){
                QPainter p(viewport());
                for(int row=std::max(0,rowAt(0));row<rowCount();++row){
                    const int top=rowViewportPosition(row);
                    if(top>=viewport()->height())break;
                    if(row==currentRow())continue;
                    const auto* c=item(row,0);if(!c||c->data(Qt::UserRole).toString()!="item")continue;
                    const auto role=c->data(Qt::UserRole+6).toString();
                    if(role=="card-now"||role=="card-next")continue;
                    const bool sameTrack=intersects(tracks,c->data(Qt::UserRole+23).toStringList());
                    const bool sameArtist=intersects(artists,c->data(Qt::UserRole+24).toStringList());
                    if(!sameTrack&&!sameArtist)continue;
                    const QColor accent=sameTrack?QColor("#ff646d"):QColor("#ffb45e");
                    p.fillRect(QRect(viewport()->width()-4,top,4,rowHeight(row)),accent);
                }
            }
        }
    }
    if(indicator_.row<0 || indicator_.row>=rowCount())return;
    const int top=rowViewportPosition(indicator_.row);
    const int y=indicator_.after?top+rowHeight(indicator_.row)-1:top;
    QPainter painter(viewport());
    painter.setPen(QPen(QColor("#4de4c4"),3));
    painter.drawLine(2,y,viewport()->width()-3,y);
}
