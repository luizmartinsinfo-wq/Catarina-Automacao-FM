#pragma once
#include "playlist_mix_lab.hpp"
#include <cstddef>
#include <cstdint>
#include <string>

namespace catarina::mix {
// A transicao manual NAO modifica os perfis automáticos. Replaneja somente
// a janela atual e os cues futuros, preservando IDs e a ordem da grade.
// A chegada do proximo fica em volume integral; SOMENTE o audio anterior
// recebe fade-out, a partir do instante do clique do operador.
bool retimeManualNext(LabPlan& plan,std::size_t current,
                      std::int64_t nowMs,std::int64_t fadeMs,
                      bool loopingTrack,std::string& error);
// Fim de lote diante de PAUSA, TXT ou FIXO: faz fade do audio corrente
// sem atravessar a barreira, deixando a rotina operacional assumir depois.
bool retimeManualBarrier(LabPlan& plan,std::size_t current,
                         std::int64_t nowMs,std::int64_t fadeMs,
                         bool loopingTrack,std::string& error);
}
