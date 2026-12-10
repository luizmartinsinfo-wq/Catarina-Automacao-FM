#include "centralizar.hpp"

#include <cstdlib>
#include <iostream>
#include <vector>

using catarina::CentralizarRow;
using catarina::centralizarScrollTop;

void check(bool ok, const char* what) {
    if (!ok) { std::cerr << "ERRO CENTRALIZAR: " << what << '\n'; std::exit(1); }
}
int main() {
    // 18 itens, altura de 28; 3 antes em uma viewport capaz de mostrá-los.
    std::vector<CentralizarRow> list(18, {true, 28});
    check(centralizarScrollTop(list, 10, 600) == 7 * 28,
          "3 historicos visiveis, futuro priorizado");
    check(centralizarScrollTop(list, 0, 600) == 0, "primeiro item");
    check(centralizarScrollTop(list, 2, 600) == 0, "historico insuficiente");
    check(centralizarScrollTop(list, 10, 200) == 10*28-80,
          "janela curta limita historico a 40 por cento");
    check(centralizarScrollTop(list, 10, 600, 0) == 10*28,
          "zero itens de historico");
    check(centralizarScrollTop(list, -1, 600) == -1, "sem audio atual");
    check(centralizarScrollTop(list, 55, 600) == -1, "linha invalida");
    check(centralizarScrollTop(list, 1, 0) == -1, "janela sem tamanho");

    std::vector<CentralizarRow> withHeaders;
    for(int i=0; i<18; ++i) {
        if (i%3==0) withHeaders.push_back({false, 36});
        withHeaders.push_back({true, 28});
    }
    const int onAirRow=14; // 11o item (10) com 4 cabecalhos anteriores
    const int start=centralizarScrollTop(withHeaders,onAirRow,650);
    check(start == 304, "cabecalhos incluidos no historico");
    check(centralizarScrollTop(withHeaders,0,650) == -1,
          "cabecalho nao pode ser item em execucao");

    check(centralizarScrollTop(list, 10, 600, 6) == 4*28,
          "consulta explicita com seis historicos continua disponivel");
    // Planejamento puro: pode ser repetido apos atualizar a tabela sem alterar estado.
    check(centralizarScrollTop(withHeaders,onAirRow,650) == start,
          "centralizacao idempotente sem reordenacao");
    std::cout << "CENTRALIZAR V0.9.6: 12 verificacoes OK\n";
}
