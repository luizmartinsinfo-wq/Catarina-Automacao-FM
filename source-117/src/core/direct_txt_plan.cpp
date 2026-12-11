#include "direct_txt_plan.hpp"
#include "legacy_txt_plan.hpp"

#include <filesystem>
#include <string>

namespace catarina::direct {
namespace fs=std::filesystem;
namespace {
void fail(Result& out, const std::string& message) { out.prepared.errors.push_back(message); }

bool requireFile(Result& out, const fs::path& path, const std::string& description) {
    std::error_code ec;
    if(path.empty() || !fs::is_regular_file(path,ec) || ec) {
        fail(out,description+": arquivo de cadastro nao encontrado. Nenhuma grade foi alterada.");
        return false;
    }
    return true;
}
}

Result prepare(const Request& request) {
    Result out;
    if(request.days<1 || request.days>7) fail(out,"Periodo invalido: selecione 1, 2 ou 7 dias.");
    if(request.fromDate.empty()) fail(out,"Data de inicio nao informada.");
    if(request.gradeFolder.empty() || request.mapaFolder.empty()) {
        fail(out,"Configure as duas fontes GRADE e MAPA antes de montar a playlist.");
    }
    if(!out.prepared.errors.empty()) return out;

    // Um cadastro ausente nao deve ser interpretado como cadastro vazio valido.
    if(!requireFile(out,request.catalogFile,"Acervo") ||
       !requireFile(out,request.foldersFile,"Pastas cadastradas")) return out;

    catalog::Catalog catalog;
    catalog::FolderRegistry folders;
    std::string error;
    if(!catalog.load(request.catalogFile,error)) fail(out,"Acervo invalido: "+error);
    if(!folders.load(request.foldersFile,error)) fail(out,"Pastas cadastradas invalidas: "+error);
    if(!out.prepared.errors.empty()) return out;
    if(folders.folders().empty() || catalog.records().empty()) {
        fail(out,"Cadastre e atualize individualmente as pastas do acervo antes de carregar GRADE/MAPA.");
        return out;
    }
    if(!out.selections.load(request.selectionsFile,error)) {
        fail(out,"Sorteios fixos invalidos: "+error);
        return out;
    }
    const auto txt = txt::readWindow(request.gradeFolder,request.mapaFolder,
                                     request.fromDate,request.days);
    bool hasGrade=false, hasMapa=false;
    for(const auto& block:txt.blocks){
        out.sourceFiles.emplace(block.id,block.sourceFile);
        if(block.source=="GRADE")hasGrade=true;
        if(block.source=="MAPA")hasMapa=true;
    }
    // Nao interpretar a ausencia de arquivos ou blocos de uma fonte
    // como autorizacao para eliminar musica ou comerciais da emissora.
    if((!hasGrade && !hasMapa) || ((!hasGrade || !hasMapa) && !request.allowPartialForSync)) {
        if(!hasGrade) fail(out,"Nenhum bloco de GRADE na janela solicitada. Carga bloqueada.");
        if(!hasMapa) fail(out,"Nenhum bloco de MAPA na janela solicitada. Carga bloqueada.");
        return out;
    }
    out.prepared=staging::prepare(txt,catalog,out.selections,&folders,request.allowPartialForSync,request.ttsAudioFolder,request.smartDraw);
    if(out.prepared.ready() && !request.allowPartialForSync &&
       out.prepared.itemCount==out.prepared.missingCount) {
        fail(out,"Nenhum item disponivel para reproducao. Confira o Acervo; os TXT foram preservados.");
    }
    return out;
}
} // namespace catarina::direct
