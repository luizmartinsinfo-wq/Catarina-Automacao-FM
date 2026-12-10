#pragma once
#include <QtWidgets>
#include "interpretacao.h"

// Tela isolada: teste da Hora Certa sem precisar entrar na aba Produzir.
class HoraCertaPanel : public QWidget {
public:
    QPlainTextEdit* instrucoes=nullptr;
    QPlainTextEdit* previa=nullptr;
    QComboBox* locutor=nullptr;
    QComboBox* metodo=nullptr;
    QComboBox* estilo=nullptr;
    QSpinBox* intensidade=nullptr;
    QCheckBox* risadas=nullptr;
    QPlainTextEdit* instrucaoVoz=nullptr;
    QTimeEdit* horario=nullptr;
    QCheckBox* relogioAtual=nullptr;
    QPushButton* salvar=nullptr;
    QPushButton* gerar=nullptr;
    QPushButton* ouvir=nullptr;
    QPushButton* enviar=nullptr;
    QProgressBar* progresso=nullptr;
    QLabel* situacao=nullptr;

    explicit HoraCertaPanel(QWidget* parent=nullptr) : QWidget(parent) {
        auto* root=new QVBoxLayout(this);
        root->setContentsMargins(16,16,16,16);
        auto* titulo=new QLabel("HORA CERTA  |  Comando inteligente");
        titulo->setObjectName("heading");root->addWidget(titulo);
        auto* nota=new QLabel("Configure uma vez, gere frases diferentes e teste a voz do Google sem entrar em Produzir. "
                              "Este modulo ainda nao consulta a playlist do estúdio.");
        nota->setWordWrap(true);nota->setObjectName("hint");root->addWidget(nota);
        auto* linhaHora=new QHBoxLayout;
        relogioAtual=new QCheckBox("Usar a hora atual");relogioAtual->setChecked(true);
        horario=new QTimeEdit(QTime::currentTime());horario->setDisplayFormat("HH:mm");horario->setEnabled(false);
        linhaHora->addWidget(relogioAtual);linhaHora->addSpacing(15);
        linhaHora->addWidget(new QLabel("Horario para teste:"));linhaHora->addWidget(horario);linhaHora->addStretch();
        root->addLayout(linhaHora);
        connect(relogioAtual,&QCheckBox::toggled,this,[this](bool sim){
            horario->setEnabled(!sim);if(sim)horario->setTime(QTime::currentTime());
        });
        auto* form=new QFormLayout;
        locutor=new QComboBox;form->addRow("Locutor Google:",locutor);
        metodo=new QComboBox;
        metodo->addItem("Sem IA - rapido, gratuito e variado","local");
        metodo->addItem("Com Gemini - frases criativas","gemini");
        metodo->addItem("Com OpenAI - frases criativas","openai");
        form->addRow("Criar texto:",metodo);
        estilo=new QComboBox;Interpretacao::preencherEstilos(estilo);
        Interpretacao::selecionar(estilo,"hora_certa");
        form->addRow("Interpretacao de voz:",estilo);
        intensidade=new QSpinBox;intensidade->setRange(0,100);intensidade->setValue(60);intensidade->setSuffix(" %");
        form->addRow("Expressividade:",intensidade);
        risadas=new QCheckBox("Permitir risadas breves quando apropriado");
        form->addRow("Humor:",risadas);
        root->addLayout(form);
        root->addWidget(new QLabel("Instrucoes adicionais de VOZ (separadas do prompt que cria o texto)"));
        instrucaoVoz=new QPlainTextEdit;
        instrucaoVoz->setMaximumHeight(65);
        instrucaoVoz->setPlaceholderText("Ex.: tom acolhedor, sorriso na voz, sem exagerar ao dizer o horario.");
        root->addWidget(instrucaoVoz);
        auto* aviso=new QLabel("No modo sem IA, sao usadas variacoes locais. "
                               "As instrucoes personalizadas abaixo orientam a geracao com IA. "
                               "A hora e sempre determinada pelo sistema, nunca inventada pela IA.");
        aviso->setWordWrap(true);aviso->setObjectName("hint");root->addWidget(aviso);
        root->addWidget(new QLabel("Prompt permanente - edite e salve uma vez:"));
        instrucoes=new QPlainTextEdit;instrucoes->setMaximumHeight(150);root->addWidget(instrucoes);
        auto* salvarLinha=new QHBoxLayout;
        salvar=new QPushButton("Salvar comando HORA CERTA");
        salvarLinha->addWidget(salvar);salvarLinha->addStretch();root->addLayout(salvarLinha);
        root->addWidget(new QLabel("Texto gerado (pode revisar antes de ouvir):"));
        previa=new QPlainTextEdit;previa->setPlaceholderText("Clique em GERAR FRASE para testar...");
        root->addWidget(previa,1);
        auto* botoes=new QHBoxLayout;
        gerar=new QPushButton("Gerar outra frase");
        ouvir=new QPushButton("Gerar voz Google e ouvir");
        enviar=new QPushButton("Enviar texto para Produzir");
        botoes->addWidget(gerar);botoes->addWidget(ouvir);botoes->addWidget(enviar);root->addLayout(botoes);
        situacao=new QLabel("Pronto para gerar a primeira frase.");situacao->setWordWrap(true);situacao->setObjectName("hint");root->addWidget(situacao);
        progresso=new QProgressBar;progresso->setRange(0,100);progresso->setValue(0);
        root->addWidget(progresso);
        root->addWidget(new QLabel("Teste de voz: o audio temporario e reproduzido apos a resposta do Google. "
                                   "Para salvar WAV/MP3 ou adicionar trilha, use Enviar texto para Produzir."));
    }
    QTime horaEscolhida() const { return relogioAtual->isChecked()?QTime::currentTime():horario->time(); }
    void ocupado(bool sim,const QString& msg) {
        gerar->setEnabled(!sim);ouvir->setEnabled(!sim);
        progresso->setRange(sim?0:0,sim?0:100);
        if(!sim)progresso->setValue(0);
        situacao->setText(msg);
    }
};
