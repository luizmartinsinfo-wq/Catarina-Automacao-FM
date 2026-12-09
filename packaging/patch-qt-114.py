#!/usr/bin/env python3
"""1.0.14: compact marker editor, playlist appearance/history, operator shortcuts.
Apply after 1.0.13. Fail closed if the approved source differs."""
from pathlib import Path
import sys
root=Path(sys.argv[1])
def edit(rel,pairs):
    p=root/rel
    s=p.read_text(encoding="utf-8")
    for a,b in pairs:
        if s.count(a)!=1:
            raise SystemExit(f"{rel}: expected one anchor, got {s.count(a)}: {a[:180]!r}")
        s=s.replace(a,b,1)
    p.write_text(s,encoding="utf-8")

edit("src/ui/mainwindow.cpp",[
('#include <QShortcut>','#include <QShortcut>\n#include <QKeySequenceEdit>\n#include <QTextEdit>\n#include <QAbstractSpinBox>'),
('''    auto* shortcut = new QShortcut(QKeySequence(Qt::Key_T), playlist_);
    shortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(shortcut, &QShortcut::activated, this, [this] { centerOnAir(); });''',
'''    // These are window-local, not system-global. Never execute from an editor.
    const auto addOperatorShortcut=[this](const QString& id,const QString& fallback,auto action){
        auto* shortcut=new QShortcut(this);
        shortcut->setObjectName("operatorShortcut_"+id);
        shortcut->setContext(Qt::WindowShortcut);
        shortcut->setAutoRepeat(false);
        const auto key=QKeySequence::fromString(QSettings().value("shortcuts/"+id,fallback).toString(),QKeySequence::PortableText);
        if(id=="advance"&&key==QKeySequence(Qt::Key_Return))
            shortcut->setKeys({key,QKeySequence(Qt::Key_Enter)});
        else shortcut->setKey(key);
        connect(shortcut,&QShortcut::activated,this,action);
        auto updateEnabled=[shortcut](QWidget* focused){
            bool editing=false;
            for(QWidget* w=focused;w;w=w->parentWidget()){
                if(qobject_cast<QLineEdit*>(w)||qobject_cast<QTextEdit*>(w)||
                   qobject_cast<QPlainTextEdit*>(w)||qobject_cast<QAbstractSpinBox*>(w)||
                   qobject_cast<QComboBox*>(w)||qobject_cast<QKeySequenceEdit*>(w)){editing=true;break;}
            }
            shortcut->setEnabled(!editing);
        };
        connect(qApp,&QApplication::focusChanged,shortcut,[updateEnabled](QWidget*,QWidget* w){updateEnabled(w);});
        updateEnabled(QApplication::focusWidget());
    };
    addOperatorShortcut("advance","Return",[this]{advance(false);});
    addOperatorShortcut("preview_stop","Esc",[this]{stopLibraryPreview();});
    addOperatorShortcut("center","T",[this]{centerOnAir();});
    addOperatorShortcut("pause","",[this]{togglePause();});
    addOperatorShortcut("advance_fade","",[this]{advance(true);});'''),
('''    addNavigation("Aparência da Playlist","notes");''','''    addNavigation("GRADE / MAPA / Playlist","notes");'''),
('''    addGroup("BLOCOS FIXOS E TÍTULOS",22,23);''','''    addGroup("BLOCOS FIXOS E TÍTULOS",22,23);
    addGroup("CONTORNOS E VINHETAS",24,27);
    auto* outlineCheck=new QCheckBox("Exibir contornos dos blocos",settingsDialog_);
    outlineCheck->setChecked(QSettings().value("playlist/show_block_outline",true).toBool());
    paletteOptions->addWidget(outlineCheck);
    connect(outlineCheck,&QCheckBox::toggled,this,[this](bool b){
        QSettings().setValue("playlist/show_block_outline",b);refreshPlaylist();playlist_->viewport()->update();
    });
    auto* jingleCheck=new QCheckBox("Destacar vinhetas na GRADE",settingsDialog_);
    jingleCheck->setChecked(QSettings().value("playlist/highlight_jingles",true).toBool());
    paletteOptions->addWidget(jingleCheck);
    connect(jingleCheck,&QCheckBox::toggled,this,[this](bool b){
        QSettings().setValue("playlist/highlight_jingles",b);refreshPlaylist();
    });'''),
('''    style(sampleGrade2,c.gradeA,c.gradeText,3);style(sampleGrade3,c.gradeB,c.gradeText,3);''','''    style(sampleGrade2,c.gradeA,c.gradeText,3);
        if(QSettings().value("playlist/highlight_jingles",true).toBool())style(sampleGrade3,c.jingleBg,c.jingleText,3);
        else style(sampleGrade3,c.gradeB,c.gradeText,3);'''),
('''    // R21S - personalizacao da barra principal, independente da operacao do AR.''','''    addNavigation("Atalhos de teclado","playlist");
    auto* shortcutPage=makePage("ATALHOS DE TECLADO","Operação",
        "Enter avança, Esc para a pré-escuta e T centraliza. Os demais começam desativados.");
    auto* shortcutCard=makeCard(shortcutPage,"Teclas","Clique no campo para definir uma tecla ou combinação. Vazio = desativado.");
    const QStringList shortcutIds{"advance","preview_stop","center","pause","advance_fade"};
    const QStringList shortcutNames{"Avançar (direto)","Parar pré-escuta","Centralizar","Pausar / retomar","Avançar com fade"};
    const QStringList shortcutDefaults{"Return","Esc","T","",""};
    QList<QKeySequenceEdit*> shortcutEdits;
    for(int i=0;i<shortcutIds.size();++i){
        auto* line=new QHBoxLayout;
        line->addWidget(new QLabel(shortcutNames.at(i),settingsDialog_),1);
        auto* edit=new QKeySequenceEdit(QKeySequence::fromString(QSettings().value(
            "shortcuts/"+shortcutIds.at(i),shortcutDefaults.at(i)).toString(),QKeySequence::PortableText),settingsDialog_);
        edit->setMaximumSequenceLength(1);edit->setClearButtonEnabled(true);
        edit->setMaximumWidth(220);shortcutEdits.append(edit);line->addWidget(edit);
        shortcutCard->addLayout(line);
    }
    auto* shortcutActions=new QHBoxLayout;
    auto* restoreShortcuts=new QPushButton("RESTAURAR PADRÃO",settingsDialog_);
    auto* saveShortcuts=new QPushButton("SALVAR ATALHOS",settingsDialog_);
    shortcutActions->addWidget(restoreShortcuts);shortcutActions->addWidget(saveShortcuts);
    shortcutCard->addLayout(shortcutActions);
    connect(restoreShortcuts,&QPushButton::clicked,this,[shortcutEdits,shortcutDefaults]{
        for(int i=0;i<shortcutEdits.size();++i)
            shortcutEdits.at(i)->setKeySequence(QKeySequence::fromString(shortcutDefaults.at(i),QKeySequence::PortableText));
    });
    connect(saveShortcuts,&QPushButton::clicked,this,[this,shortcutEdits,shortcutIds]{
        QList<QKeySequence> keys;
        auto normalized=[](QKeySequence k){return k==QKeySequence(Qt::Key_Enter)?QKeySequence(Qt::Key_Return):k;};
        for(auto* editor:shortcutEdits){
            auto key=editor->keySequence();
            if(!key.isEmpty()){
                const auto n=normalized(key);
                if(n==QKeySequence(Qt::Key_Delete)){
                    QMessageBox::warning(settingsDialog_,"Atalhos","Delete é reservado à edição da GRADE.");return;
                }
                for(const auto& old:keys)if(!old.isEmpty()&&normalized(old)==n){
                    QMessageBox::warning(settingsDialog_,"Atalhos","Uma mesma tecla não pode executar duas funções.");return;
                }
            }
            keys.append(key);
        }
        QSettings s;
        for(int i=0;i<keys.size();++i){
            const auto id=shortcutIds.at(i);
            const auto key=keys.at(i);
            s.setValue("shortcuts/"+id,key.toString(QKeySequence::PortableText));
            if(auto* shortcut=findChild<QShortcut*>("operatorShortcut_"+id)){
                if(id=="advance"&&key==QKeySequence(Qt::Key_Return))
                    shortcut->setKeys({key,QKeySequence(Qt::Key_Enter)});
                else shortcut->setKey(key);
            }
        }
        s.sync();
        statusLabel_->setText("Atalhos salvos.");
    });
    shortcutPage->addStretch();

    // R21S - personalizacao da barra principal, independente da operacao do AR.'''),
('''        playlistHistoryItems_,
        playlistAheadHours_,gradeUsefulDurations_);''','''        playlistHistoryItems_+(playlistFollowOnAir_?25:0),
        playlistAheadHours_,gradeUsefulDurations_);'''),
('''        if(timeline_.current())centerOnAir();
        else clearPlaylistActivity();''','''        // A rolagem deliberada para o histórico não deve saltar para o AR.
        // A posição padrão continua definida pelo centralizador existente.
        if(timeline_.current()){
            const int top=playlist_->rowAt(0);
            int older=0;
            for(int row=qMax(0,top);row<playlist_->rowCount();++row){
                const auto* c=playlist_->item(row,0);
                if(!c)continue;
                if(c->data(Qt::UserRole+6).toString()=="history")++older;
                if(c->data(Qt::UserRole+2).toString()==toQt(timeline_.current()->id))break;
            }
            if(older>int(catarina::kDefaultPlaylistHistoryItems))return;
            centerOnAir();
        }else clearPlaylistActivity();'''),
('''            const QColor rowBg=historical?(global%2?palette.historyB:palette.historyA):''','''            const bool highlightedJingle=!historical&&b.type==BlockType::Musical&&
                item.type==ItemType::Vinheta&&cardSettings.value("playlist/highlight_jingles",true).toBool();
            const QColor rowBg=historical?(global%2?palette.historyB:palette.historyA):highlightedJingle?palette.jingleBg:'''),
('''                (missing?QColor("#ffe1d9"):(b.type==BlockType::Musical?palette.gradeText:palette.mapText));''','''                (missing?QColor("#ffe1d9"):highlightedJingle?palette.jingleText:
                    (b.type==BlockType::Musical?palette.gradeText:palette.mapText));'''),
('''        cell->setData(Qt::UserRole+1,toQt(b.id));
        const bool headerInHistory''','''        cell->setData(Qt::UserRole+1,toQt(b.id));
        cell->setData(Qt::UserRole+61,b.type==BlockType::Musical?palette.gradeOutline:palette.mapOutline);
        const bool headerInHistory'''),
('''                QString::number(historical),QString::number(useful),durationText,bg.name(QColor::HexArgb),fg.name(QColor::HexArgb)};''','''                QString::number(historical),QString::number(useful),durationText,bg.name(QColor::HexArgb),fg.name(QColor::HexArgb),
                (b.type==BlockType::Musical?palette.gradeOutline:palette.mapOutline).name()};'''),
('''                c->setData(Qt::UserRole+1,toQt(b.id));
                c->setData(Qt::UserRole+2,toQt(item.id));''','''                c->setData(Qt::UserRole+1,toQt(b.id));
                c->setData(Qt::UserRole+61,b.type==BlockType::Musical?palette.gradeOutline:palette.mapOutline);
                c->setData(Qt::UserRole+2,toQt(item.id));'''),
('''                if(col==3){
                    QFont f=c->font();f.setBold(true);''','''                if(col==1&&highlightedJingle){QFont f=c->font();f.setBold(true);c->setFont(f);}
                if(col==3){
                    QFont f=c->font();f.setBold(true);'''),
('''const QString mode=playlistEditingHold_?"EDIÇÃO | retorno após 30s sem atividade":''','''const QString mode=playlistEditingHold_?"CONSULTA / EDIÇÃO | T centraliza":''')
])
edit("src/ui/playlistappearance.hpp",[
('''        {"playlist/block_text", "Letras das faixas de blocos", "#f4f6f8"},''','''        {"playlist/block_text", "Letras das faixas de blocos", "#f4f6f8"},
        {"playlist/grade_outline", "Contorno da GRADE", "#438bd5"},
        {"playlist/map_outline", "Contorno do MAPA", "#b38a55"},
        {"playlist/jingle_bg", "Fundo das vinhetas", "#443457"},
        {"playlist/jingle_text", "Letra das vinhetas", "#e1c6ff"},'''),
('    QColor fixedHeader,blockText;','    QColor fixedHeader,blockText,gradeOutline,mapOutline,jingleBg,jingleText;'),
('            get(22),get(23)};','            get(22),get(23),get(24),get(25),get(26),get(27)};')
])
edit("src/ui/playlisttable.cpp",[
('''    if(columnCount()>=4 && isColumnHidden(1)){''','''    // Fine block boundaries are visual only. Do not cover the selected row.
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
    if(columnCount()>=4 && isColumnHidden(1)){''')
])
p=root/"src/ui/playlisttable.cpp"
s=p.read_text(encoding="utf-8")
if "#include <QSettings>" not in s:p.write_text("#include <QSettings>\n"+s,encoding="utf-8")

edit("src/ui/markerdialog.cpp",[
('    dialog.resize(1320,860);','    dialog.resize(1200,720);'),
('    auto* root=new QVBoxLayout(&dialog);','    auto* root=new QVBoxLayout(&dialog);root->setContentsMargins(5,5,5,5);root->setSpacing(3);'),
('    info->setStyleSheet("font-size:16px;font-weight:700;");','    info->setStyleSheet("font-size:12px;font-weight:700;");'),
('    auto* markerRow=new QHBoxLayout;','    auto* markerRow=new QHBoxLayout;markerRow->setSpacing(3);'),
('''        auto* card=new QFrame(&dialog);cards[id]=card;card->setObjectName(QString("markerCard%1").arg(id));auto* col=new QVBoxLayout(card);col->setContentsMargins(5,4,5,4);col->setSpacing(3);
        auto* titleRow=new QHBoxLayout;auto* glyph=new QLabel(card);glyph->setPixmap(icon.pixmap(22,22));titleRow->addWidget(glyph);auto* nameLabel=new QLabel(name,card);nameLabel->setWordWrap(true);nameLabel->setStyleSheet("font-weight:700;color:"+markerColors[id]+";");titleRow->addWidget(nameLabel,1);col->addLayout(titleRow);
        auto* explanation=new QLabel(hint,card);explanation->setWordWrap(true);explanation->setStyleSheet("font-size:11px;");col->addWidget(explanation);
        col->addWidget(label);col->addWidget(spin);button->setIcon(icon);button->setToolTip(hint+" • Usar cursor");col->addWidget(button);
        auto* actions=new QHBoxLayout;goButtons[id]=new QPushButton("IR",card);clearButtons[id]=new QPushButton("LIMPAR",card);actions->addWidget(goButtons[id]);actions->addWidget(clearButtons[id]);col->addLayout(actions);markerRow->addWidget(card,1);''','''        auto* card=new QFrame(&dialog);cards[id]=card;card->setObjectName(QString("markerCard%1").arg(id));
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
        goButtons[id]->hide();clearButtons[id]->hide();markerRow->addWidget(card,1);'''),
('''        p.drawRect(QRect(x-4,top?y-9:y,9,9));p.setBrush(Qt::NoBrush);p.setPen(color);''','''        const QRect handle(x-7,top?y-15:y,15,15);
            p.drawRoundedRect(handle,2,2);
            const QStringList symbols{"▶","■","»","⇥","♫","R","R"};
            p.save();QFont small=p.font();small.setPixelSize(10);small.setBold(true);p.setFont(small);
            p.setPen(QColor("#17212c"));p.drawText(handle,Qt::AlignCenter,symbols.value(id));p.restore();
            p.setBrush(Qt::NoBrush);p.setPen(color);'''),
('''        dragMarker_=-1;double best=9.0;''','''        dragMarker_=-1;double best=12.0;'''),
('''p.drawText(clip.adjusted(3,0,-2,0),Qt::AlignVCenter,QString::number(i+1));}''','''p.drawText(clip.adjusted(3,0,-2,0),Qt::AlignVCenter,QString("Carimbo %1").arg(i+1));
                p.setPen(QPen(st.enabled?QColor("#d970aa"):QColor("#73777c"),1,Qt::DashLine));
                p.drawLine(a,content.top(),a,content.bottom());}'''),
('''    auto* stampBox=new QGroupBox("CARIMBOS — ORIGINAL PRESERVADO",&dialog);auto* stampLayout=new QVBoxLayout(stampBox);''','''    auto* stampBox=new QGroupBox("CARIMBOS",&dialog);auto* stampLayout=new QVBoxLayout(stampBox);
    stampLayout->setContentsMargins(3,4,3,3);stampLayout->setSpacing(2);'''),
('''    for(auto* button:dialog.findChildren<QPushButton*>()){button->setAutoDefault(false);button->setDefault(false);}''','''    // Compact locally; never affect other windows or audio behavior.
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
    markRefrainIn->hide();markRefrainOut->hide();''')
])
# Existing TTS weather safety: complementary data is not a reason to reject a whole
# transition. Essential factual items still require data.
edit("src/ui/tts_production/batch_tts.cpp",[
('''                "Nao invente noticias, temperaturas, artistas, musicas ou horarios. "''',
'''                "Quando temperatura, sensacao termica, hora ou condicao do tempo forem apenas complementares e estiverem ausentes, omita-as e anuncie normalmente o quadro ou o meteorologista; nunca reutilize dados do exemplo. "
                "Nao invente noticias, temperaturas, artistas, musicas ou horarios. "''')
])
for rel in ("CMakeLists.txt","src/ui/main.cpp","src/ui/mainwindow.cpp","src/ui/performance_monitor_dialog.hpp","src/ui/txtpreviewdialog.cpp","src/ui/acervodialog.cpp","src/ui/markerdialog.cpp"):
    p=root/rel
    if p.is_file():
        s=p.read_text(encoding="utf-8").replace("1.0.13","1.0.14")
        if rel.endswith("markerdialog.cpp"):s=s.replace("CATARINA MARCADORES PRO — 1.0.6","CATARINA MARCADORES PRO — 1.0.14")
        p.write_text(s,encoding="utf-8")
print("Patch 1.0.14 aplicado: marcadores, visual, historico, atalhos e fallback TTS.")
