#pragma once
#include "registered_folders.hpp"
#include <filesystem>
#include <string>
#include <vector>
#include <map>

namespace catarina::hora_certa {
struct Sequence {
    bool ok=false;
    std::string voiceCode;
    bool hasIntro=false; // frase ausente: HORA + MIN continuam funcionando
    std::vector<std::filesystem::path> clips; // frase opcional + hora + minuto; comando atomico
    std::string error;
};

// Fotografia de bancos: leitura de disco somente na criacao, consulta sem I/O.
struct BankIndex {
    std::string path;
    std::map<std::string,std::vector<std::filesystem::path>> clips;
};
using BankIndexes = std::map<std::string,BankIndex>;
BankIndexes indexBanks(const catalog::FolderRegistry& registry);
Sequence resolveIndexed(const catalog::FolderRegistry& registry,const BankIndexes& indexes,
                 const std::string& command,int hour,int minute,
                 const std::string& previousVoice,const std::string& previousPhrase);

// Apenas previsao visual: uma sequencia candidata por voz cadastrada,
// sem sortear/alterar a voz que sera usada na execucao real.
std::vector<Sequence> forecastCandidates(const catalog::FolderRegistry& registry,
                 const std::string& command, int hour, int minute);

// HORA_CERTA escolhe uma voz; o codigo da pasta escolhe a voz cadastrada.
// Em nenhum caso seleciona um audio aleatorio da pasta como musica.
bool isCommand(const std::string& code, const catalog::FolderRegistry& registry);
Sequence resolve(const catalog::FolderRegistry& registry,
                 const std::string& command, int hour, int minute,
                 const std::string& previousVoice,
                 const std::string& previousPhrase);
} // namespace catarina::hora_certa
