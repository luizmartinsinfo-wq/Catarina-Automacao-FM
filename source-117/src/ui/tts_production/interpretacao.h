#pragma once
#include <QJsonObject>
#include <QJsonArray>
#include <QStringList>
#include <QRegularExpression>
#include <QtGlobal>
#include <QComboBox>

// Ajustes de interpretacao para Gemini TTS. Nao geram texto novo:
// o campo 'style' orienta a atuacao, e 'text' preserva a fala literal.
namespace Interpretacao {
inline void preencherEstilos(QComboBox* c, bool herdar=false) {
    if (herdar) c->addItem("Automatico (herdar estilo)", "");
    c->addItem("Natural e espontaneo", "natural");
    c->addItem("Animado e divertido", "animado");
    c->addItem("Comercial vibrante", "comercial");
    c->addItem("Jornalistico", "jornalistico");
    c->addItem("Emocionante", "emocionante");
    c->addItem("Regional e descontraido", "regional");
    c->addItem("Hora certa", "hora_certa");
}
inline void selecionar(QComboBox* c, const QString& id) {
    const int index=c->findData(id);
    c->setCurrentIndex(index>=0?index:0);
}
inline QString descricao(const QString& id) {
    if(id=="animado") return "Entrega alegre e espontanea, ritmo vivo, sorriso na voz, brincadeira leve somente quando apropriada.";
    if(id=="comercial") return "Interpretacao publicitaria expressiva, convincente e vibrante, com entusiasmo natural e diccao clara.";
    if(id=="jornalistico") return "Tom jornalistico claro, preciso, confiavel, cadencia natural, sem teatralizacao ou humor inadequado.";
    if(id=="emocionante") return "Entrega calorosa, humana e emotiva, com pausas naturais, sem melodrama.";
    if(id=="regional") return "Apresentacao descontraida de radio regional, coloquial, com sotaque descrito pelo locutor se houver, sem caricatura.";
    if(id=="hora_certa") return "Chamada de hora certa natural e agil, alegre quando couber. Dizer o horario exatamente como escrito, sem alterar numeros.";
    return "Interpretacao natural e conversada de radio, diccao clara e cadencia humana, sem artificialidade.";
}
inline QString intensidadeDescricao(int intensidade) {
    if(intensidade < 35) return "Interpretacao contida e sutil.";
    if(intensidade < 70) return "Interpretacao expressiva, mas equilibrada.";
    return "Interpretacao bastante expressiva, com variacao de ritmo e entonacao, sem gritos nem exageros.";
}
inline QString compor(const QJsonObject& locutor, QString estilo, int intensidade,
                      bool permitirRisadas, QString instrucaoEspecifica={}, bool horaCerta=false) {
    QStringList partes;
    partes << "Locucao de radio em portugues brasileiro. Pronuncie exatamente a transcricao fornecida, sem acrescentar, omitir ou modificar palavras ou numeros.";
    const QString perfil=locutor.value("perfil").toString().trimmed();
    const QString base=locutor.value("instrucao").toString().trimmed();
    if(!perfil.isEmpty()) partes << "Perfil permanente do locutor: " + perfil;
    if(!base.isEmpty()) partes << "Instrucoes permanentes do locutor: " + base;
    if(estilo.isEmpty()) estilo=locutor.value("estiloTTS").toString("natural");
    partes << "Estilo desta locucao: " + descricao(estilo);
    partes << intensidadeDescricao(qBound(0,intensidade,100));
    if(!instrucaoEspecifica.trimmed().isEmpty())
        partes << "Orientacao especifica de interpretacao: " + instrucaoEspecifica.trimmed();
    if(permitirRisadas && estilo!="jornalistico")
        partes << "Pode usar uma risada breve e natural quando houver contexto; nunca interrompa nomes, valores ou informacoes importantes. Tags <laugh> no texto indicam uma risada naquele ponto.";
    else partes << "Nao inclua risadas ou efeitos vocais espontaneos, salvo marcacoes explicitas no proprio texto.";
    if(horaCerta) partes << "Hora certa: nao acrescente nem substitua o horario, nao invente temperatura, data ou saudacao. Se houver risada, deixe-a longe da leitura dos numeros. Leitura curta e objetiva.";
    return partes.join("\n");
}
inline QJsonObject parteComEstilo(const QString& texto, const QString& estilo) {
    QJsonObject parte{{"type","text"},{"text",texto}};
    if(!estilo.trimmed().isEmpty()) {
        parte["annotations"]=QJsonArray{QJsonObject{{"type","speech_metadata"},{"style",estilo}}};
    }
    return parte;
}
}
