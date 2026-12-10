#include "markerdialog.hpp"
#include "markerstore.hpp"
#include "mixstore.hpp"
#include "mixdialog.hpp"
#include "audio_markers.hpp"
#include "refrain_range.hpp"
#include "marker_wave_clock.hpp"
#include "marker_wave_worker.hpp"
#include "file_visual_bed.hpp"
#include "refrain_audio.hpp"
#include "stamp_audio.hpp"
#include "iconbank.hpp"
#include "acervodialog.hpp"
#include "registered_folders.hpp"
#include <QStyle>
#include <QDir>
#include <QFrame>
#include <QTimer>
#include <QFileDialog>
#include <QFutureWatcher>
#include <QtConcurrent/QtConcurrentRun>
#include <QThreadPool>
#include <QSpinBox>
#include <QGroupBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QPalette>
#include <QSettings>
#include <QCryptographicHash>
#include <QSignalBlocker>
#include <QElapsedTimer>
#include <QVector>
#include <QAudioBuffer>
#include <QAudioDecoder>
#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioOutput>
#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMediaDevices>
#include <QMediaPlayer>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QPushButton>
#include <QScrollBar>
#include <QShortcut>
#include <QKeySequence>
#include <QUrl>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <QtMath>
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <memory>
#include <optional>
#include <utility>

namespace {
QString timeText(qint64 ms) {
    ms=std::max<qint64>(ms,0);
    return QString("%1:%2.%3").arg(ms/60000,2,10,QChar('0'))
        .arg(ms/1000%60,2,10,QChar('0')).arg(ms%1000,3,10,QChar('0'));
}

const QStringList markerColors={"#68de8b","#ff7777","#ffa85d","#f7d65f","#71bbff","#c6a0ff","#c6a0ff"};
class WaveView final: public QWidget {
public:
    std::function<void(qint64)> onSeek;
    std::function<void(qint64)> onSeekCommit;
    bool isDragging() const { return dragging_; }
    std::function<void(int,qint64)> onMarkerDrag;
    std::function<void(qint64)> onStampDrag;
    std::function<void(int)> onMarkerSelect,onStampSelect;
    void selectMarker(int i){selectedMarker_=i;update();}
    void setStamps(const QList<catarina::stampaudio::Stamp>& stamps,int selected,bool visible){stamps_=stamps;selectedStamp_=selected;stampLane_=visible;update();}
    QRect waveRect()const{return rect().adjusted(8,46,-8,stampLane_?-100:-46);}
    void setRefrain(std::optional<qint64> a,std::optional<qint64> b){refrainStart_=a;refrainEnd_=b;update();}
    explicit WaveView(QWidget* parent=nullptr):QWidget(parent){
        setMinimumHeight(260);setFocusPolicy(Qt::StrongFocus);
        setToolTip("Clique no corpo da onda para navegar. Arraste as alças nas bordas para mover marcadores. Roda do mouse, ↑/↓ ou +/- para zoom. ←/→: navegar 1 s; Shift: 5 s; Ctrl: 0,1 s.");
    }
    void setPeaks(QVector<float> left,QVector<float> right){peaks_=std::move(left);rightPeaks_=std::move(right);update();}
    void setDuration(qint64 ms){duration_=std::max<qint64>(0,ms);update();}
    void setCursor(qint64 ms){ms=std::max<qint64>(0,ms);if(cursor_==ms)return;cursor_=ms;update();}
    void setMarkers(qint64 start,std::optional<qint64> end,std::optional<qint64> mix,
                    std::optional<qint64> mixInDuration,std::optional<qint64> introEnd,
                    std::optional<qint64> inheritedDuration){
        start_=start;end_=end;mix_=mix;
        mixInEnd_=mixInDuration?std::optional<qint64>(start+*mixInDuration):std::nullopt;
        introEnd_=introEnd;inheritedDuration_=inheritedDuration;update();
    }
    void zoom(int change){
        const double next=std::clamp(zoom_*std::pow(1.4,double(change)),1.0,64.0);
        zoom_=next;update();
    }
    void resetZoom(){zoom_=1.0;update();}
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing,false);
        p.fillRect(rect(),QColor("#14202b"));
        const QRect content=waveRect();
        p.fillRect(content,QColor("#101a24"));
        p.setPen(QColor("#425364"));p.drawLine(content.left(),content.center().y(),content.right(),content.center().y());
        if(duration_<=0){
            p.setPen(QColor("#e0c48c"));p.drawText(content,Qt::AlignCenter,"Duração ainda não disponível");return;
        }
        const auto [left,right]=visibleRange();
        const double widthMs=double(std::max<qint64>(1,right-left));
        auto xFor=[&](qint64 ms){return content.left()+int((ms-left)/widthMs*content.width());};
        if(end_ && *end_>start_){
            const int x0=std::clamp(xFor(start_),content.left(),content.right());
            const int x1=std::clamp(xFor(*end_),content.left(),content.right());
            if(x1>x0)p.fillRect(QRect(x0,content.top(),x1-x0,content.height()),QColor(26,124,104,39));
        }
        if(refrainStart_&&refrainEnd_&&*refrainEnd_>*refrainStart_){
            const int x0=std::clamp(xFor(*refrainStart_),content.left(),content.right());
            const int x1=std::clamp(xFor(*refrainEnd_),content.left(),content.right());
            if(x1>x0)p.fillRect(QRect(x0,content.top(),x1-x0,content.height()),QColor(163,110,235,58));
        }
        auto shade=[&](qint64 a,qint64 b,QColor color){if(b<=a)return;const int x0=std::clamp(xFor(a),content.left(),content.right()),x1=std::clamp(xFor(b),content.left(),content.right());color.setAlpha(45);if(x1>x0)p.fillRect(QRect(x0,content.top(),x1-x0,content.height()),color);};
        if(mixInEnd_)shade(start_,*mixInEnd_,QColor(markerColors[3]));
        if(mix_)shade(*mix_,end_.value_or(duration_),QColor(markerColors[2]));
        if(introEnd_)shade(start_,*introEnd_,QColor(markerColors[4]));
        // Fine grid behind the real stereo samples, not over the marker labels.
        p.setPen(QColor("#253949"));for(int i=1;i<10;++i){const int x=xFor(left+(right-left)*i/10);p.drawLine(x,content.top(),x,content.bottom());}
        for(int part:{1,3}){const int y=content.top()+content.height()*part/4;p.drawLine(content.left(),y,content.right(),y);}
        if(!peaks_.isEmpty()){
            p.setPen(QPen(QColor("#27b5bf"),1));
            const int midL=content.top()+content.height()/4,midR=content.top()+content.height()*3/4;
            for(int x=content.left();x<=content.right();++x){
                const qint64 ms0=left+qint64((x-content.left())/double(std::max(1,content.width()))*widthMs);
                const qint64 ms1=left+qint64((x-content.left()+1)/double(std::max(1,content.width()))*widthMs);
                // Never extend the final decoded peak into a region not yet decoded.
                if(ms0/25>=peaks_.size())continue;
                const int lo=std::max(0,int(ms0/25));
                const int hi=std::clamp(int(ms1/25)+1,lo+1,int(peaks_.size()));
                float peak=0,peakR=0;
                for(int k=lo;k<hi;++k){peak=std::max(peak,peaks_[k]);if(k<rightPeaks_.size())peakR=std::max(peakR,rightPeaks_[k]);}
                const int h=std::max(1,int(peak*(content.height()-8)*0.23));
                const int hr=std::max(1,int(peakR*(content.height()-8)*0.23));
                p.drawLine(x,midL-h,x,midL+h);p.drawLine(x,midR-hr,x,midR+hr);
            }
            p.setPen(QColor("#d2e2ee"));p.drawText(content.left()+4,content.top()+15,"L");
            p.drawText(content.left()+4,content.center().y()+15,"R");
        } else {
            p.setPen(QColor("#8e9dae"));p.drawText(content,Qt::AlignCenter,
                "Analisando áudio... (a marcação já pode ser feita pelo cursor)");
        }
        QVector<QRect> markerLabels;
        auto marker=[&](qint64 ms,QColor color,const QString& text,int line,int id){
            if(ms<left||ms>right)return;
            const int x=std::clamp(xFor(ms),content.left(),content.right());p.setPen(QPen(color,id==selectedMarker_?3:1));p.drawLine(x,content.top(),x,content.bottom());
            const bool top=line<2;
            const int y=top?content.top():content.bottom();
            p.setBrush(color);p.setPen(Qt::NoPen);
            const QRect handle(x-7,top?y-15:y,15,15);
            p.drawRoundedRect(handle,2,2);
            const QStringList symbols{"▶","■","»","⇥","♫","R","R"};
            p.save();QFont small=p.font();small.setPixelSize(10);small.setBold(true);p.setFont(small);
            p.setPen(QColor("#17212c"));p.drawText(handle,Qt::AlignCenter,symbols.value(id));p.restore();
            p.setBrush(Qt::NoBrush);p.setPen(color);
            const int w=p.fontMetrics().horizontalAdvance(text)+8;
            const int textX=std::clamp(x+6,content.left(),std::max(content.left(),content.right()-w));
            QRect label(textX,top?y-26:y+10,w,14);
            auto overlaps=[&]{for(const auto& old:markerLabels)if(old.intersects(label))return true;return false;};
            if(overlaps())label.translate(0,top?-14:14);
            if(overlaps())return; // keep the handle visible; detailed value remains in its field
            markerLabels.append(label);p.fillRect(label,QColor("#202e3b"));p.setPen(color);p.drawText(label,Qt::AlignCenter,text);
        };
        // Marcadores HERDADOS pontilhados: apenas visualizacao, sem salvar.
        if(inheritedDuration_ && *inheritedDuration_>0){
            const auto end=end_.value_or(duration_);
            const auto drawInherited=[&](qint64 ms,const QString& text,int line){
                if(ms<left||ms>right)return;
                const int x=std::clamp(xFor(ms),content.left(),content.right());p.setPen(QPen(QColor("#4c9baf"),1,Qt::DashLine));
                p.drawLine(x,content.top(),x,content.bottom());
                p.setPen(QColor("#75b9cb"));
                p.drawText(std::clamp(x+3,content.left(),std::max(content.left(),content.right()-178)),
                           line==1?content.bottom()+13:content.top()+30,text);
            };
            if(!mix_)drawInherited(std::max(start_,end-*inheritedDuration_),"MIX SAÍDA (PADRÃO)",1);
            if(!mixInEnd_)drawInherited(start_+*inheritedDuration_,"MIX ENTRADA (PADRÃO)",2);
        }
        marker(start_,QColor(markerColors[0]),"INÍCIO ÚTIL",0,0);
        if(end_)marker(*end_,QColor(markerColors[1]),"FINAL ÚTIL",0,1);
        if(mix_)marker(*mix_,QColor(markerColors[2]),"MIX SAÍDA",1,2);
        if(mixInEnd_)marker(*mixInEnd_,QColor(markerColors[3]),"FIM MIX ENTRADA",2,3);
        if(introEnd_)marker(*introEnd_,QColor(markerColors[4]),"FIM INTRO / VOZ",3,4);
        if(refrainStart_)marker(*refrainStart_,QColor(markerColors[5]),"REFRÃO IN",1,5);
        if(refrainEnd_)marker(*refrainEnd_,QColor(markerColors[6]),"REFRÃO OUT",3,6);
        if(stampLane_){
            const QRect lane(content.left(),height()-51,content.width(),43);
            p.fillRect(lane,QColor("#202b3c"));p.setPen(QColor("#b8a8d3"));p.drawText(lane.adjusted(5,0,-5,0),Qt::AlignTop|Qt::AlignLeft,"CARIMBOS • arraste a faixa selecionada");
            for(int i=0;i<stamps_.size();++i){const auto& st=stamps_[i];const auto length=st.duration>0?st.duration:3000;if(st.position+length<left||st.position>right)continue;
                const int a=std::clamp(xFor(st.position),lane.left(),lane.right()),b=std::clamp(xFor(st.position+length),lane.left(),lane.right());
                QRect clip(a,lane.top()+17,std::max(4,b-a),24);p.fillRect(clip,st.enabled?QColor(i==selectedStamp_?"#ae357d":"#63304e"):QColor("#50545a"));
                p.setPen(QColor(i==selectedStamp_?"#ffd4ee":"#d2d4dc"));p.drawRect(clip.adjusted(0,0,-1,-1));p.drawText(clip.adjusted(3,0,-2,0),Qt::AlignVCenter,QString("Carimbo %1").arg(i+1));
                p.setPen(QPen(st.enabled?QColor("#d970aa"):QColor("#73777c"),1,Qt::DashLine));
                p.drawLine(a,content.top(),a,content.bottom());}
        }
        if(cursor_>=left&&cursor_<=right){p.setPen(QPen(QColor("#f5f6f7"),1));p.drawLine(xFor(cursor_),content.top(),xFor(cursor_),content.bottom());}
        // Display the unanalysed portion as empty, not as a fabricated constant peak.
        if(!peaks_.isEmpty()&&qint64(peaks_.size())*25<right){
            const int x=std::clamp(xFor(qint64(peaks_.size())*25),content.left(),content.right());
            p.setPen(QPen(QColor("#8297a8"),1,Qt::DotLine));p.drawLine(x,content.top(),x,content.bottom());
        }
        p.setPen(QColor("#6c8498"));
        for(int i=1;i<10;++i){const qint64 ms=left+(right-left)*i/10;const int x=xFor(ms);p.drawLine(x,content.top(),x,content.top()+5);p.drawText(x+2,content.top()+15,zoom_>4?timeText(ms).left(8):timeText(ms).left(5));}
        p.setPen(QColor("#b4c4d0"));
        p.drawText(QRect(8,0,width()/2,16),Qt::AlignLeft,timeText(left)+" — "+timeText(right));
        p.drawText(QRect(8,2,width()-16,20),Qt::AlignRight,QString("ZOOM %1x").arg(zoom_,0,'f',1));
    }
    void mousePressEvent(QMouseEvent* event) override {
        if(duration_<=0||!onSeek||event->button()!=Qt::LeftButton)return;
        dragRange_=visibleRange();
        const auto [left,right]=dragRange_;
        const double scale=std::max(1.0,double(width()-16))/double(std::max<qint64>(1,right-left));
        const std::optional<qint64> points[]={start_,end_,mix_,mixInEnd_,introEnd_,refrainStart_,refrainEnd_};
        dragMarker_=-1;double best=12.0;
        const QRect content=waveRect();
        const double y=event->position().y();
        const bool topHandle=y>=content.top()-32&&y<=content.top();
        const bool bottomHandle=y>=content.bottom()&&y<=content.bottom()+36;
        const bool topPoints[]={true,true,true,false,false,true,false};
        for(int i=0;i<7;++i){if((topPoints[i]?!topHandle:!bottomHandle)||!points[i]||*points[i]<left||*points[i]>right)continue;
            const double distance=std::abs(event->position().x()-(8+(*points[i]-left)*scale));
            if(distance<best){best=distance;dragMarker_=i;}}
        if(stampLane_&&y>=height()-34){
            const auto at=timeAt(event->position().x());
            for(int i=stamps_.size()-1;i>=0;--i){const auto& st=stamps_[i];const auto len=st.duration>0?st.duration:3000;
                if(at>=st.position&&at<=st.position+len){dragMarker_=7;stampDragOffset_=at-st.position;if(onStampSelect)onStampSelect(i);break;}}
        }
        if(dragMarker_>=0&&dragMarker_<7){selectMarker(dragMarker_);if(onMarkerSelect)onMarkerSelect(dragMarker_);}
        dragging_=true;dragMoved_=false;
        if(dragMarker_<0)onSeek(timeAt(event->position().x()));
        setFocus();
    }
    void mouseMoveEvent(QMouseEvent* event) override {
        if(!dragging_||!(event->buttons()&Qt::LeftButton))return;
        dragMoved_=true;
        if(dragMarker_==7&&onStampDrag)onStampDrag(std::max<qint64>(0,timeAt(event->position().x())-stampDragOffset_));
        else if(dragMarker_>=0&&onMarkerDrag)onMarkerDrag(dragMarker_,timeAt(event->position().x()));
        else if(onSeek)onSeek(timeAt(event->position().x()));
    }
    void mouseReleaseEvent(QMouseEvent* event) override {
        if(!dragging_||event->button()!=Qt::LeftButton)return;
        const auto ms=timeAt(event->position().x());
        if(dragMoved_&&dragMarker_==7&&onStampDrag)onStampDrag(std::max<qint64>(0,ms-stampDragOffset_));
        else if(dragMoved_&&dragMarker_>=0&&onMarkerDrag)onMarkerDrag(dragMarker_,ms);
        const bool navigation=dragMarker_<0;
        dragging_=false;dragMarker_=-1;
        if(navigation&&onSeekCommit)onSeekCommit(ms);
        update();
    }
    void wheelEvent(QWheelEvent* event) override {
        zoom(event->angleDelta().y()>0?1:-1);event->accept();
    }
    void keyPressEvent(QKeyEvent* event) override {
        const int key=event->key();
        if(key==Qt::Key_Plus||key==Qt::Key_Equal||key==Qt::Key_Up){zoom(1);event->accept();return;}
        if(key==Qt::Key_Minus||key==Qt::Key_Down){zoom(-1);event->accept();return;}
        if((key==Qt::Key_Left||key==Qt::Key_Right)&&duration_>0&&onSeekCommit&&!dragging_){
            const qint64 step=event->modifiers().testFlag(Qt::ControlModifier)?100:
                event->modifiers().testFlag(Qt::ShiftModifier)?5000:1000;
            onSeekCommit(std::clamp<qint64>(cursor_+(key==Qt::Key_Right?step:-step),0,duration_));
            event->accept();return;
        }
        QWidget::keyPressEvent(event);
    }
private:
    qint64 timeAt(double x)const{
        const double rel=std::clamp((x-8.0)/std::max(1.0,double(width()-16)),0.0,1.0);
        return dragRange_.first+qint64(rel*(dragRange_.second-dragRange_.first));
    }
    std::pair<qint64,qint64> visibleRange() const {
        if(dragging_)return dragRange_;
        if(duration_<=0)return {0,0};
        const qint64 span=std::clamp<qint64>(qint64(duration_/zoom_),1,duration_);
        const qint64 begin=std::clamp<qint64>(cursor_-span/2,0,duration_-span);
        return {begin,begin+span};
    }
    QList<catarina::stampaudio::Stamp> stamps_;int selectedStamp_=-1;bool stampLane_=false;qint64 stampDragOffset_=0;
    QVector<float> peaks_,rightPeaks_;
    std::optional<qint64> refrainStart_,refrainEnd_;
    std::pair<qint64,qint64> dragRange_{0,0};
    bool dragging_=false,dragMoved_=false;int dragMarker_=-1,selectedMarker_=-1;
    qint64 duration_=0,cursor_=0,start_=0;
    std::optional<qint64> end_,mix_,mixInEnd_,introEnd_,inheritedDuration_;
    double zoom_=1.0;
};

} // namespace

bool showMarkerDialog(QWidget* parent,const QString& recordId,const QString& title,
                      const QString& localPath,const QByteArray& forbiddenArDeviceId,
                      catarina::ItemType type,const QString& category){
    if(recordId.isEmpty()||!QFileInfo::exists(localPath)){
        QMessageBox::warning(parent,"Marcadores","Audio nao encontrado no acervo. Cadastre/reindexe antes de editar.");return false;
    }
    MarkerStore::Records existing;
    QString error;
    const auto storePath=MarkerStore::path();
    if(!MarkerStore::load(storePath,existing,error)){
        QMessageBox::critical(parent,"Marcadores protegidos",
            "O arquivo de marcadores nao foi alterado. Corrija ou faca backup antes de continuar.\n"+error);return false;
    }
    const auto raw=recordId.toUtf8();
    catarina::AudioMarkers current;
    current.recordId=std::string(raw.constData(),size_t(raw.size()));
    if(existing.contains(recordId))current=existing.value(recordId);
    MixStore::State mixState;
    QString mixError;
    const bool mixingAvailable=MixStore::load(MixStore::path(),mixState,mixError);
    const auto globalProfile=mixingAvailable?
        MixStore::effective(mixState,recordId,type):catarina::mix::Profile{};
    const bool individualProfile=mixingAvailable&&mixState.overrides.contains(recordId);
    qint64 inheritedMs=std::max<qint64>(0,globalProfile.overlapMs);
    bool dryMode=mixingAvailable&&globalProfile.style==catarina::mix::Style::DryOverlap;
    const QString kind=type==catarina::ItemType::Vinheta?"VINHETA":
        type==catarina::ItemType::Music?"MÚSICA":
        type==catarina::ItemType::Commercial?"COMERCIAL":
        type==catarina::ItemType::Track?"TRILHA (LOOP)":"OUTROS";

    QDialog dialog(parent);
    dialog.setWindowTitle("CATARINA MARCADORES PRO — 1.0.17 | "+title);
    dialog.setWindowFlag(Qt::WindowMaximizeButtonHint,true);
    dialog.resize(1200,720);
    auto* root=new QVBoxLayout(&dialog);root->setContentsMargins(5,5,5,5);root->setSpacing(3);
    auto* info=new QLabel(QFileInfo(localPath).fileName(),&dialog);
    info->setStyleSheet("font-size:12px;font-weight:700;");
    info->setWordWrap(true);root->addWidget(info);
    auto* warning=new QLabel(
        "INÍCIO e FINAL ÚTIL: definem o trecho tocado. MIX SAÍDA: momento de "
        "começar o próximo áudio. MIX ENTRADA: tempo de sobreposição quando "
        "este áudio começa. FIM INTRO: aviso ao locutor. Sem fade automático.",&dialog);
    warning->setWordWrap(true);info->setToolTip("ID: "+recordId+"\n"+warning->text());warning->hide();
    auto* inherited=new QLabel(&dialog);
    inherited->setWordWrap(true);inherited->setStyleSheet("color:#4ee5cd;font-weight:700;");
    root->addWidget(inherited);
    bool protectSpeech=false;
    auto refreshInheritance=[&]{
        protectSpeech=type!=catarina::ItemType::Track&&catarina::speech::enabled(localPath,type==catarina::ItemType::Tts||catarina::speech::voiceLabel(category),QSettings());
        if(protectSpeech){inheritedMs=0;dryMode=false;inherited->setText("FALA PROTEGIDA | Sem sobreposição; final natural do arquivo. Marcadores de corte e mix ficam salvos, mas não são usados no AR enquanto a proteção estiver ativa.");return;}
        // Reconsulta quando o operador volta de MIXAGEM INDIVIDUAL.
        MixStore::State latest;QString reason;
        if(!MixStore::load(MixStore::path(),latest,reason)){
            inherited->setText("PADRÃO INDISPONÍVEL: "+reason);return;
        }
        const auto effective=MixStore::effective(latest,recordId,type);
        inheritedMs=std::max<qint64>(0,effective.overlapMs);
        dryMode=effective.style==catarina::mix::Style::DryOverlap;
        const bool personal=latest.overrides.contains(recordId);
        const QString mode=effective.style==catarina::mix::Style::DryOverlap?"ENCAIXE SECO":
            effective.style==catarina::mix::Style::Sequential?"SEQUENCIAL / SEM ENCAIXE":
            effective.style==catarina::mix::Style::Crossfade?"CROSSFADE LEGADO":"PONTE DESATIVADA";
        inherited->setText(QString("%1  |  %2 s  |  %3  |  %4")
            .arg(kind).arg(double(effective.overlapMs)/1000.0,0,'f',2)
            .arg(personal?"PERFIL INDIVIDUAL":"HERDADO DA CENTRAL").arg(mode));
    };
    refreshInheritance();
    auto* wave=new WaveView(&dialog);root->addWidget(wave,1);
    auto* position=new QLabel("CURSOR 00:00.000 / DURAÇÃO pendente",&dialog);
    root->addWidget(position);
    auto* controls=new QVBoxLayout;
    auto* markerRow=new QHBoxLayout;markerRow->setSpacing(3);
    auto* start=new QDoubleSpinBox(&dialog);
    auto* finish=new QDoubleSpinBox(&dialog);
    auto* mix=new QDoubleSpinBox(&dialog);
    auto* mixIn=new QDoubleSpinBox(&dialog);
    auto* introEnd=new QDoubleSpinBox(&dialog);
    for(auto* spin:{start,finish,mix,mixIn,introEnd}){
        spin->setDecimals(3);spin->setRange(0,86400);spin->setSingleStep(0.1);
        spin->setSuffix(" s");spin->setMinimumWidth(88);
    }
    start->setValue(double(current.usefulStartMs)/1000.0);
    if(current.usefulEndMs)finish->setValue(double(*current.usefulEndMs)/1000.0);
    if(current.mixPointMs)mix->setValue(double(*current.mixPointMs)/1000.0);
    mixIn->setValue(double(current.mixInDurationMs.value_or(inheritedMs))/1000.0);
    if(current.introEndMs)introEnd->setValue(double(*current.introEndMs)/1000.0);
    auto* useEnd=new QCheckBox("Final útil opcional",&dialog);
    auto* useMix=new QCheckBox("Mix saída individual",&dialog);
    useMix->setToolTip("Posição absoluta no arquivo em que começa o próximo áudio.");
    auto* useMixIn=new QCheckBox("Mix entrada individual",&dialog);
    auto* useIntro=new QCheckBox("Fim da intro / locução",&dialog);
    useEnd->setChecked(current.usefulEndMs.has_value());
    useMix->setChecked(current.mixPointMs.has_value());
    useMixIn->setChecked(current.mixInDurationMs.has_value());
    useIntro->setChecked(current.introEndMs.has_value());
    finish->setEnabled(useEnd->isChecked());mix->setEnabled(useMix->isChecked());
    mixIn->setEnabled(useMixIn->isChecked());introEnd->setEnabled(useIntro->isChecked());
    QObject::connect(useEnd,&QCheckBox::toggled,finish,&QWidget::setEnabled);
    QObject::connect(useMix,&QCheckBox::toggled,mix,&QWidget::setEnabled);
    QObject::connect(useMixIn,&QCheckBox::toggled,mixIn,&QWidget::setEnabled);
    QObject::connect(useIntro,&QCheckBox::toggled,introEnd,&QWidget::setEnabled);
    auto* setStart=new QPushButton("Marcar início [1]",&dialog);
    auto* setEnd=new QPushButton("Marcar final [5]",&dialog);
    auto* setMix=new QPushButton("Marcar saída [4]",&dialog);
    auto* setMixIn=new QPushButton("Marcar entrada [3]",&dialog);
    auto* setIntro=new QPushButton("Marcar intro [2]",&dialog);
    std::array<QFrame*,5> cards{};std::array<QPushButton*,5> goButtons{},clearButtons{};
    auto group=[&](int id,const QString& name,const QString& hint,const QIcon& icon,QWidget* label,QDoubleSpinBox* spin,QPushButton* button){
        auto* card=new QFrame(&dialog);cards[id]=card;card->setObjectName(QString("markerCard%1").arg(id));
        auto* col=new QVBoxLayout(card);col->setContentsMargins(3,2,3,2);col->setSpacing(1);
        auto* titleRow=new QHBoxLayout;titleRow->setSpacing(3);
        auto* glyph=new QLabel(card);glyph->setPixmap(icon.pixmap(13,13));titleRow->addWidget(glyph);
        auto* nameLabel=new QLabel(name,card);nameLabel->setStyleSheet("font-size:10px;font-weight:700;color:"+markerColors[id]+";");
        nameLabel->setToolTip(hint);titleRow->addWidget(nameLabel,1);col->addLayout(titleRow);
        auto* fieldsRow=new QHBoxLayout;fieldsRow->setSpacing(2);
        if(auto* check=qobject_cast<QCheckBox*>(label)){
            check->setText("");check->setToolTip(name+" — "+hint+" (marcar para ativar)");
            fieldsRow->addWidget(check);
        }else label->hide();
        spin->setMinimumWidth(65);spin->setToolTip(hint);fieldsRow->addWidget(spin,1);col->addLayout(fieldsRow);
        button->setIcon(icon);button->setToolTip(hint+" • Usar cursor");button->hide();
        // Preserve the keyboard actions and their existing connections.
        goButtons[id]=new QPushButton("IR",card);clearButtons[id]=new QPushButton("LIMPAR",card);
        goButtons[id]->hide();clearButtons[id]->hide();markerRow->addWidget(card,1);
    };
    useIntro->setText("Ativar");useMixIn->setText("Individual");useMix->setText("Individual");useEnd->setText("Ativar");
    group(0,"INÍCIO ÚTIL","Primeiro ponto tocado",dialog.style()->standardIcon(QStyle::SP_MediaPlay),new QLabel("Posição no arquivo",&dialog),start,setStart);
    group(4,"FIM DA INTRO","Aviso ao locutor, sem corte",catarina::icons::icon("microphone"),useIntro,introEnd,setIntro);
    group(3,"MIX ENTRADA","Duração da sobreposição",dialog.style()->standardIcon(QStyle::SP_ArrowForward),useMixIn,mixIn,setMixIn);
    group(2,"MIX SAÍDA","Dispara o próximo áudio",dialog.style()->standardIcon(QStyle::SP_MediaSkipForward),useMix,mix,setMix);
    group(1,"FINAL ÚTIL","Encerra este áudio",dialog.style()->standardIcon(QStyle::SP_MediaStop),useEnd,finish,setEnd);
    auto selectCard=[&](int active){wave->selectMarker(active);for(int i=0;i<5;++i)cards[i]->setStyleSheet(QString("QFrame#markerCard%1{border:%2px solid %3;border-radius:5px;}").arg(i).arg(i==active?2:1).arg(markerColors[i]));};selectCard(-1);
    controls->addLayout(markerRow);
    const QString refrainKey="biblioteca/refrains/"+QString::fromLatin1(QCryptographicHash::hash(
        QUrl::fromLocalFile(localPath).toLocalFile().toUtf8(),QCryptographicHash::Sha1).toHex());
    QSettings prefs;
    const auto suggested=type==catarina::ItemType::Music?catarina::refrain::saved(localPath):std::optional<catarina::RefrainRange>{};
    const qint64 manualIn=prefs.value(refrainKey,-1).toLongLong();
    const qint64 savedIn=suggested?suggested->startMs:manualIn,savedOut=suggested?suggested->endMs:prefs.value(refrainKey+"_end",-1).toLongLong();
    auto* refrainIn=new QDoubleSpinBox(&dialog);auto* refrainOut=new QDoubleSpinBox(&dialog);
    for(auto* spin:{refrainIn,refrainOut}){spin->setDecimals(3);spin->setRange(0,86400);spin->setSingleStep(0.1);spin->setSuffix(" s");}
    refrainIn->setValue(double(std::max<qint64>(0,savedIn))/1000);
    refrainOut->setValue(double(savedOut>savedIn?savedOut:std::max<qint64>(0,savedIn)+1000*std::clamp(prefs.value("biblioteca/refrainDurationSeconds",15).toInt(),5,60))/1000);
    auto* useRefrain=new QCheckBox(manualIn<0&&suggested?"REFRÃO SUGERIDO":"REFRÃO",&dialog);useRefrain->setChecked(savedIn>=0);
    auto* markRefrainIn=new QPushButton("MARCAR [I]",&dialog);auto* markRefrainOut=new QPushButton("MARCAR [O]",&dialog);
    markRefrainIn->setToolTip("Início do trecho de refrão no cursor");markRefrainOut->setToolTip("Final do trecho de refrão no cursor");
    for(auto* b:{markRefrainIn,markRefrainOut})b->setToolTip("Marcar na posição do cursor");
    auto* hearRefrain=new QPushButton("OUVIR REFRÃO",&dialog);auto* loopRefrain=new QCheckBox("Repetir",&dialog);
    auto* refrainRow=new QHBoxLayout;refrainRow->addWidget(useRefrain);refrainRow->addWidget(new QLabel("Início",&dialog));refrainRow->addWidget(refrainIn);refrainRow->addWidget(markRefrainIn);
    refrainRow->addWidget(new QLabel("Final",&dialog));refrainRow->addWidget(refrainOut);refrainRow->addWidget(markRefrainOut);refrainRow->addWidget(hearRefrain);refrainRow->addWidget(loopRefrain);controls->addLayout(refrainRow);
    if(type!=catarina::ItemType::Music){for(int i=0;i<refrainRow->count();++i)if(auto* w=refrainRow->itemAt(i)->widget())w->hide();}
    auto* speechInfo=new QLabel(
        "EXEMPLO COM 5 s: música com FINAL ÚTIL em 180 s → o próximo áudio "
        "começa em 175 s (se não houver ponto MIX SAÍDA individual). "
        "Para VINHETA → MÚSICA vale o perfil de MÚSICA; para MÚSICA → VINHETA, "
        "vale o perfil de VINHETA. O limite real depende da duração dos arquivos.",&dialog);
    speechInfo->setWordWrap(true);speechInfo->setStyleSheet("color:#a9ed84;");
    mixIn->setToolTip(speechInfo->text());speechInfo->hide();
    auto* mixPreview=new QLabel("MIX SAÍDA EFETIVO: calculando duração do arquivo...",&dialog);
    mixPreview->setWordWrap(true);
    mixPreview->setStyleSheet("color:#75b9cb;font-weight:700;");
    controls->addWidget(mixPreview);mixPreview->setVisible(true);
    auto* zoomRow=new QHBoxLayout;
    auto* zoomIn=new QPushButton("ZOOM +",&dialog);
    auto* zoomOut=new QPushButton("ZOOM -",&dialog);
    auto* zoomReset=new QPushButton("VER TUDO",&dialog);
    zoomRow->addWidget(zoomIn);zoomRow->addWidget(zoomOut);zoomRow->addWidget(zoomReset);
    zoomRow->addStretch();root->insertLayout(3,zoomRow);
    root->addLayout(controls);

    // Pre-escuta SEM saida padrao: o operador precisa escolher explicitamente.
    auto* player=new QMediaPlayer(&dialog);
    auto* audio=new QAudioOutput(&dialog);
    audio->setMuted(true);audio->setVolume(0.55);
    player->setAudioOutput(audio); // Fonte definida apos conectar todos os sinais.
    auto* outputs=new QComboBox(&dialog);
    outputs->addItem("SELECIONE A SAÍDA DE PRÉ-ESCUTA",QByteArray());
    for(const auto& device:QMediaDevices::audioOutputs()){
        if(!forbiddenArDeviceId.isEmpty()&&device.id()==forbiddenArDeviceId)continue;
        outputs->addItem(device.description(),device.id());
    }
    auto* play=new QPushButton("▶ PRÉ-ESCUTAR",&dialog);play->setEnabled(false);
    auto* stop=new QPushButton("■ PARAR",&dialog);
    auto* status=new QLabel("Pré-escuta desligada até selecionar uma saída diferente do AR.",&dialog);
    auto* analysisStatus=new QLabel("Forma de onda: aguardando decodificação...",&dialog);
    root->insertWidget(root->indexOf(position)+1,analysisStatus);
    status->setWordWrap(true);
    auto* preRow=new QHBoxLayout;
    preRow->addWidget(new QLabel("Placa:",&dialog));preRow->addWidget(outputs,1);
    preRow->addWidget(play);preRow->addWidget(stop);
    auto* fxConfig=new QPushButton("PROPRIEDADES DO ÁUDIO",&dialog);preRow->addWidget(fxConfig);
    auto* fxProcess=new QPushButton("PROCESSAR AGORA",&dialog);preRow->addWidget(fxProcess);
    auto* fxPreview=new QPushButton("OUVIR PROCESSADO",&dialog);preRow->addWidget(fxPreview);
    auto* pause=new QPushButton("Ⅱ PAUSA",&dialog);preRow->insertWidget(preRow->count()-1,pause);
    root->insertLayout(2,preRow);root->addWidget(status);
    auto* fxStatus=new QLabel(&dialog);fxStatus->setWordWrap(true);fxStatus->setTextFormat(Qt::PlainText);fxStatus->setTextInteractionFlags(Qt::TextSelectableByMouse);root->insertWidget(3,fxStatus);
    auto updateFxStatus=[&]{const auto message=catarina::processing::status(localPath);fxStatus->setText(message);fxStatus->setToolTip("FFmpeg: "+catarina::processing::executable()+"\nCache: "+catarina::processing::directory()+"\n"+message);};
    auto* fxTimer=new QTimer(&dialog);fxTimer->setInterval(1000);QObject::connect(fxTimer,&QTimer::timeout,&dialog,updateFxStatus);fxTimer->start();updateFxStatus();
    QObject::connect(fxProcess,&QPushButton::clicked,&dialog,[&]{catarina::processing::request(localPath,true);updateFxStatus();});
    // A onda recebe o espaço restante; comandos de transporte acima dela.
    bool refrainPlaying=false,cuePlaying=false; qint64 refrainLimit=-1,refrainBegin=-1;
    auto clearRefrainPreview=[&]{refrainPlaying=false;cuePlaying=false;refrainLimit=-1;refrainBegin=-1;hearRefrain->setText("OUVIR REFRÃO");};
    QObject::connect(fxConfig,&QPushButton::clicked,&dialog,[&]{clearRefrainPreview();player->stop();audio->setMuted(true);if(catarina::fileprefs::editBed(&dialog,localPath)){player->setSource(QUrl::fromLocalFile(localPath));fxPreview->setText("OUVIR PROCESSADO");status->setText("Configuração salva. Confira o status do tratamento.");refreshInheritance();updateFxStatus();}});
    QObject::connect(fxPreview,&QPushButton::clicked,&dialog,[&]{
        if(outputs->currentIndex()<=0||!play->isEnabled()){status->setText("Escolha uma saída PRÉ segura.");return;}
        clearRefrainPreview();player->stop();audio->setMuted(true);
        if(player->source().toLocalFile()!=localPath){player->setSource(QUrl::fromLocalFile(localPath));audio->setVolume(0.55);fxPreview->setText("OUVIR PROCESSADO");status->setText("Original selecionado. Clique em PRÉ-ESCUTAR.");return;}
        const auto selected=catarina::processing::select(localPath,catarina::stampaudio::playbackFile(localPath));
        if(!selected.processed){status->setText(catarina::processing::status(localPath));return;}
        player->setSource(QUrl::fromLocalFile(selected.path));audio->setVolume(0.55);fxPreview->setText("OUVIR ORIGINAL");status->setText("Processado selecionado. Clique em PRÉ-ESCUTAR.");
    });
    QObject::connect(outputs,&QComboBox::currentIndexChanged,&dialog,[=,&clearRefrainPreview](int index){
        clearRefrainPreview();
        player->stop();audio->setMuted(true);play->setEnabled(false);
        if(index<=0)return;
        for(const auto& device:QMediaDevices::audioOutputs()){
            if(device.id()!=outputs->currentData().toByteArray())continue;
            if(!forbiddenArDeviceId.isEmpty() && device.id()==forbiddenArDeviceId)return;
            audio->setDevice(device);play->setEnabled(true);
            status->setText("Saída escolhida: "+device.description()+" (volume da pré-escuta: 55%).");return;
        }
        status->setText("Placa de pré-escuta removida: selecione outra.");
    });
    auto* devices=new QMediaDevices(&dialog);
    QObject::connect(devices,&QMediaDevices::audioOutputsChanged,&dialog,[&]{
        const auto selected=outputs->currentData().toByteArray();
        if(selected.isEmpty())return;
        bool present=false;for(const auto& device:QMediaDevices::audioOutputs())if(device.id()==selected&&device.id()!=forbiddenArDeviceId)present=true;
        if(!present){audio->setMuted(true);clearRefrainPreview();player->stop();outputs->setCurrentIndex(0);status->setText("Saída PRÉ removida. Selecione outra saída.");}
    });
    QObject::connect(play,&QPushButton::clicked,&dialog,[=,&clearRefrainPreview]{
        clearRefrainPreview();
        if(outputs->currentIndex()<=0||!play->isEnabled())return;
        audio->setMuted(false);player->play();
    });
    QObject::connect(stop,&QPushButton::clicked,&dialog,[&]{clearRefrainPreview();player->stop();});
    QObject::connect(pause,&QPushButton::clicked,player,&QMediaPlayer::pause);
    auto* space=new QShortcut(QKeySequence(Qt::Key_Space),wave);
    space->setContext(Qt::WidgetShortcut);
    QObject::connect(space,&QShortcut::activated,&dialog,[=]{
        if(!play->isEnabled())return;
        if(player->playbackState()==QMediaPlayer::PlayingState)player->pause();
        else {audio->setMuted(false);player->play();}
    });
    QObject::connect(player,&QMediaPlayer::errorOccurred,&dialog,[=](QMediaPlayer::Error,const QString& msg){
        status->setText("Não foi possível pré-escutar: "+msg);
    });
    qint64 duration=0;
    qint64 cursor=0;
    auto updateWave=[&]{
        const qint64 startMs=qRound64(start->value()*1000);
        const qint64 finalMs=useEnd->isChecked()?qRound64(finish->value()*1000):duration;
        if(protectSpeech){
            mixPreview->setText("FALA PROTEGIDA: reprodução integral, sem mixagem automática.");
        }else if(useMix->isChecked()){
            mixPreview->setText("MIX SAÍDA INDIVIDUAL: próximo áudio no instante "+
                timeText(qRound64(mix->value()*1000))+" do arquivo.");
        }else if(!dryMode){
            mixPreview->setText("MIX SAÍDA PADRÃO: sem encaixe seco neste perfil. "
                "Confira o modo na Central de Mixagem.");
        }else if(finalMs>startMs){
            mixPreview->setText(QString("MIX SAÍDA PADRÃO: final útil %1 MENOS %2 s = %3. "
                "Valor herdado, não salvo como marcador individual.")
                .arg(timeText(finalMs)).arg(double(inheritedMs)/1000.0,0,'f',2)
                .arg(timeText(std::max(startMs,finalMs-inheritedMs))));
        }else{
            mixPreview->setText(QString("MIX SAÍDA PADRÃO: %1 s antes do final útil "
                "(aguardando duração do arquivo).")
                .arg(double(inheritedMs)/1000.0,0,'f',2));
        }
        inherited->setToolTip(warning->text()+"\n"+mixPreview->text());
        wave->setMarkers(qRound64(start->value()*1000),
            useEnd->isChecked()?std::optional<qint64>(qRound64(finish->value()*1000)):std::nullopt,
            useMix->isChecked()?std::optional<qint64>(qRound64(mix->value()*1000)):std::nullopt,
            useMixIn->isChecked()?std::optional<qint64>(qRound64(mixIn->value()*1000)):std::nullopt,
            useIntro->isChecked()?std::optional<qint64>(qRound64(introEnd->value()*1000)):std::nullopt,
            (!useMix->isChecked()||!useMixIn->isChecked())&&dryMode?
                std::optional<qint64>(inheritedMs):std::nullopt);
        wave->setRefrain(useRefrain->isChecked()?std::optional<qint64>(qRound64(refrainIn->value()*1000)):std::nullopt,
            useRefrain->isChecked()?std::optional<qint64>(qRound64(refrainOut->value()*1000)):std::nullopt);
    };
    // Keep the interval valid on every edit, before saving or listening.
    qint64 lastValidRefrainOut=qRound64(refrainOut->value()*1000);
    auto normalizeRefrain=[&](bool editingStart){
        const qint64 limit=duration>0?duration:86400000;
        const qint64 a=qRound64(refrainIn->value()*1000),b=qRound64(refrainOut->value()*1000);
        const auto r=catarina::editRefrainRange(a,b,limit,editingStart,
            prefs.value("biblioteca/refrainDurationSeconds",15).toInt(),lastValidRefrainOut);
        lastValidRefrainOut=r.endMs;
        if(!editingStart&&b<=a)status->setText("O final precisa ficar depois do início do refrão.");
        const QSignalBlocker blockIn(refrainIn),blockOut(refrainOut);
        refrainIn->setValue(double(r.startMs)/1000);refrainOut->setValue(double(r.endMs)/1000);
    };
    updateWave();
    for(auto* s:{start,finish,mix,mixIn,introEnd})
        QObject::connect(s,qOverload<double>(&QDoubleSpinBox::valueChanged),&dialog,[&](double){updateWave();});
    QObject::connect(refrainIn,qOverload<double>(&QDoubleSpinBox::valueChanged),&dialog,[&](double){normalizeRefrain(true);updateWave();});
    QObject::connect(refrainOut,qOverload<double>(&QDoubleSpinBox::valueChanged),&dialog,[&](double){normalizeRefrain(false);updateWave();});
    for(auto* check:{useEnd,useMix,useMixIn,useIntro,useRefrain})
        QObject::connect(check,&QCheckBox::toggled,&dialog,[&](bool){updateWave();});
    auto seek=[&](qint64 ms){
        cursor=duration>0?std::clamp<qint64>(ms,0,duration):std::max<qint64>(0,ms);
        wave->setCursor(cursor);
        position->setText(QString("CURSOR %1 / DURAÇÃO %2").arg(timeText(cursor),duration>0?timeText(duration):"pendente"));
    };
    wave->onSeek=[&](qint64 ms){seek(ms);};
    wave->onSeekCommit=[&](qint64 ms){clearRefrainPreview();seek(ms);player->setPosition(cursor);};
    wave->onMarkerSelect=[&](int which){selectCard(which);};
    const std::array<QDoubleSpinBox*,5> fields={start,finish,mix,mixIn,introEnd};
    const std::array<QCheckBox*,5> enabled={nullptr,useEnd,useMix,useMixIn,useIntro};
    for(int i=0;i<5;++i){
        QObject::connect(goButtons[i],&QPushButton::clicked,&dialog,[&,i]{selectCard(i);if(enabled[i]&&!enabled[i]->isChecked()){status->setText("Marcador individual não definido.");return;}const auto ms=qRound64((fields[i]->value()+(i==3?start->value():0))*1000);wave->onSeekCommit(ms);});
        QObject::connect(clearButtons[i],&QPushButton::clicked,&dialog,[&,i]{selectCard(i);if(enabled[i])enabled[i]->setChecked(false);else start->setValue(0);});
        QObject::connect(fields[i],qOverload<double>(&QDoubleSpinBox::valueChanged),&dialog,[&,i](double){selectCard(i);});
    }
    wave->onMarkerDrag=[&](int which,qint64 ms){
        const double sec=double(ms)/1000;
        switch(which){case 0:start->setValue(sec);break;case 1:finish->setValue(sec);break;
        case 2:mix->setValue(sec);break;case 3:mixIn->setValue(std::max(0.0,sec-start->value()));break;
        case 4:introEnd->setValue(sec);break;case 5:refrainIn->setValue(sec);break;case 6:refrainOut->setValue(sec);break;}
    };
    QObject::connect(markRefrainIn,&QPushButton::clicked,&dialog,[&]{useRefrain->setChecked(true);refrainIn->setValue(double(cursor)/1000);});
    QObject::connect(markRefrainOut,&QPushButton::clicked,&dialog,[&]{useRefrain->setChecked(true);refrainOut->setValue(double(cursor)/1000);});
    QObject::connect(hearRefrain,&QPushButton::clicked,&dialog,[&]{
        if(refrainPlaying){clearRefrainPreview();player->stop();return;}
        if(!play->isEnabled()||!player->isSeekable()){status->setText("Escolha uma saída PRÉ segura e aguarde o carregamento do áudio.");return;}
        const auto range=catarina::resolveRefrainRange(qRound64(refrainIn->value()*1000),qRound64(refrainOut->value()*1000),duration);
        if(!useRefrain->isChecked()||!range){status->setText("Marque um início e um final válidos para o refrão.");return;}
        player->pause();player->setPosition(range->startMs);refrainBegin=range->startMs;refrainLimit=range->endMs;
        refrainPlaying=true;hearRefrain->setText("PARAR REFRÃO");audio->setMuted(false);player->play();status->setText("Pré-escuta de refrão: "+timeText(refrainBegin)+" — "+timeText(refrainLimit));
    });
    auto knownDuration=[&](qint64 ms){
        if(ms>0){duration=ms;wave->setDuration(ms);seek(cursor);
            if(savedIn>=0&&savedOut<=savedIn&&qRound64(refrainIn->value()*1000)==savedIn&&qRound64(refrainOut->value()*1000)>ms&&savedIn<ms)refrainOut->setValue(double(ms)/1000);
            normalizeRefrain(true);updateWave();}
    };
    QObject::connect(player,&QMediaPlayer::durationChanged,&dialog,knownDuration);
    if(player->duration()>0)knownDuration(player->duration());
    QObject::connect(player,&QMediaPlayer::positionChanged,&dialog,[&](qint64 ms){
        if(refrainPlaying&&ms>=refrainLimit){
            if(!cuePlaying&&loopRefrain->isChecked()){player->setPosition(refrainBegin);return;}
            const bool wasCue=cuePlaying;clearRefrainPreview();player->stop();status->setText(wasCue?"Prévia finalizada.":"Refrão finalizado.");return;
        }
        if(player->playbackState()==QMediaPlayer::PlayingState&&!wave->isDragging())seek(ms);
    });
    QObject::connect(player,&QMediaPlayer::mediaStatusChanged,&dialog,[&](QMediaPlayer::MediaStatus state){
        if(state==QMediaPlayer::EndOfMedia&&refrainPlaying){const bool wasCue=cuePlaying;clearRefrainPreview();status->setText(wasCue?"Prévia finalizada.":"Refrão finalizado.");}
    });
    QObject::connect(setStart,&QPushButton::clicked,&dialog,[&]{start->setValue(double(cursor)/1000.0);});
    QObject::connect(setEnd,&QPushButton::clicked,&dialog,[&]{useEnd->setChecked(true);finish->setValue(double(cursor)/1000.0);});
    QObject::connect(setMix,&QPushButton::clicked,&dialog,[&]{useMix->setChecked(true);mix->setValue(double(cursor)/1000.0);});
    QObject::connect(setMixIn,&QPushButton::clicked,&dialog,[&]{
        useMixIn->setChecked(true);
        mixIn->setValue(double(std::max<qint64>(0,cursor-qRound64(start->value()*1000)))/1000.0);
    });
    QObject::connect(setIntro,&QPushButton::clicked,&dialog,[&]{
        useIntro->setChecked(true);introEnd->setValue(double(cursor)/1000.0);
    });
    QObject::connect(zoomIn,&QPushButton::clicked,wave,[=]{wave->zoom(1);wave->setFocus();});
    QObject::connect(zoomOut,&QPushButton::clicked,wave,[=]{wave->zoom(-1);wave->setFocus();});
    QObject::connect(zoomReset,&QPushButton::clicked,wave,[=]{wave->resetZoom();wave->setFocus();});
    // Shortcuts belong to the waveform: spin boxes keep their native arrows.
    auto markerShortcut=[&](Qt::Key key,QPushButton* button){
        auto* action=new QShortcut(QKeySequence(key),wave);action->setContext(Qt::WidgetShortcut);
        action->setAutoRepeat(false);QObject::connect(action,&QShortcut::activated,button,&QPushButton::click);
        button->setToolTip(button->toolTip()+QString(" | Atalho: %1 (foco na onda)").arg(QKeySequence(key).toString()));
    };
    markerShortcut(Qt::Key_1,setStart);markerShortcut(Qt::Key_2,setIntro);
    markerShortcut(Qt::Key_3,setMixIn);markerShortcut(Qt::Key_4,setMix);markerShortcut(Qt::Key_5,setEnd);
    markerShortcut(Qt::Key_I,markRefrainIn);markerShortcut(Qt::Key_O,markRefrainOut);markerShortcut(Qt::Key_R,hearRefrain);
    auto* guideRow=new QHBoxLayout;auto* guide=new QPushButton("MODO GUIADO",&dialog);auto* guideText=new QLabel("",&dialog);guideText->setWordWrap(true);guideRow->addWidget(guide);guideRow->addWidget(guideText,1);root->addLayout(guideRow);
    int guided=-1;const std::array<int,5> guideOrder={0,4,3,2,1};const QStringList guideHints={"Escolha o começo útil na onda e marque [1].","Indique o fim da intro [2], ou avance se não se aplica.","Marque o fim da sobreposição de entrada [3], ou mantenha o padrão.","Marque onde o próximo áudio deve entrar [4], ou mantenha o padrão.","Marque o final útil [5], ou deixe o arquivo terminar naturalmente."};
    QObject::connect(guide,&QPushButton::clicked,&dialog,[&]{guided=(guided+1)%6;if(guided==5){guided=-1;guideText->setText("Marcação concluída. Confira e salve.");guide->setText("MODO GUIADO");return;}selectCard(guideOrder[guided]);guideText->setText(QString("%1/5 — ").arg(guided+1)+guideHints[guided]);guide->setText("PRÓXIMO PASSO");});
    auto* hints=new QLabel("↑↓ Zoom  •  ←→ Navegar  •  Espaço Play/Pausa  •  I/O Refrão  •  R Ouvir",&dialog);
    hints->setWordWrap(true);root->addWidget(hints);wave->setFocus();
    // Carimbos são projetos independentes. A cópia renderizada é opcional e nunca substitui o áudio original.
    using catarina::stampaudio::Stamp;
    QList<Stamp> stamps=catarina::stampaudio::load(recordId);
    QString preparedStampPath,preparedStampSignature;bool saveJob=false;QPushButton* saveButton=nullptr;
    auto* stampBox=new QGroupBox("CARIMBOS",&dialog);auto* stampLayout=new QVBoxLayout(stampBox);
    stampLayout->setContentsMargins(3,4,3,3);stampLayout->setSpacing(2);
    auto* stampRow=new QHBoxLayout;auto* stampList=new QComboBox(stampBox);stampList->setMinimumWidth(160);stampList->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);stampList->setMinimumContentsLength(14);
    auto* stampAdd=new QPushButton("+ VINHETA",stampBox);auto* stampRemove=new QPushButton("REMOVER",stampBox);auto* stampAt=new QPushButton("NO CURSOR",stampBox);
    auto* stampPreview=new QPushButton("TESTAR CARIMBO",stampBox);auto* stampDuplicate=new QPushButton("DUPLICAR",stampBox);stampBox->setStyleSheet("QGroupBox{border:1px solid #ae357d;margin-top:10px;}QGroupBox::title{color:#e989bf;subcontrol-origin:margin;}");stampAdd->setIcon(catarina::icons::icon("vinheta"));stampPreview->setIcon(catarina::icons::icon("headphones"));
    stampRow->addWidget(stampList,1);stampRow->addWidget(stampAdd);stampRow->addWidget(stampDuplicate);stampRow->addWidget(stampRemove);stampRow->addWidget(stampAt);stampRow->addWidget(stampPreview);stampLayout->addLayout(stampRow);
    auto* params=new QHBoxLayout;auto* stampEnabled=new QCheckBox("Ativo",stampBox);params->addWidget(stampEnabled);
    auto* stampPosition=new QDoubleSpinBox(stampBox);stampPosition->setDecimals(3);stampPosition->setRange(0,720);stampPosition->setSingleStep(.1);stampPosition->setSuffix(" s");
    auto param=[&](const QString& label,int min,int max,const QString& suffix){auto* v=new QSpinBox(stampBox);v->setRange(min,max);v->setSuffix(suffix);params->addWidget(new QLabel(label,stampBox));params->addWidget(v);return v;};
    params->addWidget(new QLabel("Posição",stampBox));params->addWidget(stampPosition);
    auto* stampVolume=param("Vinheta",0,200," %");auto* stampMusic=param("Áudio base",0,100," %");auto* stampIn=param("Fade IN",0,5000," ms");auto* stampOut=param("Fade OUT",0,5000," ms");
    params->addStretch();stampLayout->addLayout(params);root->addWidget(stampBox);stampBox->setVisible(true);
    auto stampCancel=std::make_shared<std::atomic_bool>(false);
    auto stampTemp=std::make_shared<QTemporaryDir>();
    auto* stampPlayer=new QMediaPlayer(&dialog);auto* stampOutput=new QAudioOutput(&dialog);stampOutput->setMuted(true);stampOutput->setVolume(.55);stampPlayer->setAudioOutput(stampOutput);
    bool stampBusy=false,previewJob=false,stampStopping=false,stampAwaiting=false;int stampSerial=0;qint64 stampPreviewPosition=0;
    auto* stampWatcher=new QFutureWatcher<catarina::stampaudio::Result>(&dialog);
    auto stopStamp=[&]{if(stampStopping)return;stampStopping=true;stampAwaiting=false;if(stampBusy&&previewJob){stampCancel->store(true);}stampOutput->setMuted(true);stampPlayer->stop();stampPlayer->setSource(QUrl());if(!stampBusy)stampPreview->setText("TESTAR CARIMBO");stampStopping=false;};
    auto refreshStamp=[&]{const int idx=stampList->currentIndex();const bool valid=idx>=0&&idx<stamps.size();
        const QSignalBlocker b0(stampEnabled),b1(stampPosition),b2(stampVolume),b3(stampMusic),b4(stampIn),b5(stampOut);
        if(valid){const auto& st=stamps[idx];stampEnabled->setChecked(st.enabled);stampPosition->setValue(st.position/1000.);stampVolume->setValue(st.volume);stampMusic->setValue(st.music);stampIn->setValue(st.fadeIn);stampOut->setValue(st.fadeOut);}
        for(QWidget* w:QList<QWidget*>{stampEnabled,stampPosition,stampVolume,stampMusic,stampIn,stampOut,stampRemove,stampAt})w->setEnabled(valid&&!stampBusy);
        stampDuplicate->setEnabled(valid&&!stampBusy&&stamps.size()<8);stampAdd->setEnabled(!stampBusy&&stamps.size()<8);stampPreview->setEnabled(!stampBusy&&!stamps.isEmpty());stampList->setEnabled(!stampBusy);
        wave->setStamps(stamps,idx,!stamps.isEmpty());};
    auto rebuildStamp=[&](int idx){const QSignalBlocker block(stampList);stampList->clear();for(const auto& st:stamps)stampList->addItem(QFileInfo(st.path).fileName());stampList->setCurrentIndex(idx);refreshStamp();};
    auto changeStamp=[&]{const int idx=stampList->currentIndex();if(stampBusy||idx<0||idx>=stamps.size())return;stopStamp();auto& st=stamps[idx];st.enabled=stampEnabled->isChecked();st.position=qRound64(stampPosition->value()*1000);st.volume=stampVolume->value();st.music=stampMusic->value();st.fadeIn=stampIn->value();st.fadeOut=stampOut->value();wave->setStamps(stamps,idx,true);};
    QObject::connect(stampList,&QComboBox::currentIndexChanged,&dialog,[&](int){refreshStamp();});
    QObject::connect(stampEnabled,&QCheckBox::toggled,&dialog,[&](bool){changeStamp();});
    QObject::connect(stampPosition,qOverload<double>(&QDoubleSpinBox::valueChanged),&dialog,[&](double){changeStamp();});
    for(auto* spin:{stampVolume,stampMusic,stampIn,stampOut})QObject::connect(spin,qOverload<int>(&QSpinBox::valueChanged),&dialog,[&](int){changeStamp();});
    QObject::connect(stampAdd,&QPushButton::clicked,&dialog,[&]{QFileDialog chooser(&dialog,"Escolher vinheta do Acervo",QFileInfo(localPath).absolutePath(),"Áudios (*.wav *.mp3 *.flac *.ogg *.m4a *.aac *.opus)");chooser.setFileMode(QFileDialog::ExistingFile);chooser.setOption(QFileDialog::DontUseNativeDialog);auto urls=chooser.sidebarUrls();catarina::catalog::FolderRegistry registry;std::string reason;if(registry.load(registeredFoldersFile(),reason)){for(const auto& entry:registry.folders())if(entry.category=="VINHETA"||entry.category=="JINGLE") {const auto url=QUrl::fromLocalFile(catarinaText(entry.path));if(!urls.contains(url))urls.append(url);}}chooser.setSidebarUrls(urls);const auto path=chooser.exec()==QDialog::Accepted?chooser.selectedFiles().value(0):QString();if(path.isEmpty()||stamps.size()>=8)return;stopStamp();Stamp st;st.path=path;st.position=std::min<qint64>(720000,cursor);stamps.append(st);rebuildStamp(stamps.size()-1);});
    wave->onStampSelect=[&](int i){if(!stampBusy)stampList->setCurrentIndex(i);};
    QObject::connect(stampDuplicate,&QPushButton::clicked,&dialog,[&]{const int idx=stampList->currentIndex();if(stampBusy||idx<0||idx>=stamps.size()||stamps.size()>=8)return;stopStamp();const Stamp copy=stamps[idx];stamps.append(copy);rebuildStamp(stamps.size()-1);});
    QObject::connect(stampRemove,&QPushButton::clicked,&dialog,[&]{const int idx=stampList->currentIndex();if(idx<0||idx>=stamps.size())return;stopStamp();stamps.removeAt(idx);rebuildStamp(std::min(idx,int(stamps.size())-1));});
    QObject::connect(stampAt,&QPushButton::clicked,&dialog,[&]{stampPosition->setValue(cursor/1000.);});
    wave->onStampDrag=[&](qint64 ms){if(stampBusy)return;const int idx=stampList->currentIndex();if(idx<0||idx>=stamps.size())return;const auto max=duration>0?std::max<qint64>(0,duration-stamps[idx].duration):720000;stampPosition->setValue(std::min(ms,max)/1000.);};
    QObject::connect(outputs,&QComboBox::currentIndexChanged,&dialog,[&](int){stopStamp();});
    QObject::connect(devices,&QMediaDevices::audioOutputsChanged,&dialog,[&]{stopStamp();});
    QObject::connect(play,&QPushButton::clicked,&dialog,[&]{stopStamp();});QObject::connect(stop,&QPushButton::clicked,&dialog,[&]{stopStamp();});QObject::connect(hearRefrain,&QPushButton::clicked,&dialog,[&]{stopStamp();});QObject::connect(space,&QShortcut::activated,&dialog,[&]{stopStamp();});
    QObject::connect(stampPlayer,&QMediaPlayer::mediaStatusChanged,&dialog,[&](auto state){if(state==QMediaPlayer::EndOfMedia)stopStamp();else if(stampAwaiting&&state==QMediaPlayer::LoadedMedia){stampAwaiting=false;if(stampPlayer->isSeekable())stampPlayer->setPosition(stampPreviewPosition);stampOutput->setMuted(false);stampPlayer->play();}});
    QObject::connect(stampPlayer,&QMediaPlayer::errorOccurred,&dialog,[&](auto,const QString& msg){stopStamp();status->setText("Carimbo: "+msg);});
    QObject::connect(stampWatcher,&QFutureWatcher<catarina::stampaudio::Result>::finished,&dialog,[&]{stampBusy=false;const auto result=stampWatcher->result();for(int i=0;i<result.durations.size()&&i<stamps.size();++i)stamps[i].duration=result.durations[i];refreshStamp();stampPreview->setText("TESTAR CARIMBO");
        if(!result.error.isEmpty()){saveJob=false;preparedStampPath.clear();status->setText("Carimbo: "+result.error);return;}
        if(saveJob){saveJob=false;preparedStampPath=result.path;if(saveButton)saveButton->click();return;}
        const QString clipping=result.clipped?QString(" | %1 amostras saturadas: reduza os volumes.").arg(result.clipped):QString();
        status->setText((previewJob?QString("Carimbo pronto para pré-escuta."):QString("Carimbo preparado."))+clipping);
        if(previewJob&&!stampCancel->load()&&play->isEnabled()&&outputs->currentIndex()>0){const auto selected=outputs->currentData().toByteArray();for(const auto& dev:QMediaDevices::audioOutputs())if(dev.id()==selected&&dev.id()!=forbiddenArDeviceId){clearRefrainPreview();player->stop();stampOutput->setDevice(dev);stampOutput->setMuted(true);const int selectedStamp=stampList->currentIndex();stampPreviewPosition=selectedStamp>=0&&selectedStamp<stamps.size()?std::max<qint64>(0,stamps[selectedStamp].position-2000):0;stampAwaiting=true;stampPlayer->setSource(QUrl::fromLocalFile(result.path));stampPreview->setText("PARAR CARIMBO");break;}}
    });
    auto renderStamp=[&](bool preview,const QString& target){if(stampBusy||target.isEmpty()||stamps.isEmpty())return;stopStamp();clearRefrainPreview();player->stop();stampBusy=true;previewJob=preview;stampCancel=std::make_shared<std::atomic_bool>(false);refreshStamp();stampPreview->setText("PROCESSANDO…");status->setText("Preparando áudio temporário (original preservado)...");
        const auto recipe=stamps;const auto token=stampCancel;const auto temp=stampTemp;
        // Dedicated low-priority pool, never in the audio callback.
        stampWatcher->setFuture(QtConcurrent::run(catarina::stampaudio::pool(),[localPath,recipe,target,token,temp]{return catarina::stampaudio::render(localPath,recipe,target,token);}));};
    QObject::connect(stampPreview,&QPushButton::clicked,&dialog,[&]{if(stampPlayer->playbackState()!=QMediaPlayer::StoppedState||!stampPlayer->source().isEmpty()){stopStamp();return;}if(!play->isEnabled()){status->setText("Escolha uma saída PRÉ diferente do AR.");return;}if(!stampTemp->isValid()){status->setText("Pasta temporária indisponível.");return;}renderStamp(true,stampTemp->filePath(QString("preview-%1.wav").arg(++stampSerial)));});
    rebuildStamp(stamps.isEmpty()?-1:0);
    // Audicao dos limites editados, sem simular um segundo deck inexistente.
    auto* cueRow=new QHBoxLayout;auto* testIn=new QPushButton("OUVIR ENTRADA",&dialog);auto* testOut=new QPushButton("OUVIR SAÍDA",&dialog);
    testIn->setIcon(catarina::icons::icon("headphones"));testOut->setIcon(catarina::icons::icon("headphones"));cueRow->addWidget(testIn);cueRow->addWidget(testOut);cueRow->addStretch();root->addLayout(cueRow);
    auto listenCue=[&](bool outgoing){
        if(forbiddenArDeviceId.isEmpty()||!play->isEnabled()||!player->isSeekable()||duration<=0){status->setText("Escolha uma saída PRÉ segura e aguarde o áudio.");return;}
        if(stampBusy)return;stopStamp();clearRefrainPreview();
        const qint64 begin=std::clamp<qint64>(qRound64(start->value()*1000),0,duration);
        const qint64 end=std::clamp<qint64>(useEnd->isChecked()?qRound64(finish->value()*1000):duration,begin,duration);
        const qint64 point=std::clamp<qint64>(useMix->isChecked()?qRound64(mix->value()*1000):end-(dryMode?inheritedMs:0),begin,end);
        const qint64 from=outgoing?std::max(begin,point-3000):begin;
        const qint64 to=outgoing?end:std::min(end,begin+std::max<qint64>(5000,qRound64(mixIn->value()*1000)+2000));
        if(to<=from){status->setText("Trecho inválido: revise os marcadores.");return;}
        player->pause();player->setPosition(from);refrainPlaying=true;cuePlaying=true;refrainBegin=from;refrainLimit=to;audio->setMuted(false);player->play();status->setText("Prévia do trecho, sem segundo áudio: "+timeText(from)+" — "+timeText(to));
    };
    QObject::connect(testIn,&QPushButton::clicked,&dialog,[&]{listenCue(false);});QObject::connect(testOut,&QPushButton::clicked,&dialog,[&]{listenCue(true);});
    auto* bottom=new QHBoxLayout;
    auto* mixSettings=new QPushButton("MIXAGEM (TRANSIÇÕES)",&dialog);
    auto* save=new QPushButton("SALVAR MARCADORES E CARIMBOS",&dialog);saveButton=save;
    auto* cancel=new QPushButton("FECHAR SEM SALVAR",&dialog);
    bottom->addWidget(mixSettings);bottom->addStretch();bottom->addWidget(save);bottom->addWidget(cancel);root->addLayout(bottom);
    QObject::connect(mixSettings,&QPushButton::clicked,&dialog,[&]{
        showAudioMixDialog(&dialog,recordId,title,type);
        refreshInheritance();
        if(!useMixIn->isChecked()){
            MixStore::State latest;QString reason;
            if(MixStore::load(MixStore::path(),latest,reason))
                mixIn->setValue(double(MixStore::effective(latest,recordId,type).overlapMs)/1000.0);
        }
        updateWave();
    });
    QObject::connect(cancel,&QPushButton::clicked,&dialog,&QDialog::reject);
    QObject::connect(save,&QPushButton::clicked,&dialog,[&]{
        if(stampBusy){status->setText("Aguarde a renderização ou feche sem salvar para cancelar.");return;}
        catarina::AudioMarkers edited=current;
        edited.usefulStartMs=qRound64(start->value()*1000);
        edited.usefulEndMs=useEnd->isChecked()?std::optional<qint64>(qRound64(finish->value()*1000)):std::nullopt;
        edited.mixPointMs=useMix->isChecked()?std::optional<qint64>(qRound64(mix->value()*1000)):std::nullopt;
        edited.mixInDurationMs=useMixIn->isChecked()?
            std::optional<qint64>(qRound64(mixIn->value()*1000)):std::nullopt;
        edited.introEndMs=useIntro->isChecked()?
            std::optional<qint64>(qRound64(introEnd->value()*1000)):std::nullopt;
        std::string err;
        const auto limits=duration>0?std::optional<std::int64_t>(duration):std::nullopt;
        if(!catarina::validateMarkers(edited,limits,err)){
            QMessageBox::warning(&dialog,"Marcador recusado",QString::fromStdString(err));return;
        }
        const auto in=qRound64(refrainIn->value()*1000),out=qRound64(refrainOut->value()*1000);
        if(type==catarina::ItemType::Music&&useRefrain->isChecked()&&(in<0||out<=in||(duration>0&&out>duration))){
            QMessageBox::warning(&dialog,"Refrão inválido","O final do refrão deve ficar depois do início e dentro do áudio.");return;
        }
        // Prepare immutable playback source before committing markers. No export dialog.
        const bool activeStamp=catarina::stampaudio::hasActive(stamps);
        const auto recipe=catarina::stampaudio::recipeSignature(localPath,stamps);
        if(activeStamp){
            if(recipe.isEmpty()){status->setText("Carimbo: arquivo de áudio ausente.");return;}
            if(preparedStampSignature!=recipe||preparedStampPath.isEmpty()){
                const auto existing=catarina::stampaudio::cachePath(localPath);
                if(!existing.isEmpty()&&catarina::stampaudio::readMeta(existing).value("recipe").toString()==recipe){preparedStampPath=existing;preparedStampSignature=recipe;}
                else {const auto target=catarina::stampaudio::newCacheTarget();if(target.isEmpty()){status->setText("Carimbo: cache indisponível.");return;}preparedStampSignature=recipe;preparedStampPath.clear();saveJob=true;renderStamp(false,target);status->setText("Preparando carimbo para reprodução automática...");return;}
            }
        }
        QString saveError;
        if(!MarkerStore::update(storePath,edited,saveError)){
            QMessageBox::critical(&dialog,"Marcadores preservados",saveError);return;
        }
        if(!catarina::stampaudio::publish(localPath,stamps,preparedStampPath,preparedStampSignature)){
            status->setText("Falha ao ativar carimbo; versão anterior preservada.");return;
        }
        catarina::stampaudio::save(recordId,stamps);
        QSettings settings;
        if(type==catarina::ItemType::Music&&useRefrain->isChecked()){
            // Saving other markers must not promote an unchanged automatic suggestion to a manual override.
            if(manualIn>=0||!suggested||in!=suggested->startMs||out!=suggested->endMs){settings.setValue(refrainKey,in);settings.setValue(refrainKey+"_end",out);}
            settings.remove(refrainKey+"_disabled");
        }
        else if(type==catarina::ItemType::Music){settings.remove(refrainKey);settings.remove(refrainKey+"_end");if(savedIn>=0)settings.setValue(refrainKey+"_disabled",true);}
        settings.sync();
        if(settings.status()!=QSettings::NoError){QMessageBox::warning(&dialog,"Refrão","Marcadores salvos, mas houve falha ao gravar o refrão.");return;}
        dialog.accept();
    });

    // Draw actual selected file, not an estimated gain. Cancel stale analysis on source changes.
    std::shared_ptr<catarina::markerwave::Job> waveJob;
    auto* waveProgress=new QTimer(&dialog);waveProgress->setInterval(250);
    QObject::connect(waveProgress,&QTimer::timeout,&dialog,[&]{
        if(!waveJob)return;const auto ms=waveJob->ms.load();const auto total=player->duration();
        analysisStatus->setText("Forma de onda: analisando "+timeText(ms)+(total>0?QString(" (%1%)").arg(std::min<qint64>(99,ms*100/total)):QString()));
    });
    auto refreshWave=[&](const QString& path){
        if(waveJob)waveJob->cancel.store(true);waveProgress->stop();
        const auto signature=catarina::refrain::stamp(path);const auto cached=catarina::refrain::readWave(signature);
        const auto label=path==localPath?QStringLiteral("Original"):QStringLiteral("Processado");
        if(!cached.left.isEmpty()){waveJob.reset();if(cached.duration>0)knownDuration(cached.duration);wave->setPeaks(cached.left,cached.right);analysisStatus->setText(label+": onda em cache");return;}
        wave->setPeaks(QVector<float>{},QVector<float>{});
        waveJob=std::make_shared<catarina::markerwave::Job>();const auto token=waveJob;
        auto* watcher=new QFutureWatcher<catarina::markerwave::Result>(&dialog);
        QObject::connect(watcher,&QFutureWatcher<catarina::markerwave::Result>::finished,&dialog,[&,watcher,token,path,label]{
            const auto result=watcher->result();watcher->deleteLater();
            if(token!=waveJob||token->cancel.load()||QFileInfo(player->source().toLocalFile()).absoluteFilePath()!=QFileInfo(path).absoluteFilePath())return;
            waveProgress->stop();if(result.wave.left.isEmpty()){analysisStatus->setText("Forma de onda indisponível: "+result.error);return;}
            if(result.wave.duration>0){const auto mediaDuration=player->duration();knownDuration(mediaDuration>0?mediaDuration:result.wave.duration);}
            wave->setPeaks(result.wave.left,result.wave.right);analysisStatus->setText(label+": "+timeText(result.wave.duration)+" analisados");
        });
        waveProgress->start();watcher->setFuture(QtConcurrent::run(catarina::markerwave::pool(),[path,signature,token]{return catarina::markerwave::decode(path,signature,0,token);}));
    };
    QObject::connect(player,&QMediaPlayer::sourceChanged,&dialog,[&](const QUrl& url){if(url.isLocalFile())refreshWave(url.toLocalFile());});
    // Conectar durationChanged/sourceChanged antes de carregar: sinais iniciais nao se perdem.
    player->setSource(QUrl::fromLocalFile(localPath));
    if(!waveJob&&analysisStatus->text().contains("aguardando"))refreshWave(player->source().toLocalFile());
    // Compact locally; never affect other windows or audio behavior.
    for(auto* layout:dialog.findChildren<QLayout*>()){layout->setSpacing(3);}
    for(auto* button:dialog.findChildren<QPushButton*>()){
        button->setAutoDefault(false);button->setDefault(false);
        button->setMinimumHeight(0);button->setMaximumHeight(24);
        button->setStyleSheet(button->styleSheet()+";padding:2px 5px;font-size:10px;min-height:0px;");
    }
    for(auto* check:dialog.findChildren<QCheckBox*>()){
        check->setStyleSheet("font-size:10px;spacing:3px;QCheckBox::indicator{width:12px;height:12px;}");
    }
    for(auto* spin:dialog.findChildren<QAbstractSpinBox*>()){
        spin->setMinimumHeight(0);spin->setMaximumHeight(23);
        spin->setStyleSheet("font-size:10px;padding:1px;");
    }
    guide->hide();guideText->hide();hints->hide();
    markRefrainIn->hide();markRefrainOut->hide();
    const bool saved=dialog.exec()==QDialog::Accepted;
    stampCancel->store(true);QObject::disconnect(stampWatcher,nullptr,&dialog,nullptr);QObject::disconnect(stampPlayer,nullptr,&dialog,nullptr);stopStamp();
    QObject::disconnect(player,nullptr,&dialog,nullptr);
    if(waveJob)waveJob->cancel.store(true);waveProgress->stop();fxTimer->stop();clearRefrainPreview();audio->setMuted(true);player->stop();
    QObject::disconnect(devices,nullptr,&dialog,nullptr);
    return saved;
}
