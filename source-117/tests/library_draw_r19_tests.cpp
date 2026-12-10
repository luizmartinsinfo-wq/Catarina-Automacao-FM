#include "library_draw.hpp"
#include <cstddef>
#include <iostream>
#include <vector>
#include <string>

using catarina::library::eligible;
int main(){
    using List=std::vector<std::size_t>;
    const std::vector<std::string> files={"a.mp3","b.mp3","c.mp3"};
    const auto check=[](bool condition,const char* label){
        if(!condition)std::cerr<<"FALHOU: "<<label<<'\n';
        return condition;
    };
    bool okay=true;
    okay&=check(eligible(files,{}, {})==List{0,1,2},"toda pasta sem historico");
    okay&=check(eligible(files,{"a.mp3"},{"b.mp3"})==List{2},"evita execucao e fila");
    okay&=check(eligible(files,{"a.mp3"},files)==List({1,2}),"prioriza nao repeticao");
    okay&=check(eligible(files,files,{"c.mp3"})==List({0,1}),"restaura ciclo nao agendado");
    okay&=check(eligible(files,files,files)==List({0,1,2}),"pasta pequena permanece operavel");
    okay&=check(eligible({},files,files).empty(),"pasta vazia sem sorteio");
    if(okay)std::cout<<"R19 Biblioteca: 6 cenarios de sorteio aprovados\n";
    return okay?0:1;
}
