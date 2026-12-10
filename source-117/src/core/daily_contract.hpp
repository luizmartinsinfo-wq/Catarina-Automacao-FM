#pragma once
#include "timeline.hpp"
#include <string>
#include <vector>

namespace catarina::daily {
struct Day {
    std::string date;
    std::vector<Block> blocks;
};
// Separacao sem modificar a playlist. Conserva identidade, ordem e blocos
// vazios. Uma inconsistencia interrompe TODA a operacao.
bool validate(const Timeline& timeline,std::string& error);
std::vector<Day> split(const Timeline& timeline,std::string& error);
}
