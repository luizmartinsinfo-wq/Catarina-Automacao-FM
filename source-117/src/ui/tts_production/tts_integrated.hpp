#pragma once
#include <QString>
class QWidget;
// Um unico CatarinaAutomacaoFM.exe: producao na mesma QApplication,
// geracao automatica em processo filho do MESMO executavel.
QString integratedTtsDataPath();
QWidget* showIntegratedTtsProduction(const QString& commandId=QString(),const QString& section=QString());
