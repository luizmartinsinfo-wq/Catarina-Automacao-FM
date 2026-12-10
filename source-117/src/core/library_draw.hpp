#pragma once

#include <cstddef>
#include <string>
#include <unordered_set>
#include <vector>

namespace catarina::library {
// Sorteio pontual da BIBLIOTECA: prioridades, SEM alterar o sorteio global
// do Catarina Maker. Caminhos recebidos em UTF-8 ja normalizados em minusculas.
// Nao executa RNG internamente: a escolha final e realizada na interface.
inline std::vector<std::size_t> eligible(
    const std::vector<std::string>& files,
    const std::vector<std::string>& recent,
    const std::vector<std::string>& scheduled) {
    const std::unordered_set<std::string> recentSet(recent.begin(),recent.end());
    const std::unordered_set<std::string> scheduledSet(scheduled.begin(),scheduled.end());
    std::vector<std::size_t> result;
    for(const auto mode : {0,1,2,3}) {
        result.clear();
        const bool avoidScheduled=mode==0||mode==2;
        const bool avoidRecent=mode==0||mode==1;
        for(std::size_t i=0;i<files.size();++i) {
            if(avoidScheduled&&scheduledSet.contains(files[i]))continue;
            if(avoidRecent&&recentSet.contains(files[i]))continue;
            result.push_back(i);
        }
        if(!result.empty())return result;
    }
    return result;
}
}
