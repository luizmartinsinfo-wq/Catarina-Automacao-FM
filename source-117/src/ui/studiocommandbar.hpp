#pragma once

// R21S - barra visual unica; independente da Timeline e do motor de audio.
// Nao usa moc/Q_OBJECT. Os callbacks continuam sendo os da MainWindow.
#include "studiovisual.hpp"
#include <QApplication>
#include <QColor>
#include <QDrag>
#include <QDragEnterEvent>
#include <QFrame>
#include <QFont>
#include <QDropEvent>
#include <QHash>
#include <QHBoxLayout>
#include <QIcon>
#include <QKeySequence>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QScrollArea>
#include <QStringList>
#include <QVector>
#include <QSettings>
#include <QToolButton>
#include <QWidget>
#include <algorithm>
#include <functional>

namespace catarina::commands {
struct Spec { const char* id; const char* name; const char* tip; const char* color; bool essential; };
inline const QVector<Spec>& specs(){
    static const QVector<Spec> all={
        {"play","INICIAR","Iniciar a grade principal","#54d566",true},
        {"pause","PAUSAR","Pausar ou continuar a grade","#54d566",true},
        {"next","PRÓXIMO","Avançar para o próximo áudio","#54d566",true},
        {"stop","STOP","Parar o AR com a proteção de confirmação","#54d566",true},
        {"volume","VOLUME","Abrir configuração de volumes e saídas","#f5cf77",false},
        {"up","SUBIR","Mover item futuro selecionado para cima","#74dda5",false},
        {"down","DESCER","Mover item futuro selecionado para baixo","#74dda5",false},
        {"audio","+ ÁUDIO","Adicionar áudio na grade","#62d9bd",false},
        {"insertPause","+ PAUSA","Inserir PAUSA programada na grade","#f5cf77",false},
        {"center","CENTRALIZAR","Centralizar NO AR (T)","#79d6ff",false},
        {"delete","EXCLUIR","Excluir somente item futuro selecionado (Delete)","#ff5656",true}
    };
    return all;
}
inline QStringList defaultOrder(){QStringList result;for(const auto& s:specs())result<<QString::fromLatin1(s.id);return result;}
inline QStringList normalizedOrder(const QStringList& raw){
    QStringList result;
    for(const auto& id:raw)if(defaultOrder().contains(id)&&!result.contains(id))result<<id;
    for(const auto& id:defaultOrder())if(!result.contains(id))result<<id;
    return result;
}
inline QStringList order(){return normalizedOrder(QSettings().value("barra_comandos/ordem").toStringList());}
inline void move(const QString& source,const QString& target){
    if(source==target||!defaultOrder().contains(source)||!defaultOrder().contains(target))return;
    auto list=order();list.removeAll(source);list.insert(list.indexOf(target),source);
    QSettings().setValue("barra_comandos/ordem",list);
}
inline bool visible(const Spec& s){return s.essential||QSettings().value("barra_comandos/visivel/"+QString::fromLatin1(s.id),true).toBool();}

inline QIcon icon(const QString& id,QColor color,bool glowing){
    QPixmap pix(104,104);pix.fill(Qt::transparent);
    QPainter p(&pix);p.setRenderHint(QPainter::Antialiasing);
    // R21U: o brilho antigo desenhava elipses/linhas que NÃO faziam parte
    // do pictograma (o "fantasma" visto atrás dos ícones).
    // Preservar o desenho limpo; realçar somente o contorno no hover do tile.
    Q_UNUSED(glowing);
    QPen pen(color,8,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin);p.setPen(pen);p.setBrush(color);
    if(id=="play"){
        QPolygonF tri;tri<<QPointF(26,17)<<QPointF(80,52)<<QPointF(26,87);p.drawPolygon(tri);
    }else if(id=="pause"){
        p.drawRoundedRect(QRectF(23,20,18,65),4,4);p.drawRoundedRect(QRectF(61,20,18,65),4,4);
    }else if(id=="next"){
        QPolygonF tri;tri<<QPointF(19,18)<<QPointF(68,52)<<QPointF(19,86);p.drawPolygon(tri);p.drawRoundedRect(QRectF(74,18,11,68),3,3);
    }else if(id=="stop"){
        p.drawRoundedRect(QRectF(20,20,64,64),6,6);
    }else if(id=="up"||id=="down"){
        p.setBrush(Qt::NoBrush);for(int j=0;j<2;++j){const int y=30+j*34;
            QPainterPath line; if(id=="up")line.moveTo(16,y+17),line.lineTo(52,y-12),line.lineTo(88,y+17);
            else line.moveTo(16,y-12),line.lineTo(52,y+17),line.lineTo(88,y-12);p.drawPath(line);}
    }else if(id=="delete"){
        p.setBrush(Qt::NoBrush);p.setPen(QPen(color,10,Qt::SolidLine,Qt::RoundCap));p.drawLine(19,19,85,85);p.drawLine(85,19,19,85);
    }else if(id=="home"){
        p.setBrush(Qt::NoBrush);QPainterPath roof;roof.moveTo(13,46);roof.lineTo(52,13);roof.lineTo(91,46);p.drawPath(roof);
        QPainterPath house;house.moveTo(24,43);house.lineTo(24,88);house.lineTo(43,88);house.lineTo(43,63);house.lineTo(61,63);house.lineTo(61,88);house.lineTo(80,88);house.lineTo(80,43);p.drawPath(house);
    }else if(id=="duration"){
        p.setBrush(Qt::NoBrush);p.drawEllipse(QRectF(14,14,76,76));p.drawLine(52,52,52,29);p.drawLine(52,52,69,59);
    }else if(id=="markers"){
        p.setBrush(Qt::NoBrush);p.setPen(QPen(color,6,Qt::SolidLine,Qt::RoundCap));
        p.drawLine(18,53,18,76);p.drawLine(30,38,30,88);p.drawLine(42,48,42,79);p.drawLine(66,48,66,79);p.drawLine(78,38,78,88);p.drawLine(90,53,90,76);
        p.setPen(Qt::NoPen);p.setBrush(color);QPolygonF flag;flag<<QPointF(44,14)<<QPointF(69,14)<<QPointF(56,30);p.drawPolygon(flag);p.drawRect(QRectF(53,26,6,67));
    }else if(id=="refrain"||id=="refrainAdd"){
        p.drawLine(57,12,57,49);p.drawLine(57,12,80,23);p.drawEllipse(QRectF(32,43,26,15));
        QFont f=p.font();f.setBold(true);f.setPixelSize(23);p.setFont(f);p.setPen(color);
        p.drawText(QRectF(1,65,102,34),Qt::AlignCenter,QStringLiteral("REFRÃO"));
        if(id=="refrainAdd"){p.setPen(QPen(color,6,Qt::SolidLine,Qt::RoundCap));p.drawLine(85,32,85,55);p.drawLine(74,43,96,43);}
    }else if(id=="volume"){
        QPolygonF sp;sp<<QPointF(18,40)<<QPointF(34,40)<<QPointF(54,24)<<QPointF(54,80)<<QPointF(34,65)<<QPointF(18,65);p.drawPolygon(sp);
        p.setBrush(Qt::NoBrush);p.drawArc(QRectF(44,25,40,56),-68*16,136*16);p.drawArc(QRectF(37,12,59,80),-69*16,138*16);
    }else if(id=="center"){
        p.setBrush(Qt::NoBrush);p.drawEllipse(QRectF(25,25,54,54));p.drawLine(52,9,52,95);p.drawLine(9,52,95,52);p.setBrush(color);p.drawEllipse(QRectF(46,46,12,12));
    }else if(id=="txt"){
        p.setBrush(Qt::NoBrush);p.drawRoundedRect(QRectF(19,14,66,76),6,6);
        QFont font=p.font();font.setBold(true);font.setPixelSize(25);p.setFont(font);p.setPen(color);p.drawText(QRect(22,34,61,32),Qt::AlignCenter,"TXT");
    }else if(id=="audio"||id=="insertPause"){
        if(id=="audio"){
            p.setPen(QPen(color,8,Qt::SolidLine,Qt::RoundCap));p.drawLine(55,20,55,70);p.drawLine(55,20,78,26);p.drawEllipse(QRectF(30,62,26,19));
        }else{
            p.setBrush(Qt::NoBrush);p.drawEllipse(QRectF(17,17,68,68));p.setBrush(color);
            p.drawRoundedRect(QRectF(38,34,8,36),2,2);p.drawRoundedRect(QRectF(59,34,8,36),2,2);
        }
        p.setPen(QPen(QColor("#ffffff"),5));p.drawLine(84,10,84,35);p.drawLine(71,22,97,22);
    }
    return QIcon(pix);
}
// Shared appearance: AR and preview retain independent actions.
struct TileLook {
    QString style; int barHeight,size; bool labels,glow; QColor own,warning;
    explicit TileLook(const QSettings& s):style(s.value("barra_comandos/estilo","moderno").toString()),
        barHeight(std::clamp(s.value("studio/comandos_altura",61).toInt(),51,94)),
        size(std::min(std::clamp(s.value("barra_comandos/tamanho",54).toInt(),32,74),
            std::max(28,barHeight-(s.value("barra_comandos/nomes",false).toBool()?31:18)))),
        labels(s.value("barra_comandos/nomes",false).toBool()),glow(s.value("barra_comandos/brilho",true).toBool()),
        own(s.value("barra_comandos/cor_principal","#54d566").toString()),warning(s.value("barra_comandos/cor_alerta","#ff5656").toString()){}
    int width() const{return std::max(size+11,labels?92:0);}
    int height() const{return labels?size+28:size+9;}
    int stripHeight() const{return std::max(barHeight,height()+5);}
    void apply(QToolButton* b,const QString& id,QColor c,bool alert=false) const{
        if(style=="monocromatico")c=QColor("#d9ebf5");
        else if(style=="personalizado")c=alert?warning:own;
        else if(style=="classico")c=alert?warning:QColor("#45c84c");
        if(b->property("commandColor").isValid()){const QColor preview(QSettings().value("visual/preview_icones").toString());if(preview.isValid())c=preview;}
        b->setIcon(icon(id,c,glow&&style!="compacto"));b->setIconSize(QSize(size,size));
        b->setToolButtonStyle(labels?Qt::ToolButtonTextUnderIcon:Qt::ToolButtonIconOnly);
        b->setMinimumSize(width(),height());b->setMaximumWidth(154);b->setFixedHeight(height());
        b->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        const QSettings settings;const auto theme=catarina::visual::base(settings);
        const QString fallback=style=="classico"?"#25272b":style=="compacto"?"#1a2939":catarina::visual::themeId(settings)=="original"?"#203548":QString(theme.header);
        const QString bg=catarina::visual::color(settings,"visual/comandos_fundo",fallback);
        b->setStyleSheet(QString("QToolButton{border:1px solid %1; background:%2;"
            "border-radius:9px;color:%6;font-size:10px;font-weight:800;padding:2px;}"
            "QToolButton:hover{background:%4;border:%5 solid %3;}"
            "QToolButton:pressed,QToolButton:checked{background:#315a52;}")
            .arg(style=="compacto"?"#23384a":"#496176",bg,c.name(),glow?"#345a6e":"#294457",glow?"2px":"1px").arg(catarina::visual::foreground(bg)));
    }
};

}

class StudioCommandTile final:public QToolButton{
public:
    QString commandId;
    QString mimeType="application/x-catarina-commandbar";
    bool reorderEnabled=true;
    bool customizeOnly=false;
    std::function<void(const QString&,const QString&)> moved;
    explicit StudioCommandTile(const QString& id,QWidget* parent=nullptr):QToolButton(parent),commandId(id){
        setAcceptDrops(true);setCursor(Qt::PointingHandCursor);
    }
protected:
    void mousePressEvent(QMouseEvent* e) override { if(e->button()==Qt::LeftButton)start_=e->pos();QToolButton::mousePressEvent(e); }
    void mouseReleaseEvent(QMouseEvent* e) override {if(customizeOnly&&reorderEnabled){setDown(false);e->accept();return;}QToolButton::mouseReleaseEvent(e);}
    void mouseMoveEvent(QMouseEvent* e) override {
        if(!reorderEnabled||!(e->buttons()&Qt::LeftButton)|| (e->pos()-start_).manhattanLength()<QApplication::startDragDistance()){
            QToolButton::mouseMoveEvent(e);return;
        }
        auto* data=new QMimeData;data->setData(mimeType,commandId.toUtf8());
        QDrag drag(this);drag.setMimeData(data);drag.exec(Qt::MoveAction);
        setDown(false);
    }
    void dragEnterEvent(QDragEnterEvent* e)override{
        if(reorderEnabled&&e->mimeData()->hasFormat(mimeType))e->acceptProposedAction();
    }
    void dropEvent(QDropEvent* e)override{
        const auto source=QString::fromUtf8(e->mimeData()->data(mimeType));
        if(reorderEnabled&&!source.isEmpty()&&moved){moved(source,commandId);e->acceptProposedAction();}
    }
private:QPoint start_;
};

class StudioCommandBar final:public QScrollArea{
public:
    explicit StudioCommandBar(QWidget* parent=nullptr):QScrollArea(parent){
        setObjectName("studioCommandScroll");setFrameShape(QFrame::NoFrame);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setWidgetResizable(true);setMinimumWidth(0);setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
        strip_=new QWidget;strip_->setObjectName("studioCommandStrip");
        row_=new QHBoxLayout(strip_);row_->setContentsMargins(3,2,3,2);row_->setSpacing(5);
        row_->setSizeConstraint(QLayout::SetMinimumSize);
        row_->setAlignment(Qt::AlignHCenter);
        strip_->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        setWidget(strip_);setFixedHeight(78);
    }
    StudioCommandTile* add(const QString& id,const std::function<void()>& click){
        auto* b=new StudioCommandTile(id,strip_);b->moved=[this](const QString& a,const QString& target){
            catarina::commands::move(a,target);applyAppearance();
        };
        QObject::connect(b,&QToolButton::clicked,this,[click]{click();});
        buttons_.insert(id,b);row_->addWidget(b);return b;
    }
    void applyAppearance(){
        const catarina::commands::TileLook look(QSettings{});
        const auto order=catarina::commands::order();
        for(const auto& id:order){
            auto* b=buttons_.value(id);if(!b)continue;
            for(const auto& spec:catarina::commands::specs())if(id==QLatin1String(spec.id)){
                look.apply(b,id,QColor(QString::fromLatin1(spec.color)),id=="delete");
                if(id!="pause"||b->text().isEmpty()||b->text()=="PAUSAR")b->setText(QString::fromUtf8(spec.name));
                b->setToolTip(QString::fromUtf8(spec.tip)+"\nArraste o ícone para alterar a ordem.");
                b->setVisible(catarina::commands::visible(spec));
                break;
            }
            row_->removeWidget(b);row_->addWidget(b,1);
        }
        // Sem faixa escura de 24 px abaixo dos controles. O espaco
        // recuperado aumenta a altura util dos tres modulos inferiores.
        strip_->setMinimumWidth(0);
        strip_->adjustSize();
        setFixedHeight(look.stripHeight());
    }
    StudioCommandTile* button(const QString& id)const{return buttons_.value(id,nullptr);}
private:
    QWidget* strip_=nullptr;QHBoxLayout* row_=nullptr;
    QHash<QString,StudioCommandTile*> buttons_;
};
