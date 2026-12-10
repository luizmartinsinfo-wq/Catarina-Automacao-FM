#pragma once
#include <QString>
#include <array>
#include <optional>
class QWidget;
class QMediaPlayer;
class QAudioOutput;

// Apenas PRE-ESCUTA. Os itens ja foram selecionados na Timeline operacional
// por ID de ocorrencia; a janela NAO altera ordem, bloco, FIXO nem o AR.
struct PreviewGradeItems {
    std::array<QString,3> paths{}; // musica A, musica B, vinheta opcional
    bool bridge=false;
};
void showRealMixPreview(QWidget* parent,QMediaPlayer* officialPlayer,QAudioOutput* officialOutput,
    const std::optional<PreviewGradeItems>& fromGrade=std::nullopt);
