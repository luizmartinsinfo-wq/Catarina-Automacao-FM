#pragma once
#include "timeline.hpp"
#include <cstddef>
#include <string>
#include <vector>

namespace catarina {
struct PlaylistSlice {
    std::size_t first = 0;   // primeiro audio da janela (contagem dentro do dia)
    std::size_t last = 0;    // limite exclusivo
    std::size_t focus = 0;
    std::size_t total = 0;   // toda a programacao do dia permanece no motor
};

// Calcula a janela VISUAL sem modificar a Timeline, a fila preparada nem o cursor.
// blockFocus prevalece para localizar FIXO; manualMinute para consulta explicita.
PlaylistSlice visiblePlaylistSlice(const std::vector<Block>& blocks,
    const std::string& date, const std::string& onAirId,
    const std::string& blockFocus, int manualMinute,
    std::size_t history = 6, std::size_t ahead = 72);
}
