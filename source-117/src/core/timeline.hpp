#pragma once

#include <cstdint>
#include <optional>
#include <memory>
#include <set>
#include <map>
#include <unordered_map>
#include <string>
#include <vector>
#include <functional>

namespace catarina {

// Modelo operacional V0.4 - independente de Qt, dispositivos e arquivos de audio.
// O codigo do acervo nunca e usado como identidade da insercao.
enum class BlockType { Musical, Commercial };
enum class ItemType { Music, Commercial, Vinheta, Tts, Txt, Pause, Other, Track }; // Track = TRILHA em loop; manter IDs numericos antigos
enum class InsertSide { Before, After };

struct Item {
    std::string id;                  // UID unico da ocorrencia na playlist
    std::string code;                // codigo do audio no catalogo (pode repetir)
    std::string title;
    std::string path;
    ItemType type = ItemType::Other;
    int durationSeconds = 0;        // zero = desconhecida (ou pausa)
};

struct Block {
    std::string id;                  // preservado mesmo quando fica vazio
    std::string date;                // yyyy-MM-dd
    int minuteOfDay = 0;            // 0 a 1439, somente referencia de origem
    BlockType type = BlockType::Musical;
    std::string label;
    std::vector<Item> items;
    bool hardStart = false;          // barreira de relogio (! ou ~)
    bool flexibleStart = false;      // ~ aguarda o fim da ocorrencia
    int fixedWaitSeconds = -1;        // -1 herdar, 0 aguardar fim, >0 limite
    bool fixedOverride = false;      // configuracao manual deste bloco/data
};

class Timeline final {
public:
    struct SyncReport {
        std::string failureReason; // motivo concreto caso recuse a transacao
        std::size_t updatedBlocks = 0;
        std::size_t addedFutureBlocks = 0;
        std::size_t protectedBlocks = 0;
        std::size_t newBlocksIgnoredToday = 0;
        std::size_t missingSourceBlocksPreserved = 0;
        std::size_t mergedTxtItems = 0;
        std::size_t sourceOnlyUpdatedBlocks = 0;
        std::size_t verifiedConcurrentBlocks = 0;
        std::size_t forcedSourceBlocks = 0;
        std::set<std::string> authoritativeGradeApplied;
        std::size_t preservedPendingItems = 0;
        std::size_t skippedPendingBlocks = 0;
        std::size_t recoveredPendingItems = 0; // marcadores sem audio ao recuperar dia ausente
        std::size_t skippedActiveBlocks = 0;
        std::set<std::string> skippedSourceBlockIds;
        std::size_t untrackedManualBlocks = 0;
        std::set<std::string> untrackedManualIds;
    };

    struct Eta {
        std::string itemId;
        std::optional<std::int64_t> secondsFromNow;
    };

    // Edicoes atomicas: erro nao altera playlist nem revisao.
    bool addBlock(Block block);
    // Carga atomica de uma fotografia completa, apenas em timeline vazia/parada.
    bool loadEmptySnapshot(std::vector<Block> blocks);
    bool insertItem(const std::string& blockId, Item item,
                    const std::string& anchorId = {},
                    InsertSide side = InsertSide::Before);
    bool deleteItem(const std::string& itemId);
    // Commit síncrono, sem eventos/reentrância: rollback limitado ao bloco
    // alterado. O callback deve apenas publicar o estado, sem editar a Timeline.
    enum class DeleteResult { Rejected, Published, PublishFailed };
    DeleteResult deleteItemAndPublish(const std::string& itemId,const std::function<bool()>& publish);
    // Sucessor da ocorrência antes de excluir; nunca retorna um item anterior/protegido.
    std::string deletionSuccessor(const std::string& itemId) const;
    bool clearBlock(const std::string& blockId);
    bool moveItem(const std::string& itemId, const std::string& destinationBlockId,
                  const std::string& anchorId = {},
                  InsertSide side = InsertSide::Before);
    bool updateItemDuration(const std::string& itemId, int seconds);
    bool publishFutureTtsPath(const std::string& itemId,const std::string& previousPath,
                              const std::string& newPath,int seconds);

    // Posicionamento pelo relogio e somente uma decisao de partida do operador.
    // next() nunca consulta o horario nem volta ao inicio automaticamente.
    // Mesclagem atomica somente de itens de blocos ainda nao executados.
    // Nunca remove um bloco existente pelo desaparecimento do TXT.
    // Nunca cria novos blocos no dia atual. Protege alteracoes do operador.
    // Com baselines da fonte, blocos manuais FUTUROS recebem apenas itens
    // efetivamente NOVOS no TXT; nenhum audio local e substituido/removido.
    // Sem baseline verificado, bloqueia o conflito para evitar ressuscitar exclusoes.
    using SourceBaselines = std::map<std::string, std::vector<std::string>>;
    static std::string sourceSignature(const Item& item);
    using VinhetaAliases = std::map<std::pair<std::string,std::string>, std::pair<std::string,std::string>>;
    static std::string normalizedMediaPath(std::string path);
    std::size_t repairStoppedVinhetas(const VinhetaAliases& aliases, const std::string& today,
        int minuteOfDay, const std::set<std::string>& sealed, SourceBaselines& baselines);
    bool synchronizeSources(const std::vector<Block>& sourceBlocks,
                            const std::string& today,
                            const std::set<std::string>& protectedIds,
                            SyncReport& report,
                            const SourceBaselines* sourceBaselines=nullptr,
                            const std::set<std::string>* mergeableManualIds=nullptr,
                            bool approveUntrackedMerge=false,
                            const std::map<std::string,std::set<std::size_t>>* unresolvedSlots=nullptr,
                            bool approveUntrackedSourceReplace=false,
                            bool restoreMissingToday=false, int nowMinute=-1,
                            const std::set<std::string>* authoritativeGradeIds=nullptr);
    // Reconcilia NOMES PENDENTES da GRADE somente quando um unico arquivo
    // ja esta identificado neste mesmo bloco; repeticoes do nome podem
    // usar a mesma gravacao, mas recebem IDs proprios por ocorrencia.
    Block reconcileKnownPending(const Block& source,
                                const std::set<std::size_t>& pending) const;

    // Reconstrucao EXPLICITA de UM unico bloco ainda nao iniciado.
    // Nao usa conciliacao de posicoes, marca "manual" ou baseline antigo.
    // Itens pendentes podem permanecer sem audio, desde que operador confirme.
    bool restoreUnstartedBlock(const Block& source, const std::string& today,
                               std::string& error);

    // Regerar uma data FUTURA inteira, mantendo outras datas, ID do bloco no ar
    // e historico. Nunca substitui hoje ou ontem. Modo automatico respeita
    // blocos editados manualmente; override manual exige ordem explicita.
    bool replaceFutureDay(const std::string& date,
                          const std::string& today,
                          const std::vector<Block>& dayBlocks,
                          const std::set<std::string>& protectedBlockIds,
                          bool operatorApproved,
                          std::string& error);
    // Consulta pura: previsualiza exatamente o bloco que startAt escolheria.
    std::optional<std::string> startBlockForTime(const std::string& date, int minuteOfDay) const;
    bool startAt(const std::string& date, int minuteOfDay);
    bool startFromBeginning();
    bool next();
    // Excecao explicita para horario FIXO; somente salta para bloco posterior.
    bool jumpToFixedBlock(const std::string& blockId);
    bool setFixedRule(const std::string& blockId, bool fixed, bool flexible, int waitSeconds,
                      const std::string& today, int nowMinute, const std::set<std::string>& sealed = {}, bool localOverride=true);
    void stop();
    // Protege a sequencia ja carregada nos decks, sem bloquear edicoes posteriores.
    bool protectQueuedIds(const std::vector<std::string>& ids);
    void clearQueuedIds() noexcept { queuedIds_.clear(); }

    std::optional<Item> current() const;
    std::optional<Item> upcoming() const;
    std::optional<std::string> currentBlockId() const;
    bool hasStarted() const noexcept { return currentId_.has_value(); }
    bool exhausted() const noexcept { return exhausted_; }
    std::uint64_t revision() const noexcept { return revision_; }
    const std::vector<Block>& blocks() const noexcept { return blocks_; }
    // Identidade imutavel do conteudo, independente do cursor.
    using ContentToken = std::shared_ptr<const int>;
    ContentToken contentToken() const noexcept { return contentToken_; }
    // Identidade da coleção de mídias, independente da sua ordem. Somente
    // moveItem conserva este token. O cálculo de ETA continua usando contentToken.
    ContentToken mediaToken() const noexcept { return mediaToken_; }
    std::vector<Eta> estimateUpcoming(std::optional<int> remainingOnCurrentSeconds,
        const std::unordered_map<std::string,int>& usefulDurations={}) const;

private:
    struct Pos { std::size_t block; std::size_t item; };
    std::vector<Block> blocks_;
    std::optional<std::string> currentId_;
    std::optional<Pos> currentPosition_;
    ContentToken contentToken_=std::make_shared<const int>(0);
    ContentToken mediaToken_=contentToken_;
    bool exhausted_ = false;
    std::uint64_t revision_ = 0;
    std::vector<std::string> queuedIds_;

    static bool validDate(const std::string& date);
    static bool validItem(const Item& item);
    static bool beforeOrEqual(Pos a, Pos b) noexcept;
    std::optional<std::size_t> blockPosition(const std::string& id) const;
    std::optional<Pos> itemPosition(const std::string& id) const;
    std::optional<Pos> nextPosition(std::size_t block, std::size_t item) const;
    bool isProtected(Pos position) const;
    bool commit(std::vector<Block>&& staged);
    bool commitLocalItems(std::size_t block, std::vector<Item>&& items,
                          std::optional<std::size_t> secondBlock=std::nullopt,
                          std::vector<Item>&& secondItems={},bool orderOnly=false);
    bool queuedOrderValid(const std::vector<Block>& staged,
                          const std::vector<std::string>& ids) const;
};

} // namespace catarina
