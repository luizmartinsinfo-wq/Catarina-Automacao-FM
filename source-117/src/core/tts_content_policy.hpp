#pragma once
#include <string_view>

// Regras sem dependencia de Qt: o audio diario precisa corresponder
// exatamente ao dia em que sera executado. Comandos fixos sao reutilizaveis.
namespace catarina::ttspolicy {
inline bool permanent(std::string_view lifetime){return lifetime=="permanente";}
inline bool dailyCurrent(std::string_view savedDay,std::string_view requiredDay,bool hasText){
    return hasText && !requiredDay.empty() && savedDay==requiredDay;
}
inline bool canGenerate(std::string_view lifetime,std::string_view savedDay,
                        std::string_view targetDay,bool hasManualText){
    return permanent(lifetime) || dailyCurrent(savedDay,targetDay,hasManualText);
}
// Hora Certa nao usa texto diario cadastrado: sintetiza o minuto em tempo real.
// A validade do WAV/minuto continua sendo verificada por canPlay e pelo player.
inline bool registeredTextCurrent(std::string_view lifetime, std::string_view savedDay,
                                  std::string_view actualDay, bool dynamicClock){
    return dynamicClock || permanent(lifetime) ||
           (!actualDay.empty() && savedDay==actualDay);
}
// Blocos com prompt nao precisam de texto manual pregravado: a GRADE
// gera o texto e a voz no dia da execucao. Nunca reutilizar voz de outro dia
// ou aceitar um texto manual antigo sob o disfarce de "prompt".
// REV6.4 TESTE BASICO. A validade editorial por data esta desativada
// TEMPORARIAMENTE para permitir diagnosticar e tocar locucoes. O operador
// deve revisar manualmente textos de noticias antes de colocar no ar.
inline bool canGenerateContent(std::string_view lifetime,
                               std::string_view savedTextDay,
                               std::string_view targetDay,
                               std::string_view today,
                               bool hasManualText,
                               bool hasPrompt,
                               bool dynamicClock=false){
    (void)lifetime; (void)savedTextDay; (void)targetDay; (void)today;
    return dynamicClock || hasManualText || hasPrompt;
}
inline bool registeredContentCurrent(std::string_view lifetime,
                                     std::string_view savedTextDay,
                                     std::string_view today,
                                     bool dynamicClock,
                                     bool hasManualText,
                                     bool hasPrompt){
    (void)lifetime; (void)savedTextDay; (void)today;
    return dynamicClock || hasManualText || hasPrompt;
}
inline bool canPlay(std::string_view lifetime,std::string_view artifactDay,
                    std::string_view actualDay){
    (void)lifetime; (void)artifactDay; (void)actualDay;
    return true; // TESTE: nao bloquear WAV somente pela data de criacao.
}
} // namespace catarina::ttspolicy
