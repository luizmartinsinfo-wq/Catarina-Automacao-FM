#pragma once
#include <QString>
#include <functional>
class QWidget;

// Confere GRADE/MAPA; o carregamento direto somente acontece por acao
// explicita do operador, encaminhada ao estudio pela funcao callback.
using TxtApplyCallback = std::function<bool(const QString& startDate, int days)>;
void showTxtPreview(QWidget* parent, TxtApplyCallback onApply = {});
