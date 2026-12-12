#include "plan_staging.hpp"
#include "streaming_item.hpp"
#include "tts_identity.hpp"

#include <map>
#include <string>
#include <utility>

namespace catarina::staging {
namespace {
ItemType typeForCategory(const std::string& category) {
    if(category=="MUSICA") return ItemType::Music;
    if(category=="COMERCIAL") return ItemType::Commercial;
    if(category=="VINHETA") return ItemType::Vinheta;
    if(category=="TRILHA") return ItemType::Track;
    return ItemType::Other;
}
void addError(PreparedPlan& out, const std::string& error) {
    // Guardar contagem suficiente sem produzir centenas de milhares de linhas na UI.
    if(out.errors.size()<40)out.errors.push_back(error);
    else if(out.errors.size()==40)out.errors.push_back("Outras pendencias omitidas. Corrija os primeiros erros e confira novamente.");
}
std::string location(const txt::PlannedBlock& block) {
    return block.source+" "+block.date+" "+std::to_string(block.minuteOfDay/60)+":"+
           (block.minuteOfDay%60<10?"0":"")+std::to_string(block.minuteOfDay%60);
}
}

Timeline::VinhetaAliases verifiedVinhetaAliases(const catalog::Catalog& catalog,
                                               const catalog::FolderRegistry& registry) {
    Timeline::VinhetaAliases out;
    std::map<std::string,bool> verified;
    for(const auto& old:catalog.records()){
        const auto* dest=catalog.relocatedVinheta(old,registry);
        if(!dest)continue;
        auto it=verified.find(dest->id);
        if(it==verified.end())it=verified.emplace(dest->id,catalog::Catalog::signatureMatches(*dest)).first;
        if(it->second)out.emplace(std::make_pair(old.code,Timeline::normalizedMediaPath(old.path)),
                                   std::make_pair(dest->code,dest->path));
    }
    return out;
}

PreparedPlan prepare(const txt::ReadResult& plan,
                     const catalog::Catalog& catalog,
                     catalog::SelectionJournal& journal, const catalog::FolderRegistry* registry, bool partialUpdate,
                     const std::string& ttsAudioFolder, rules::SmartMusicDraw* smartDraw) {
    PreparedPlan out;
    for(const auto& message:plan.errors) addError(out,"Falha na leitura TXT: "+message);
    if(plan.blocks.empty())addError(out,"Nenhum bloco encontrado na GRADE/MAPA selecionada.");
    // Falhas das fontes configuradas abortam toda a janela; nunca exportar
    // apenas a GRADE quando o MAPA estiver inacessivel.
    if(!out.errors.empty()) return out;

    catalog::PoolCache pool;
    const catalog::ResolutionIndex index(catalog);
    std::map<std::string,bool> checkedRecord; // conferir amostra uma vez por arquivo
    for(const auto& block:plan.blocks) {
        if(block.source!="GRADE" && block.source!="MAPA") {
            addError(out,"Fonte desconhecida: "+location(block));continue;
        }
        auto resolved=catalog::resolve(block,catalog,journal,&pool,registry,smartDraw,&index);
        Block operational;
        operational.id=block.id;
        operational.date=block.date;
        operational.minuteOfDay=block.minuteOfDay;
        operational.type=block.source=="MAPA"?BlockType::Commercial:BlockType::Musical;
        operational.label=block.program.empty()?block.source:(block.source+" / "+block.program);
        operational.hardStart=block.hardStart;
        operational.flexibleStart=block.flexibleStart;
        bool blockOk=true;
        auto preserveUnresolved=[&](std::size_t i,const std::string& why){
            if(!partialUpdate) { addError(out,why); blockOk=false; return; }
            out.unresolvedSlots[block.id].insert(i);
            if(out.unresolvedReasons.size()<40)out.unresolvedReasons.push_back(why);
            // Este marcador NUNCA pode chegar ao AR: synchronizeSources
            // preserva exatamente o audio anterior nesta posicao ou recusa
            // o bloco quando nao houver correspondencia segura.
            Item unresolved;
            unresolved.id=block.id+"#"+std::to_string(i);
            unresolved.code=resolved.tokens.at(i).token; // token solicitado para reconciliar mesmo com indices deslocados
            unresolved.title="ITEM PENDENTE - NAO EXECUTAR";
            unresolved.type=ItemType::Other;
            operational.items.push_back(std::move(unresolved));
        };
        for(std::size_t i=0;i<resolved.tokens.size();++i) {
            const auto& token=resolved.tokens[i];
            // R21Z18F: codigo TTS no TXT; a voz pode ainda nao estar gerada.
            // A identidade por ocorrencia impede reutilizar WAV de outro bloco.
            bool commercialTtsCollision=false;
            if(block.source=="MAPA" && catarina::ttsbridge::validCode(token.token)){
                for(const auto* record:index.byCode(token.token))
                    if(record->category=="COMERCIAL"){commercialTtsCollision=true;break;}
                if(registry){
                    if(const auto* folder=registry->byCode(token.token))
                        commercialTtsCollision= commercialTtsCollision || folder->category=="COMERCIAL";
                }
            }
            if((block.source=="GRADE" || (block.source=="MAPA" && !commercialTtsCollision)) &&
               !ttsAudioFolder.empty() && catarina::ttsbridge::validCode(token.token)){
                const std::string uid=block.id+"#"+std::to_string(i);
                Item tts;
                tts.id=uid;tts.code=token.token;
                tts.title="TTS - "+token.token;
                tts.path=catarina::ttsbridge::outputFile(ttsAudioFolder,uid);
                tts.type=ItemType::Tts;tts.durationSeconds=0;
                operational.items.push_back(std::move(tts));
                continue;
            }
            if(token.token.starts_with("[STREAM:")){
                auto stream=streaming::parse(token.token);
                if(!stream){preserveUnresolved(i,"STREAMING invalido em "+location(block));continue;}
                stream->id=block.id+"#"+std::to_string(i);
                operational.items.push_back(std::move(*stream));continue;
            }
            if(token.status=="COMANDO_TXT"){
                Item leitura;
                leitura.id=block.id+"#"+std::to_string(i);
                leitura.code="TXT";
                leitura.title=token.filename;
                leitura.path=token.path;
                leitura.type=ItemType::Txt;
                operational.items.push_back(std::move(leitura));
                continue;
            }
            if(token.status=="COMANDO_HORA_CERTA"){
                Item clock;
                clock.id=block.id+"#"+std::to_string(i);
                clock.code=token.code;
                clock.title=token.filename;
                clock.type=ItemType::Other; // manter contrato JSON/enum legado
                clock.durationSeconds=0; // horario real definido no momento do AR
                operational.items.push_back(std::move(clock));
                continue;
            }
            if(token.status=="COMANDO_PAUSA"){
                Item pause;
                pause.id=block.id+"#"+std::to_string(i);
                pause.code="PAUSA";
                pause.title="PAUSA PROGRAMADA";
                pause.type=ItemType::Pause;
                operational.items.push_back(std::move(pause));
                continue;
            }
            // Ausencia do audio nao apaga a insercao, nao altera a sequencia e
            // jamais permite escolher outro comercial ou outra musica sem ordem.
            // Comandos nao suportados, codigos ambiguos e fontes incompatíveis
            // continuam sendo erros de seguranca e bloqueiam a carga.
            if(!token.ok()) {
                if(token.status=="NAO_ENCONTRADO" || token.status=="FIXADO_AUSENTE" || token.status=="CADASTRO_PENDENTE") {
                    Item missing;
                    missing.id=block.id+"#"+std::to_string(i);
                    missing.code=token.token;
                    missing.title="AUDIO AUSENTE - "+token.token;
                    missing.path.clear(); // nunca tocar um caminho desatualizado
                    missing.type=block.source=="MAPA"?ItemType::Commercial:ItemType::Other;
                    if(block.source=="GRADE" && registry) {
                        if(const auto* folder=registry->byCode(token.token))
                            missing.type=typeForCategory(folder->category);
                    }
                    operational.items.push_back(std::move(missing));
                    ++out.missingCount;
                    if(out.warnings.size()<40)
                        out.warnings.push_back("AUDIO AUSENTE: "+location(block)+
                            ", comando "+std::to_string(i+1)+" ("+token.token+") - "+token.status);
                    continue;
                }
                preserveUnresolved(i,"CODIGO/COMANDO INVALIDO / "+token.status+" em "+location(block)+
                             ", comando "+std::to_string(i+1)+" ("+token.token+")");
                continue;
            }
            const auto* record=index.byId(token.recordId);
            if(!record || record->code!=token.code || record->path!=token.path ||
               (!catalog::Catalog::available(*record)||!catalog::Catalog::inValidity(*record,block.date,block.minuteOfDay))) {
                preserveUnresolved(i,"Arquivo alterado ou indisponivel: "+location(block)+" "+token.token);
                continue;
            }
            auto it=checkedRecord.find(record->id);
            if(it==checkedRecord.end())
                it=checkedRecord.emplace(record->id,catalog::Catalog::signatureMatches(*record)).first;
            if(!it->second) {
                preserveUnresolved(i,"Assinatura do audio DIFERENTE do cadastro: "+record->filename+
                             " em "+location(block)+". Reconfira o arquivo.");
                continue;
            }
            Item item;
            item.id=block.id+"#"+std::to_string(i); // identidade da OCORRENCIA, estavel
            item.code=record->code;
            item.title=record->filename;
            item.path=record->path;
            item.type=typeForCategory(record->category);
            item.durationSeconds=0; // Qt conhece duracao ao carregar; nao inventar
            operational.items.push_back(std::move(item));
        }
        if(!blockOk)continue;
        // addBlock valida datas, ordem e unicidade dos IDs. O objeto eh
        // separado da Timeline atual, sem alterar o player.
        out.itemCount+=operational.items.size();
        if(!out.timeline.addBlock(std::move(operational))) {
            addError(out,"Bloco invalido/duplicado: "+location(block));
        } else ++out.blockCount;
    }
    // Falhas graves descartam a fila. Ausencia de audio cria um item visivel
    // e mudo, preservando a ordem, o bloco, o codigo e a identidade.
    if(!out.errors.empty()){
        out.timeline=Timeline{};
        out.blockCount=0;
        out.itemCount=0;
        out.missingCount=0;
        out.warnings.clear();
    }
    return out;
}
} // namespace catarina::staging
