#pragma once

#include "audio_catalog.hpp"
#include "plan_staging.hpp"

#include <filesystem>
#include <map>
#include <string>

namespace catarina::direct {

// So PREPARA uma playlist independente. Nao reescreve o TXT, o cadastro,
// o journal, a playlist existente nem aciona qualquer dispositivo de audio.
struct Request {
    std::filesystem::path gradeFolder;
    std::filesystem::path mapaFolder;
    std::filesystem::path catalogFile;
    std::filesystem::path foldersFile;
    std::filesystem::path selectionsFile;
    std::string fromDate;
    int days = 2;
    std::string ttsAudioFolder; // WAVs fora do Acervo
    bool allowPartialForSync = false; // SOMENTE sincronizacao de blocos futuros
    rules::SmartMusicDraw* smartDraw = nullptr; // optional, local to one prepare()
};

struct Result {
    staging::PreparedPlan prepared;
    std::map<std::string,std::string> sourceFiles; // actual selected TXT per block
    catalog::SelectionJournal selections; // Novos sorteios ainda NAO persistidos.
    bool ready() const noexcept { return prepared.ready(); }
};

Result prepare(const Request& request);

} // namespace catarina::direct
