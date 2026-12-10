#pragma once
#include <string>
#include <array>
namespace HoraCerta {
inline std::string numero(int n) {
  static const char* unidades[] = {"zero", "um", "dois", "três", "quatro", "cinco", "seis", "sete", "oito", "nove"};
  static const char* teens[] = {"dez", "onze", "doze", "treze", "quatorze", "quinze", "dezesseis", "dezessete", "dezoito", "dezenove"};
  static const char* dezenas[] = {"", "", "vinte", "trinta", "quarenta", "cinquenta"};
  if(n < 0 || n > 59) return "";
  if(n < 10) return unidades[n];
  if(n < 20) return teens[n-10];
  return (n%10 == 0) ? std::string(dezenas[n/10]) : std::string(dezenas[n/10]) + " e " + unidades[n%10];
}
inline std::string periodo(int h) {
    if(h < 5) return "madrugada";
    if(h < 12) return "manhã";
    if(h < 18) return "tarde";
    return "noite";
}
inline std::string saudacao(int h) {
    if(h < 5) return "Boa noite";
    if(h < 12) return "Bom dia";
    if(h < 18) return "Boa tarde";
    return "Boa noite";
}
inline std::string horario(int h, int m, bool informal=false) {
    if(h<0 || h>23 || m<0 || m>59) return "";
    if(h==0 && m==0) return "meia-noite";
    if(h==12 && m==0) return "meio-dia";
    if(h==0) return "meia-noite e " + numero(m) + (m==1 ? " minuto" : " minutos");
    if(h==12) return "meio-dia e " + numero(m) + (m==1 ? " minuto" : " minutos");
    int hora=informal ? ((h-1)%12)+1 : h;
    std::string valor=(hora==1 ? "uma" : numero(hora));
    std::string frase=valor + (hora==1 ? " hora" : " horas");
    if(m) frase += (m==30 && informal ? " e meia" : " e " + numero(m) + (m==1 ? " minuto" : " minutos"));
    if(informal) frase += " da " + periodo(h);
    return frase;
}
inline std::string frase(int h,int m,int indice) {
    if(h<0 || h>23 || m<0 || m>59) return "Horário inválido.";
    const std::string hora=horario(h,m,(indice%3)==1);
    const std::string inicio=saudacao(h);
    const std::string verbo=(h==0||h==12||(h==1)||((indice%3)==1 && h==13)) ? "é" : "são";
    // As construcoes abaixo evitam verbo numerico quando usam meia-noite ou meio-dia.
    switch((indice%7+7)%7) {
      case 0: return inicio+"! Aqui na Catarina FM, a rádio da nossa terra, agora "+verbo+" "+hora+".";
      case 1: return "Catarina FM, a rádio da nossa terra! O relógio marca "+hora+". "+inicio+"!";
      case 2: return "Seguimos juntos na Catarina FM! Hora certa: "+hora+".";
      case 3: return inicio+"! Passando para lembrar: agora "+verbo+" "+hora+" na Catarina FM.";
      case 4: return "É hora de conferir o relógio! Aqui na rádio da nossa terra: "+hora+".";
      case 5: return "Catarina FM, sempre com você! Agora "+verbo+" "+hora+".";
      default: return "Na Catarina FM, informação e companhia. Hora certa: "+hora+". "+inicio+"!";
    }
}
} // namespace HoraCerta
