#pragma once
#include "timeline.hpp"
#include <optional>
#include <string>

namespace catarina::mix {
// Seleciona APENAS a sequencia real de itens contiguos de UM MESMO BLOCO.
// Nenhum acesso a arquivos/dispositivos e nenhuma alteracao da Timeline.
// O player AR nao deve consumir este resultado: uso exclusivo da pre-escuta.
struct GradeMixSelection {
    std::string blockId;
    std::string musicAId;
    std::string musicAPath;
    std::string musicBId;
    std::string musicBPath;
    std::string vinhetaId;
    std::string vinhetaPath;
    bool bridge = false;
};

// O operador pode selecionar a musica de saida OU a vinheta intermediaria.
// Rejeita pausas, comerciais, outros tipos, troca de bloco e audio sem caminho.
std::optional<GradeMixSelection> selectGradeMixPreview(const Timeline& timeline,
    const std::string& selectedItemId, std::string& explanation);
}
