#include "grade_mix_preview.hpp"

namespace catarina::mix {
std::optional<GradeMixSelection> selectGradeMixPreview(const Timeline& timeline,
    const std::string& selectedItemId, std::string& explanation) {
    explanation.clear();
    if(selectedItemId.empty()) {
        explanation = "Selecione uma musica de saida ou a vinheta entre duas musicas.";
        return std::nullopt;
    }
    for(const auto& block : timeline.blocks()) {
        for(std::size_t i=0;i<block.items.size();++i) {
            if(block.items[i].id!=selectedItemId)continue;
            const auto& items=block.items;
            std::size_t first=i;
            if(items[i].type==ItemType::Vinheta) {
                if(i==0 || i+1>=items.size() ||
                    items[i-1].type!=ItemType::Music || items[i+1].type!=ItemType::Music) {
                    explanation="A vinheta selecionada deve estar imediatamente entre duas musicas do mesmo bloco.";
                    return std::nullopt;
                }
                first=i-1;
            }
            if(items[first].type!=ItemType::Music) {
                explanation="Selecione uma musica ou uma vinheta entre duas musicas.";
                return std::nullopt;
            }
            if(first+1>=items.size()) {
                explanation="Nao ha outro item depois desta musica no mesmo bloco. Nada sera ignorado ou pulado.";
                return std::nullopt;
            }
            GradeMixSelection result;
            result.blockId=block.id;
            result.musicAId=items[first].id;
            result.musicAPath=items[first].path;
            std::size_t b=first+1;
            if(items[b].type==ItemType::Vinheta) {
                if(b+1>=items.size() || items[b+1].type!=ItemType::Music) {
                    explanation="Para testar VINHETA-PONTE, a sequencia deve ser musica, vinheta, musica (sem interrupcoes).";
                    return std::nullopt;
                }
                result.bridge=true;
                result.vinhetaId=items[b].id;
                result.vinhetaPath=items[b].path;
                ++b;
            } else if(items[b].type!=ItemType::Music) {
                explanation="O proximo item nao e musica nem vinheta-ponte. A previa nao pula comerciais ou pausas.";
                return std::nullopt;
            }
            result.musicBId=items[b].id;
            result.musicBPath=items[b].path;
            if(result.musicAPath.empty() || result.musicBPath.empty() ||
               (result.bridge && result.vinhetaPath.empty())) {
                explanation="Um dos audios da transicao nao possui arquivo. A grade nao sera alterada.";
                return std::nullopt;
            }
            explanation=result.bridge?"VINHETA-PONTE a partir da grade; tres decks, sem alterar a ordem.":
                                       "Crossfade de duas musicas a partir da grade; sem alterar a ordem.";
            return result;
        }
    }
    explanation="O item selecionado nao foi encontrado na playlist operacional.";
    return std::nullopt;
}
} // namespace catarina::mix
