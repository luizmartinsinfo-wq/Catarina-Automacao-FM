#pragma once
#include "legacy_txt_plan.hpp"
#include "registered_folders.hpp"

#include <filesystem>
#include <set>
#include <map>
#include <string>
#include <vector>

namespace catarina::rules { class SmartMusicDraw; }

namespace catarina::catalog {

// Codigo do acervo e identificador de insercao na playlist sao entidades distintas.
struct Record {
    std::string id;
    std::string folderId; // pasta escolhida manualmente no cadastro V0.8
    std::string code;
    std::string category; // MUSICA, VINHETA, COMERCIAL, TRILHA, ...
    std::string filename; // nome completo, usado para validar compartilhamento de codigos
    std::string path;     // caminho UTF-8; pode mudar sem trocar o ID/codigo
    std::string signature; // tamanho e amostras do conteudo para reassociacao segura
    bool manualCode = false;
    std::string validFrom; // inclusive, YYYY-MM-DD; empty = unrestricted
    std::string validUntil;
};

struct ScanResult {
    int foundFiles = 0;
    int newRecords = 0;
    int movedFiles = 0;
    int transferred = 0;
    int removedRecords = 0;
    int updatedRecords = 0;
    int unchanged = 0;
    int uncatalogued = 0;
    std::vector<std::string> warnings;
};

class Catalog final {
public:
    bool load(const std::filesystem::path& path, std::string& error);
    bool save(const std::filesystem::path& path, std::string& error) const;
    ScanResult scan(const std::filesystem::path& root); // legado V0.7; nao utilizado na V0.8
    ScanResult scanRegistered(const FolderEntry& folder, const FolderRegistry* registry = nullptr,
                              bool transferExisting = false, bool onlyStableNew = false);
    // Registra apenas um audio novo de pasta ja cadastrada, preservando IDs e codigos.
    bool ensureRegisteredFile(const std::filesystem::path& file, const FolderRegistry& folders,
                              bool& changed, std::string& error);
    // Marcadores: reutilizar a identidade do mesmo arquivo, mesmo se o cadastro
    // de pasta foi recriado. Nao transfere pasta, codigo ou categoria.
    bool ensureMarkerFile(const std::filesystem::path& file, const FolderRegistry& folders,
                          std::string& recordId, bool& changed, std::string& error);
    bool changeCode(const std::string& id, std::string code, std::string& error);
    static bool publishPrepared(const std::filesystem::path& prepared,const std::filesystem::path& target,std::string& error);
    bool changeCategory(const std::string& id, std::string category, std::string& error);
    const std::vector<Record>& records() const noexcept { return records_; }
    const Record* byId(const std::string& id) const;
    std::vector<const Record*> byCode(const std::string& code) const;
    std::vector<const Record*> byCategory(const std::string& category) const;
    std::vector<const Record*> byFolder(const std::string& id) const;
    static bool validCode(const std::string& code, const std::string& category);
    static bool available(const Record& record);
    static bool validDate(const std::string& date);
    static bool validBoundary(const std::string& value);
    static bool validRange(const std::string& from,const std::string& until);
    static bool inValidity(const Record& record,const std::string& day,int minute=0);
    static std::filesystem::path validityFile(std::filesystem::path catalogFile);
    bool setValidity(const std::string& id,const std::string& from,const std::string& until,std::string& error);
    bool saveValidity(const std::filesystem::path& catalogFile,std::string& error) const;
    // Alias de vinheta orfa: somente destino cadastrado pelo prefixo original.
    const Record* relocatedVinheta(const Record& old, const FolderRegistry& registry) const;
    // Conferencia adicional para exportacao operacional (amostras do audio).
    static bool signatureMatches(const Record& record);
    static const std::vector<std::string>& categories();
private:
    bool ensureFile(const std::filesystem::path& file, const FolderRegistry& folders,
                    bool& changed, std::string& error, std::string* markerId);
    std::vector<Record> records_;
    std::string generateCode(const std::string& category) const;
    std::string generateFolderCode(const std::string& prefix, const FolderRegistry* registry) const;
    std::string generateId() const;
};

struct TokenResolution {
    std::string token;
    std::string status; // RESOLVIDO, NAO_ENCONTRADO, AMBIGUO, FIXADO_AUSENTE, COMANDO_PENDENTE
    std::string recordId;
    std::string code;
    std::string filename;
    std::string path;
    std::string details;
    bool ok() const noexcept { return status=="RESOLVIDO"; }
};

struct BlockResolution {
    std::string blockId;
    std::vector<TokenResolution> tokens;
    int resolved = 0;
    int pending = 0;
};

class SelectionJournal final {
public:
    bool load(const std::filesystem::path& path, std::string& error);
    bool save(const std::filesystem::path& path, std::string& error) const;
    const std::string* find(const std::string& key) const;
    void pin(const std::string& key, const std::string& recordId);
    void unpinForValidity(const std::string& key);
    // Cada codigo Cnnn representa um grupo; a selecao e persistente por ocorrencia.
    // O cursor do rodizio sobrevive a reaberturas e continua entre dias.
    const std::string* selectCommercial(const std::string& key, const std::string& code,
                                        const std::vector<const Record*>& candidates);
    // Grupo livre: sorteio persistido por ocorrencia, evitando repeticao imediata.
    const Record* selectGroup(const std::string& key,const std::string& code,
                              const std::vector<const Record*>& candidates);
    bool changed() const noexcept { return dirty_; }
    static std::string key(const std::string& blockId, std::size_t index, const std::string& token);
private:
    std::map<std::string,std::string> choices_;
    // IDs ja usados na rodada corrente, na ordem de escolha.
    std::map<std::string,std::vector<std::string>> commercialCycle_;
    std::map<std::string,std::string> lastGroup_;
    bool dirty_=false;
};

// Non-owning index of a single immutable catalog during one TXT preparation.
 // The owning Catalog must outlive it and must not be mutated.
class ResolutionIndex final {
public:
    explicit ResolutionIndex(const Catalog& catalog);
    const Record* byId(const std::string& id) const;
    const std::vector<const Record*>& byCode(const std::string& code) const;
    const std::vector<const Record*>& byName(const std::string& name) const;
    int validityBoundary(const std::string& date,int minute) const;
private:
    std::map<std::string,const Record*> ids_;
    std::map<std::string,std::vector<const Record*>> codes_,names_;
    std::map<std::string,std::vector<int>> boundaries_;
};
using PoolCache = std::map<std::string, std::vector<const Record*>>;
BlockResolution resolve(const txt::PlannedBlock& block, const Catalog& catalog,
                        SelectionJournal& journal, PoolCache* poolCache = nullptr,
                        const FolderRegistry* registry = nullptr,
                        rules::SmartMusicDraw* smartDraw = nullptr,
                        const ResolutionIndex* index = nullptr);

} // namespace catarina::catalog
