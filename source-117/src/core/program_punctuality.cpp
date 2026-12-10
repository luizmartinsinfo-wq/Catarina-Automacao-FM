#include "program_punctuality.hpp"
#include <algorithm>
#include <cctype>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace catarina::punctuality {
namespace {
// Compara caminhos completos, nunca nome/titulo. Windows nao diferencia
// maiusculas e barras em caminhos de arquivos; o armazenamento de caminhos
// continua sob responsabilidade do Acervo apos a formatacao do Windows.
std::string normalizeAudioPath(std::string path){
    for(char& c:path){
        if(c=='\\')c='/';
        else c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    while(path.find("//")!=std::string::npos)
        path.replace(path.find("//"),2,"/");
    return path;
}
bool validDate(const std::string& date){
    return date.size()==10 && date[4]=='-' && date[7]=='-' &&
        std::all_of(date.begin(),date.end(),[](char c){return c=='-'||(c>='0'&&c<='9');});
}
PunctualityState fromForecast(const long_forecast::Alignment& a,int tol){
    if(!a.predictedUnixMs.has_value()||!a.deviationMs.has_value())
        return PunctualityState::OutOfHorizon;
    if(a.confidence==long_forecast::Confidence::OperatorDependent)
        return PunctualityState::Conditional;
    if(a.confidence!=long_forecast::Confidence::Exact)
        return PunctualityState::Approximate;
    const std::int64_t tolerance=std::max(0,tol)*60000LL;
    return *a.deviationMs>tolerance?PunctualityState::Late:
         *a.deviationMs< -tolerance?PunctualityState::Ahead:PunctualityState::OnTime;
}
}
std::vector<ResolvedAnchor> resolveAnchors(const std::vector<ProgramOccurrence>& occurrences,
                                            const Timeline& timeline){
    // Associacoes feitas somente dentro da DATA do programa. Nao aceitar
    // um ID legado de outro dia em caso de sincronizacao ou reinicio.
    struct Found{std::string date;BlockType blockType;};
    std::unordered_map<std::string,Found> ids;
    for(const auto& b:timeline.blocks())for(const auto& item:b.items)
        if(!item.id.empty())ids.emplace(item.id,Found{b.date,b.type});
    std::vector<ResolvedAnchor> result;
    result.reserve(occurrences.size());
    for(const auto& o:occurrences){
        if(!o.monitored)continue;
        ResolvedAnchor a;a.source=o;
        if(o.programId.empty()||o.startMinute<0||o.startMinute>=1440||
           o.scheduledUnixMs<=0||!validDate(o.localDate)){
            a.warning="Cadastro incompleto ou data invalida";
            result.push_back(std::move(a));continue;
        }
        if(!o.explicitItemId.empty()){
            const auto id=ids.find(o.explicitItemId);
            if(id!=ids.end() && id->second.date==o.localDate &&
               id->second.blockType==BlockType::Musical){
                a.firstItemId=o.explicitItemId;
                a.kind=AnchorKind::Explicit;
            }else{
                a.warning="MARCO DO DIA AUSENTE: audio excluido, de outra data ou fora da GRADE musical";
            }
            result.push_back(std::move(a));continue;
        }
        if(!o.openingAudioPath.empty()){
            const auto identity=normalizeAudioPath(o.openingAudioPath);
            int candidates=0;
            for(const auto& b:timeline.blocks()){
                if(b.date!=o.localDate || b.type!=BlockType::Musical)continue;
                for(const auto& item:b.items){
                    if(item.path.empty() || item.id.empty() ||
                       normalizeAudioPath(item.path)!=identity)continue;
                    ++candidates;
                    if(candidates==1){
                        a.firstItemId=item.id;a.kind=AnchorKind::OpeningAudio;
                    }
                }
            }
            if(candidates>1){
                a.firstItemId.clear();a.kind=AnchorKind::Missing;
                a.warning="ABERTURA REPETIDA NESTE DIA: selecione a ocorrencia correta";
            }else if(candidates==0){
                a.warning="ABERTURA NAO ENCONTRADA NA GRADE DESTE DIA";
            }
            result.push_back(std::move(a));continue;
        }
        // Automatic resolution requires EXACT first musical block. Does not
        // silently guess from a commercial block or from an adjacent hour.
        int candidates=0;
        for(const auto& b:timeline.blocks()){
            if(b.date!=o.localDate||b.minuteOfDay!=o.startMinute||
               b.type!=BlockType::Musical||b.items.empty())continue;
            ++candidates;
            if(candidates==1){
                a.firstItemId=b.items.front().id;
                a.kind=AnchorKind::ExactMusicalBlock;
            }
        }
        if(candidates>1){
            a.firstItemId.clear();a.kind=AnchorKind::Missing;
            a.warning="MARCO AMBIGUO: mais de um bloco MUSICAL neste horario; escolha item especifico";
        }else if(a.firstItemId.empty()){
            a.warning="MARCO NAO DEFINIDO: selecione item de inicio ou crie bloco musical no horario exato";
        }
        result.push_back(std::move(a));
    }
    std::stable_sort(result.begin(),result.end(),[](const auto& a,const auto& b){
        return a.source.scheduledUnixMs<b.source.scheduledUnixMs;
    });
    return result;
}
Dashboard calculate(const Timeline& timeline,long_forecast::Input current,
                    const std::vector<ProgramOccurrence>& occurrences,
                    const long_forecast::Config& config){
    Dashboard d;
    const auto anchors=resolveAnchors(occurrences,timeline);
    // Non-mutating list of targets to be evaluated in ONE pass through playlist.
    current.targets.clear();
    std::unordered_map<std::string,std::size_t> targetIndex;
    for(std::size_t i=0;i<anchors.size();++i){
        if(anchors[i].firstItemId.empty())continue;
        const std::string synthetic=anchors[i].source.programId+"|"+
            anchors[i].source.localDate+"|"+std::to_string(anchors[i].source.startMinute);
        targetIndex.emplace(synthetic,i);
        current.targets.push_back({synthetic,anchors[i].firstItemId,anchors[i].source.scheduledUnixMs});
    }
    const auto result=long_forecast::calculate(current,config);
    d.horizonHours=result.effectiveHorizonHours;
    d.warning=result.warning;
    d.continuousToHorizon=result.loadedToHorizon;
    d.programs.reserve(anchors.size());
    std::unordered_map<std::string,long_forecast::Alignment> forecast;
    for(const auto& a:result.alignments)forecast[a.program]=a;
    for(const auto& a:anchors){
        ProgramRow row;
        row.source=a.source;
        row.anchor=a.kind;
        row.anchorItemId=a.firstItemId;
        row.warning=a.warning;
        if(a.firstItemId.empty()){
            row.state=PunctualityState::MissingMarker;
        }else{
            const std::string key=a.source.programId+"|"+a.source.localDate+"|"+
                std::to_string(a.source.startMinute);
            const auto found=forecast.find(key);
            if(found==forecast.end()){
                row.state=PunctualityState::OutOfHorizon;
                row.warning="Programa sem previsao na Playlist carregada";
            }else{
                row.predictedUnixMs=found->second.predictedUnixMs;
                row.deviationMs=found->second.deviationMs;
                row.confidence=found->second.confidence;
                row.state=fromForecast(found->second,a.source.toleranceMinutes);
                if(!found->second.warning.empty())row.warning=found->second.warning;
            }
        }
        d.programs.push_back(std::move(row));
    }
    // Um programa atrasado continua sendo o proximo SE seu marco ainda
    // estiver na Playlist futura e a previsao de chegada nao tiver passado.
    // Quando o programa ja comecou, seu marco nao esta mais entre os futuros.
    // MARCO que ja passou pelo cursor nunca e proximo, mesmo se seu horario
    // nominal ainda estiver no futuro. Sem marco, exibir agenda futura.
    for(std::size_t i=0;i<d.programs.size();++i){
        const auto& row=d.programs[i];
        const bool pendingMarker=row.predictedUnixMs &&
            *row.predictedUnixMs>=current.nowUnixMs;
        const bool unknownFuture=row.state==PunctualityState::MissingMarker &&
            row.source.scheduledUnixMs>=current.nowUnixMs;
        if(pendingMarker||unknownFuture){d.nextProgram=i;break;}
    }
    return d;
}
std::string stateLabel(PunctualityState s){
    switch(s){
        case PunctualityState::OnTime:return "NO HORARIO";
        case PunctualityState::Ahead:return "ADIANTADO";
        case PunctualityState::Late:return "ATRASADO";
        case PunctualityState::Approximate:return "ESTIMADO";
        case PunctualityState::Conditional:return "CONDICIONAL";
        case PunctualityState::MissingMarker:return "MARCO AUSENTE";
        case PunctualityState::OutOfHorizon:return "SEM PREVISAO";
    }
    return "SEM PREVISAO";
}
} // namespace catarina::punctuality
