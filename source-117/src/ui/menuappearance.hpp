#pragma once
#include <QApplication>
#include <QAction>
#include <QEvent>
#include <QMenu>
#include <QPainter>
#include <QPixmap>
#include <QStyle>
#include <QObject>
// Uniform menu decoration. Do not change callbacks, shortcuts, access
// permissions, checked states, order, or user-defined labels.
class CatarinaMenuAppearance final:public QObject{
public:
    using QObject::QObject;
protected:
    bool eventFilter(QObject* object,QEvent* event)override{
        if(event->type()!=QEvent::Show)return QObject::eventFilter(object,event);
        auto* menu=qobject_cast<QMenu*>(object);
        if(!menu)return QObject::eventFilter(object,event);
        for(auto* action:menu->actions()){
            if(action->isSeparator()||action->isCheckable()||!action->icon().isNull())continue;
            const auto label=action->text().toCaseFolded();
            QStyle::StandardPixmap key=QStyle::SP_FileDialogDetailedView;
            if(label.contains("pré-escuta")||label.contains("pre-escuta")){
                const bool stop=label.contains("parar");
                if(label==QStringLiteral("■ parar pré-escuta")||label==QStringLiteral("▶ escutar na pré-escuta"))
                    action->setText(stop?QStringLiteral("Parar pré-escuta"):QStringLiteral("Pré-escuta"));
                key=stop?QStyle::SP_MediaStop:QStyle::SP_MediaPlay;
            }else if(label.contains("refrão")||label.contains("escutar"))key=QStyle::SP_MediaPlay;
            else if(label.contains("marcador"))key=QStyle::SP_FileDialogDetailedView;
            else if(label.contains("excluir")||label.contains("apagar")||label.contains("remover")||label.contains("esvaziar"))key=QStyle::SP_TrashIcon;
            else if(label.contains("inserir")||label.contains("adicionar")||label.contains("novo"))key=QStyle::SP_FileDialogNewFolder;
            else if(label.contains("mover acima"))key=QStyle::SP_ArrowUp;
            else if(label.contains("mover abaixo")||label.contains("faixa seguinte"))key=QStyle::SP_ArrowDown;
            else if(label.contains("restaurar")||label.contains("reiniciar")||label.contains("atualizar")||label.contains("voltar"))key=QStyle::SP_BrowserReload;
            else if(label.contains("horário")||label.contains("fixo")||label.contains("centralizar"))key=QStyle::SP_DialogApplyButton;
            else if(label.contains("copiar"))key=QStyle::SP_FileIcon;
            else if(label.contains("salvar"))key=QStyle::SP_DialogSaveButton;
            else if(label.contains("configura")||label.contains("propriedades")||label.contains("gerenciar"))key=QStyle::SP_FileDialogInfoView;
            else if(label.contains("usuário"))key=QStyle::SP_DirHomeIcon;
            else if(label.contains("ícone")||label.contains("imagem"))key=QStyle::SP_FileIcon;
            else if(label.contains("fechar")||label.contains("cancelar"))key=QStyle::SP_DialogCloseButton;
            else if(action->menu())key=QStyle::SP_DirIcon;
            else if(!action->isEnabled())continue;
            action->setIcon(menu->style()->standardIcon(key));
            action->setIconVisibleInMenu(true);
        }
        return QObject::eventFilter(object,event);
    }
};
