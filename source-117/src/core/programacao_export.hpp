#pragma once
#include "timeline.hpp"
#include <string>
#include <vector>
namespace catarina {
// Snapshot da grade realmente carregada na memoria, por data de origem.
// Nao e relatorio de execucao nem promessa de horario exato de entrada dos itens.
std::vector<std::string> loadedProgrammingDates(const std::vector<Block>& blocks);
// Texto operacional EDITAVEL com GRADE musical por data, no formato
// reconhecido pelo parser de GRADE. Nao inclui nem altera o MAPA semanal.
// String vazia = a grade nao pode ser exportada sem perder comandos.
std::string dailyEditableGradeTxt(const std::vector<Block>& blocks, const std::string& day);
std::string loadedProgrammingTxt(const std::vector<Block>& blocks,
                                 const std::string& day,
                                 const std::string& generatedAt);
}
