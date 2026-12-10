#pragma once
#include "radio_programs.hpp"
#include <QString>
#include <vector>
class QWidget;

// Configuracoes da identidade sonora, armazenadas no QSettings usado por
// todo o Catarina (incluido nos backups gerais do programa).
std::vector<catarina::radio::Program> readRadioPrograms();
QString radioAutomaticVoiceFolder();
void showProgramacaoRadioDialog(QWidget* parent);
