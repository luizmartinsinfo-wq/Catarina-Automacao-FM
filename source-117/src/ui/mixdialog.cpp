#include "mixdialog.hpp"
#include "mixstore.hpp"
#include "mix_policy.hpp"
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QtMath>
#include <memory>
#include <algorithm>
#include <vector>

namespace {
using catarina::mix::Profile;
using catarina::mix::Style;
class ProfileEditor final : public QGroupBox {
public:
    explicit ProfileEditor(const QString& title,QWidget* parent=nullptr,double maximumSeconds=3600.0):QGroupBox(title,parent){
        auto* layout=new QFormLayout(this);
        overlap_=new QDoubleSpinBox(this);
        overlap_->setRange(0,maximumSeconds);
        overlap_->setDecimals(3);
        overlap_->setSingleStep(0.5);
        overlap_->setSuffix(" s");
        layout->addRow("Antecipacao ANTES do final util deste audio:",overlap_);
        auto* description=new QLabel(
            "R21C: o tempo pertence ao AUDIO QUE ESTA TERMINANDO. "
            "Exemplo: MUSICA 5 s = comecar o proximo 5 s antes de terminar a musica; "
            "VINHETA 2 s = comecar o seguinte 2 s antes de terminar a vinheta. "
            "Ambos mantem volume integral, SEM fade, SEM reducao e SEM ducking. "
            "MIX SAIDA e MIX ENTRADA individuais prevalecem. "
            "Pausas, leitura TXT e blocos FIXOS continuam sendo barreiras de seguranca. "
            "Duas faixas intensas simultaneas podem saturar a saida fisica.",this);
        description->setWordWrap(true);
        layout->addRow(description);
    }
    void setProfile(const Profile& p){overlap_->setValue(double(p.overlapMs)/1000.0);}
    Profile profile()const{
        return Profile{Style::DryOverlap,qRound64(overlap_->value()*1000.0),0,0,0};
    }
private:
    QDoubleSpinBox* overlap_=nullptr;
};
bool openState(QWidget* parent,MixStore::State& state){
    QString error;
    if(MixStore::load(MixStore::path(),state,error))return true;
    QMessageBox::critical(parent,"Mixagem protegida",
        "Falha ao carregar configuracoes de mixagem. O JSON antigo nao sera sobrescrito.\n"+error);
    return false;
}
void notice(QWidget* parent){
    QMessageBox::information(parent,"Mixagem salva",
        "Configuração R21C salva no acervo. Mixagem automática ativa por padrão. "
        "A saída de cada áudio determina a passagem, com prioridade aos marcadores "
        "individuais. Não existe fade nem redução automática de volume.");
}
}
void showGlobalMixDialog(QWidget* parent){
    MixStore::State state;
    if(!openState(parent,state))return;
    QDialog dlg(parent);dlg.setWindowTitle("CENTRAL DE MIXAGEM — R21Z18B | LOCUCOES E HORA CERTA");dlg.resize(720,625);
    auto* root=new QVBoxLayout(&dlg);
    auto* help=new QLabel("MIXAGEM R21C: ajuste quantos segundos ANTES do final útil "
        "de cada categoria o próximo áudio começa. Por exemplo, MÚSICA → VINHETA "
        "usa a aba MÚSICAS, e VINHETA → MÚSICA usa a aba VINHETAS. "
        "O ponto MIX SAÍDA individual do atual ou MIX ENTRADA individual do "
        "próximo prevalece sobre o tempo da categoria. SEM fade, SEM baixar volumes. "
        "Comerciais do MAPA e passagens entre blocos seguem a mesma regra.",&dlg);
    help->setWordWrap(true);root->addWidget(help);
    auto* tabs=new QTabWidget(&dlg);
    auto* music=new ProfileEditor("Musicas",tabs);
    auto* vinheta=new ProfileEditor("Vinhetas",tabs);
    auto* commercial=new ProfileEditor("Comerciais",tabs);
    auto* other=new ProfileEditor("Outros audios",tabs);
    auto* locucao=new ProfileEditor("LOCUCOES gravadas / TTS / automaticas A-B",tabs,30.0);
    auto* horaCerta=new ProfileEditor("HORA CERTA -> MUSICA / VINHETA",tabs,30.0);
    music->setProfile(state.globals.music);vinheta->setProfile(state.globals.vinheta);
    commercial->setProfile(state.globals.commercial);other->setProfile(state.globals.other);
    locucao->setProfile(state.globals.locucao);
    horaCerta->setProfile(state.globals.horaCerta);
    tabs->addTab(music,"MUSICAS");tabs->addTab(vinheta,"VINHETAS");
    tabs->addTab(commercial,"COMERCIAIS");tabs->addTab(other,"OUTROS");
    tabs->addTab(locucao,"LOCUCOES");tabs->addTab(horaCerta,"HORA CERTA");
    auto* timeHelp=new QLabel(
        "LOCUCOES: tempo GLOBAL que antecipa o proximo audio durante o final util "
        "de uma locucao gravada/TTS/A-B quando a proteção de fala estiver desligada. Com proteção ativa, a voz termina naturalmente, sem encaixe. "
        "HORA CERTA: SOMENTE o ultimo MIN_YY -> proxima MUSICA/VINHETA. "
        "FR -> HORA -> MIN continua sequencial, salvo MIX SAIDA individual. "
        "Nunca atravessa PAUSA, TXT, MAPA nem FIXO. BG e ducking continuam "
        "em Programacao da Radio, separados destes tempos de passagem.",&dlg);
    timeHelp->setWordWrap(true);root->addWidget(timeHelp);
    root->addWidget(tabs,1);
    auto* commonHelp=new QLabel(
        "REGRAS DE SAÍDA: MÚSICA → VINHETA usa MÚSICAS; "
        "VINHETA → MÚSICA usa VINHETAS. Cada categoria pode ter tempo diferente. "
        "O ajuste abaixo é opcional para igualar duas categorias.",&dlg);
    commonHelp->setWordWrap(true);root->addWidget(commonHelp);
    auto* commonRow=new QHBoxLayout;
    auto* sameOverlap=new QDoubleSpinBox(&dlg);
    sameOverlap->setRange(0,3600);sameOverlap->setDecimals(3);
    sameOverlap->setSingleStep(0.5);sameOverlap->setSuffix(" s");
    sameOverlap->setValue(double(state.globals.music.overlapMs)/1000.0);
    auto* applyBoth=new QPushButton("APLICAR ÀS MÚSICAS E VINHETAS",&dlg);
    commonRow->addWidget(new QLabel("Mesmo encaixe nas duas passagens:",&dlg));
    commonRow->addWidget(sameOverlap);commonRow->addWidget(applyBoth);
    root->addLayout(commonRow);
    QObject::connect(applyBoth,&QPushButton::clicked,&dlg,[&]{
        auto m=music->profile();auto v=vinheta->profile();
        m.style=Style::DryOverlap;v.style=Style::DryOverlap;
        m.overlapMs=v.overlapMs=qRound64(sameOverlap->value()*1000.0);
        m.fadeInMs=m.fadeOutMs=v.fadeInMs=v.fadeOutMs=0;
        m.duckDb=v.duckDb=0;
        music->setProfile(m);vinheta->setProfile(v);
        QMessageBox::information(&dlg,"Padrão unificado",
            "Os dois perfis estão ajustados na tela. Clique SALVAR PADRÕES GLOBAIS "
            "para gravar. Marcações e perfis individuais já salvos continuarão com prioridade.");
    });
    auto* buttons=new QHBoxLayout;
    auto* sim=new QPushButton("SIMULAR VINHETA PONTE",&dlg);
    auto* save=new QPushButton("SALVAR PADROES GLOBAIS",&dlg);
    auto* close=new QPushButton("CANCELAR",&dlg);
    sim->hide(); buttons->addWidget(sim);buttons->addStretch();buttons->addWidget(save);buttons->addWidget(close);
    root->addLayout(buttons);
    QObject::connect(close,&QPushButton::clicked,&dlg,&QDialog::reject);
    QObject::connect(sim,&QPushButton::clicked,&dlg,[&]{
        const auto mp=music->profile();const auto vp=vinheta->profile();
        const auto planned=catarina::mix::previewBridge(180000,16000,200000,vp,mp);
        if(!planned){
            QMessageBox::information(&dlg,"Simulacao — 3 decks",
                "Escolha o modo 'Vinheta ponte / tres audios' na aba VINHETAS. "
                "Este botao calcula um exemplo com musicas de 3:00/3:20 e vinheta de 0:16.");return;
        }
        const auto secs=[](qint64 n){return QString::number(double(n)/1000,'f',2)+" s";};
        QMessageBox::information(&dlg,"Simulacao — 3 decks",
            "EXEMPLO (sem reproduzir no AR)\n"
            "Musica 1: 0 ate 180 s\n"
            "Vinheta: "+secs(planned->vinhetaStartMs)+" ate "+secs(planned->vinhetaEndMs)+"\n"
            "Musica 2: "+secs(planned->musicBStartMs)+" ate "+secs(planned->musicBEndMs)+"\n"
            "Sobreposicao dos 3: "+secs(planned->overlapMusicABms)+"\n"
            "Reducao proposta sob vinheta: "+QString::number(planned->duckDb)+" dB\n\n"
            "Os 3 arquivos permanecem completos. So demonstracao dos tempos.");
    });
    QObject::connect(save,&QPushButton::clicked,&dlg,[&]{
        state.globals.music=music->profile();state.globals.vinheta=vinheta->profile();
        state.globals.commercial=commercial->profile();state.globals.other=other->profile();
        state.globals.locucao=locucao->profile();
        state.globals.horaCerta=horaCerta->profile();
        QString error;
        if(!MixStore::save(MixStore::path(),state,error)){
            QMessageBox::critical(&dlg,"Perfil nao gravado",error);return;
        }
        notice(&dlg);dlg.accept();
    });
    dlg.exec();
}
void showAudioMixDialog(QWidget* parent,const QString& recordId,
                        const QString& title,catarina::ItemType type){
    if(recordId.trimmed().isEmpty()){
        QMessageBox::warning(parent,"Mixagem individual","Audio sem ID permanente de acervo.");return;
    }
    MixStore::State state;
    if(!openState(parent,state))return;
    QDialog dlg(parent);dlg.setWindowTitle("MIXAGEM — TRANSIÇÕES — "+title);dlg.resize(580,390);
    auto* root=new QVBoxLayout(&dlg);
    auto* info=new QLabel("ID permanente: "+recordId+"\n"
        "Sem ajuste individual, a saída deste áudio herda o tempo de sua categoria.",&dlg);
    info->setWordWrap(true);root->addWidget(info);
    auto* override=new QCheckBox("SOBRESCREVER PADRAO GLOBAL PARA ESTE AUDIO",&dlg);
    override->setChecked(state.overrides.contains(recordId));root->addWidget(override);
    ProfileEditor editor("Transicao individual",&dlg);
    editor.setProfile(MixStore::effective(state,recordId,type));
    editor.setEnabled(override->isChecked());root->addWidget(&editor,1);
    QObject::connect(override,&QCheckBox::toggled,&editor,&QWidget::setEnabled);
    auto* buttons=new QHBoxLayout;
    auto* save=new QPushButton("SALVAR MIXAGEM DESTE AUDIO",&dlg);
    auto* cancel=new QPushButton("CANCELAR",&dlg);
    buttons->addStretch();buttons->addWidget(save);buttons->addWidget(cancel);
    root->addLayout(buttons);
    QObject::connect(cancel,&QPushButton::clicked,&dlg,&QDialog::reject);
    QObject::connect(save,&QPushButton::clicked,&dlg,[&]{
        if(override->isChecked())state.overrides.insert(recordId,editor.profile());
        else state.overrides.remove(recordId);
        QString error;
        if(!MixStore::save(MixStore::path(),state,error)){
            QMessageBox::critical(&dlg,"Mixagem individual nao gravada",error);return;
        }
        notice(&dlg);dlg.accept();
    });
    dlg.exec();
}
