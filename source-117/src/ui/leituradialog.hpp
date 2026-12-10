#pragma once

#include <QAudioDevice>
#include <QString>
#include <functional>
class QWidget;

// Acesso manual a configuracao/edicao dos TXT. Nao precisa de pre-escuta.
// A reproducao manual so e habilitada se a placa PRE nao for a placa AR.
void showLeituraMiniPlaylist(QWidget* parent, const QAudioDevice& previewDevice,
                             double previewMasterVolume, bool previewIsolated,
                             const QString& selectedTxt = {});

// Chamado SOMENTE quando o ItemType::Txt chega ao cursor real da GRADE.
// Abrir e iniciar vinheta automaticamente na SAIDA AR, em modo NAO MODAL.
// Em caso de falha, NAO avanca a GRADE: aguarda correcao do operador.
bool beginProgrammedLeitura(QWidget* parent,const QString& txt,
                            const QAudioDevice& arDevice,double arMasterVolume,
                            std::function<void()> onDone,
                            std::function<void()> onStopped,
                            QString& error);

// Para a mini playlist se STOP, PROXIMO ou FIXO interromper o TXT corrente.
// Nao dispara onDone/onStopped nestas interrupcoes internas.
void cancelProgrammedLeitura();
bool programmedLeituraActive();
void updateProgrammedLeituraVolume(double arMasterVolume);

// Pasta inicial para criar os boletins; separada das fontes TXT GRADE/MAPA.
QString leituraTxtFolder();

// Exporta texto produzido para uma nova mini playlist, sem tocar ou alterar a GRADE.
QString createTtsMiniPlaylist(const QString& title,const QString& text,QString& error);
