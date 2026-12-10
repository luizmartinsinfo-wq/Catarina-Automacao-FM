#pragma once

#include "audio_catalog.hpp"
#include "legacy_txt_plan.hpp"
#include "timeline.hpp"

#include <cstddef>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace catarina::staging {

// Etapa independente da reproducao: transforma uma leitura GRADE/MAPA ja
// resolvida em uma NOVA Timeline. Nunca toca audio nem altera a playlist ativa.
// Falhas graves bloqueiam; audio ausente fica visivel sem caminho executavel.
struct PreparedPlan {
    Timeline timeline;
    std::vector<std::string> errors;   // Falhas graves: nunca carregar
    std::vector<std::string> warnings; // Audios ausentes: manter posicao sem tocar
    // Modo sincronizacao AO VIVO: identifica tokens indecisos por indice,
    // sem fabricar um audio nem bloquear a edicao valida na mesma linha.
    std::map<std::string,std::set<std::size_t>> unresolvedSlots;
    std::vector<std::string> unresolvedReasons;
    std::size_t missingCount=0;
    std::size_t blockCount=0;
    std::size_t itemCount=0;
    bool ready() const noexcept { return errors.empty() && blockCount>0; }
};

// Mapa exclusivamente de vinhetas orfas com destino unico e assinatura verificada.
Timeline::VinhetaAliases verifiedVinhetaAliases(const catalog::Catalog& catalog,
                                               const catalog::FolderRegistry& registry);

PreparedPlan prepare(const txt::ReadResult& plan,
                     const catalog::Catalog& catalog,
                     catalog::SelectionJournal& journal,
                     const catalog::FolderRegistry* registry = nullptr,
                     bool partialUpdate = false,
                     const std::string& ttsAudioFolder = {},
                     rules::SmartMusicDraw* smartDraw = nullptr);

} // namespace catarina::staging
