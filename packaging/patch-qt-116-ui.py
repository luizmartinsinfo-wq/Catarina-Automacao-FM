#!/usr/bin/env python3
"""Candidate UI-only operator improvements. Apply after 116-phantom."""
from pathlib import Path
import re, sys
p=Path(sys.argv[1])/"src/ui/mainwindow.cpp"
s=p.read_text(encoding="utf-8")
def once(a,b):
    global s
    if s.count(a)!=1: raise RuntimeError("UI anchor: "+repr(a))
    s=s.replace(a,b,1)
once('#include <QShortcut>', '#include <QShortcut>\n#include <QStyle>\n#include <QPainter>')
# Preserve the existing activity/hold machinery and manual T behavior.
once('    auto* goOnAir=new QPushButton("AGORA (T)");', '''    auto* holdButton=new QPushButton;
    const QList<int> holdTimes{0,5,10,30,60,120,180,240,300,600};
    const auto updateHoldButton=[holdButton]{
        const int seconds=QSettings().value("playlist/holdSeconds",120).toInt();
        holdButton->setText(seconds==0?QString("C OFF"):seconds<60?QString("C %1s").arg(seconds):QString("C %1m").arg(seconds/60));
        holdButton->setToolTip("Retorno automático ao AR após inatividade. Clique para escolher o tempo; OFF desativa a centralização automática; AGORA (T) centraliza manualmente.");
    };
    if(!holdTimes.contains(QSettings().value("playlist/holdSeconds",120).toInt()))
        QSettings().setValue("playlist/holdSeconds",120);
    updateHoldButton();
    holdButton->setObjectName("playlistCentralizationButton");
    auto* holdMenu=new QMenu(holdButton);
    holdButton->setMenu(holdMenu);
    for(const int seconds:holdTimes){
        const QString label=seconds==0?QString("Desativar centralização automática"):
            seconds<60?QString("%1 segundos").arg(seconds):
            seconds==60?QString("1 minuto"):QString("%1 minutos").arg(seconds/60);
        auto* option=holdMenu->addAction(label);
        option->setCheckable(true);
        option->setData(seconds);
        connect(option,&QAction::triggered,this,[this,seconds,updateHoldButton]{
            QSettings().setValue("playlist/holdSeconds",seconds);
            QSettings().sync();
            updateHoldButton();
            if(playlistIdleTimer_){
                if(seconds==0)playlistIdleTimer_->stop();
                else if(playlistEditingHold_)playlistIdleTimer_->start(seconds*1000);
            }
        });
    }
    connect(holdMenu,&QMenu::aboutToShow,this,[holdMenu]{
        const int seconds=QSettings().value("playlist/holdSeconds",120).toInt();
        for(auto* option:holdMenu->actions())option->setChecked(option->data().toInt()==seconds);
    });
    auto* goOnAir=new QPushButton("AGORA (T)");''')
# The old patch only constructed/styled the control; it was never inserted in
# viewControls, leaving it invisible. Put it beside AGORA, with no AR action.
once('    viewControls->addWidget(goOnAir);', '''    viewControls->addWidget(goOnAir);
    viewControls->addWidget(holdButton);''')
# OFF disables the automatic visual jump even at track changes; AGORA/T remains manual.
once('const bool centerNewItem=playlistFollowOnAir_&&!playlistEditingHold_&&changedItem&&!onAirId.isEmpty();',
     'const bool centerNewItem=QSettings().value("playlist/holdSeconds",120).toInt()>0&&playlistFollowOnAir_&&!playlistEditingHold_&&changedItem&&!onAirId.isEmpty();')
once('if(playlistFollowOnAir_&&!playlistEditingHold_&&current&&toQt(current->id)==onAirId)centerOnAir();',
     'if(QSettings().value("playlist/holdSeconds",120).toInt()>0&&playlistFollowOnAir_&&!playlistEditingHold_&&current&&toQt(current->id)==onAirId)centerOnAir();')
once('for(auto* nav:{goOnAir,goHour,playlistMoreHistoryButton_,playlistMoreButton_})','for(auto* nav:{goOnAir,goHour,playlistMoreHistoryButton_,playlistMoreButton_,holdButton})')
# Every restart of the idle timer must honor the saved setting, including popup deferral.
pattern=r'playlistIdleTimer_->start\([^;]*\);'
# Exclude the newly inserted explicit menu restart.
s,n=re.subn(pattern,lambda m:m.group(0) if 'seconds*1000' in m.group(0) else 'if(const int seconds=QSettings().value("playlist/holdSeconds",120).toInt();seconds>0)playlistIdleTimer_->start(seconds*1000);else playlistIdleTimer_->stop();',s)
if n<2: raise RuntimeError("idle timer anchors missing")
# Restrict menu styling to the playlist context menu; retain original actions and callbacks.
a='    connect(playlist_, &QWidget::customContextMenuRequested, this, [this](const QPoint& pos) {'
b='        menu.exec(playlist_->viewport()->mapToGlobal(pos));'
if s.count(a)!=1 or s.count(b)!=1: raise RuntimeError("playlist menu anchors")
start=s.index(a); end=s.index(b,start)
menu=s[start:end]
for old,new in [('Excluir item (Delete)','Excluir (item)'),('Esvaziar bloco','Esvaziar (bloco)'),('Mover item para cima','Mover acima'),('Mover item para baixo','Mover abaixo'),('Centralizar NO AR (T)','Centralizar no ar')]:
    if menu.count('"'+old+'"')!=1: raise RuntimeError("menu label "+old)
    menu=menu.replace('"'+old+'"','"'+new+'"')
s=s[:start]+menu+s[end:]
once(b,'''        // Compact labels and distinct icons; never change action handlers.
        QAction* previewAction=nullptr;
        QAction* markerAction=nullptr;
        const auto coloredIcon=[](const QColor& color,bool play){
            QPixmap pix(18,18);pix.fill(Qt::transparent);
            QPainter painter(&pix);painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(Qt::NoPen);painter.setBrush(color);
            if(play){QPolygon triangle;triangle<<QPoint(5,2)<<QPoint(16,9)<<QPoint(5,16);painter.drawPolygon(triangle);}
            else {painter.setPen(QPen(color,2.5,Qt::SolidLine,Qt::RoundCap));painter.drawLine(4,4,14,14);painter.drawLine(14,4,4,14);}
            return QIcon(pix);
        };
        for(auto* action:menu.actions()){
            const QString label=action->text().toLower();
            if(label.contains("escut")||label.contains("cue")){
                action->setText("Pré-escuta");action->setIcon(coloredIcon(QColor("#22c55e"),true));previewAction=action;
            }else if(label.contains("marcador")){
                action->setText("Editar marcadores");action->setIcon(style()->standardIcon(QStyle::SP_FileDialogDetailedView));markerAction=action;
            }else if(label.startsWith("excluir")){
                action->setIcon(coloredIcon(QColor("#ef4444"),false));
            }else if(label.startsWith("esvaziar")){
                action->setIcon(style()->standardIcon(QStyle::SP_TrashIcon));
            }else if(label.startsWith("inserir")){
                action->setIcon(style()->standardIcon(QStyle::SP_FileDialogNewFolder));
            }else if(label.startsWith("mover acima")){
                action->setIcon(style()->standardIcon(QStyle::SP_ArrowUp));
            }else if(label.startsWith("mover abaixo")){
                action->setIcon(style()->standardIcon(QStyle::SP_ArrowDown));
            }else if(label.startsWith("restaurar")){
                action->setIcon(style()->standardIcon(QStyle::SP_BrowserReload));
            }else if(label.startsWith("centralizar")){
                action->setIcon(style()->standardIcon(QStyle::SP_DialogApplyButton));
            }
        }
        if(previewAction){menu.removeAction(previewAction);if(menu.actions().isEmpty())menu.addAction(previewAction);else menu.insertAction(menu.actions().first(),previewAction);}
        if(markerAction){menu.removeAction(markerAction);menu.addSeparator();menu.addAction(markerAction);}
        menu.exec(playlist_->viewport()->mapToGlobal(pos));''')
p.write_text(s,encoding="utf-8")
print("1.0.16: controles de interface candidatos aplicados")
