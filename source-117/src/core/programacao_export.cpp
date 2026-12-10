#include "programacao_export.hpp"
#include "streaming_item.hpp"
#include <algorithm>
#include <cctype>
#include <iomanip>
#include <set>
#include <sstream>

namespace catarina {
namespace {
std::string clean(const std::string& text) {
    std::string output;
    output.reserve(text.size());
    for(const unsigned char c : text) {
        output.push_back(c=='\n' || c=='\r' || c=='\t' ? ' ' : static_cast<char>(c));
    }
    return output;
}
const char* itemTypeName(ItemType t) {
    switch(t) {
        case ItemType::Music: return "MUSICA";
        case ItemType::Commercial: return "COMERCIAL";
        case ItemType::Vinheta: return "VINHETA";
        case ItemType::Track: return "TRILHA LOOP";
        case ItemType::Tts: return "TTS";
        case ItemType::Txt: return "LEITURA/TXT";
        case ItemType::Pause: return "PAUSA";
        default: return "OUTRO";
    }
}
std::string duration(int seconds) {
    if(seconds <= 0) return "DESCONHECIDA";
    std::ostringstream out;
    out << std::setfill('0') << std::setw(2) << (seconds / 60) << ':'
        << std::setw(2) << (seconds % 60);
    return out.str();
}
std::string blockClock(int minute) {
    std::ostringstream out;
    out << std::setfill('0') << std::setw(2) << (minute / 60) << ':'
        << std::setw(2) << (minute % 60);
    return out.str();
}
}
// Um unico registro por horario. Identidade humana para musicas/vinhetas;
// comandos operacionais sao a excecao (PAUSA, HORA_CERTA, LEITURA/TXT).
std::string dailyEditableGradeTxt(const std::vector<Block>& blocks,
                                  const std::string& day) {
    std::ostringstream out;
    bool any=false;
    for(const auto& block:blocks){
        if(block.date!=day || block.type!=BlockType::Musical)continue;
        any=true;
        out << (block.hardStart?(block.flexibleStart?"~":"!"):"") << blockClock(block.minuteOfDay);
        if(block.label.starts_with("GRADE / ")){
            const auto name=clean(block.label.substr(8));
            int depth=0;bool balanced=true;
            for(char c:name){if(c=='(')++depth;else if(c==')' && --depth<0)balanced=false;}
            if(!balanced || depth!=0)return {};
            if(!name.empty())out << " (" << name << ")";
        }
        bool first=true;
        for(const auto& item:block.items){
            std::string name;
            if(streaming::isItem(item)){name=streaming::token(item);if(name.empty())return {};}
            else if(item.type==ItemType::Pause || item.code=="PAUSA") name="PAUSA";
            else if(item.type==ItemType::Txt){
                // Caminho literal da leitura (nao o codigo opaco do acervo).
                if(item.path.empty() || item.path.find(']')!=std::string::npos ||
                   item.path.find('\n')!=std::string::npos || item.path.find('\r')!=std::string::npos)
                    return {};
                name="[TXT:"+item.path+"]";
            }else if(item.code=="HORA_CERTA" || item.code.starts_with("HC_") ||
                    (item.path.empty() && item.title.starts_with("HORA CERTA"))){
                // HORA CERTA continua sendo comando dinamico pelo relogio ao vivo.
                name=item.code;
            }else{
                if(item.path.empty() && item.title.starts_with("AUDIO AUSENTE") && !item.code.empty()){
                    // Conservar o identificador original de um item ausente,
                    // sem inventar nome de arquivo ou escolher outra faixa.
                    name=item.code;
                    if(first){out << " ";first=false;} else out << ", ";
                    out << name;
                    continue;
                }
                if(item.title.empty())return {};
                name=clean(item.title);
                // Arquivos do acervo sao exibidos sem extensao, mas com o nome
                // EXATO do titulo do arquivo (nao o codigo M/V/C associado).
                const auto dot=name.find_last_of('.');
                if(dot!=std::string::npos){
                    std::string ext=name.substr(dot);
                    std::transform(ext.begin(),ext.end(),ext.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});
                    if(ext==".mp3"||ext==".wav"||ext==".flac"||ext==".ogg"||
                       ext==".m4a"||ext==".aac"||ext==".wma")name.resize(dot);
                }
                if(name.empty())return {};
            }
            // Um titulo que inicia com parenteses precisa ser protegido
            // para nao ser interpretado como nome do bloco sem rotulo.
            const bool protectParenthesis=first && !name.empty() && name.front()=='(';
            if(first){out << " ";first=false;}
            else out << ", ";
            if(protectParenthesis && name.find(']')==std::string::npos && name.find('[')==std::string::npos){
                out << '[' << name << ']';continue;
            }
            // Aspas CSV para virgula, #, colchetes ou aspas literais.
            // Dobrar aspas internas para permitir uma leitura sem ambiguidades.
            if(name.find_first_of(",#\"[]")!=std::string::npos){
                out << '"';
                for(char c:name){if(c=='"')out << '"';out << c;}
                out << '"';
            } else out << name;
        }
        out << '\n';
    }
    return any?out.str():std::string{};
}

std::vector<std::string> loadedProgrammingDates(const std::vector<Block>& blocks) {
    std::set<std::string> dates;
    for(const auto& b : blocks) if(!b.date.empty()) dates.insert(b.date);
    return {dates.begin(),dates.end()};
}
std::string loadedProgrammingTxt(const std::vector<Block>& blocks,
                                 const std::string& day,
                                 const std::string& generatedAt) {
    std::ostringstream out;
    out << "CATARINA AUTOMACAO FM - PROGRAMACAO CARREGADA\n"
        << "DATA DA GRADE: " << day << "\n"
        << "SNAPSHOT GERADO: " << clean(generatedAt) << "\n"
        << "GRADE E MAPA NA ORDEM ATUAL DA PLAYLIST\n"
        << "AVISO: ESTE ARQUIVO NAO COMPROVA O QUE FOI EXECUTADO NO AR.\n"
        << "Os horarios dos blocos sao referencias programadas, nao horarios de execucao.\n"
        << "Duracoes informadas sao do item, sem descontar crossfades ou marcadores.\n\n";
    std::size_t nBlocks=0, nItems=0;
    for(const auto& b : blocks) {
        if(b.date != day) continue;
        ++nBlocks;
        out << "[" << blockClock(b.minuteOfDay) << "] "
            << (b.type==BlockType::Musical ? "GRADE / MUSICAL" : "MAPA / COMERCIAL")
            << (b.hardStart ? (b.flexibleStart?" [FIXO FLEXIVEL]":" [FIXO] [RIGIDO]") : "") << " | " << clean(b.label)
            << " | BLOCO=" << clean(b.id) << '\n';
        if(b.items.empty()) out << "    (BLOCO VAZIO / SEM ITENS)\n";
        for(std::size_t i=0; i<b.items.size(); ++i) {
            const auto& item=b.items[i];
            ++nItems;
            out << "    " << std::setfill('0') << std::setw(3) << (i+1)
                << " [" << itemTypeName(item.type) << "] " << clean(item.title)
                << " | COD=" << clean(item.code)
                << " | TEMPO=" << duration(item.durationSeconds)
                << " | UID=" << clean(item.id) << '\n';
            if(!item.path.empty()) out << "        ARQUIVO=" << clean(item.path) << '\n';
        }
        out << '\n';
    }
    out << "TOTAL: " << nBlocks << " BLOCOS / " << nItems << " ITENS\n";
    return out.str();
}
}
