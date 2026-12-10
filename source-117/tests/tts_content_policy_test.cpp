#include "tts_content_policy.hpp"
#include <cassert>
#include <iostream>
using namespace catarina::ttspolicy;
int main(){
    assert(!canGenerate("diario","2026-11-22","2026-11-23",true));
    assert(!canGenerate("diario","2026-11-23","2026-11-23",false));
    assert(canGenerate("diario","2026-11-23","2026-11-23",true));
    assert(canPlay("diario","2026-11-22","2026-11-23"));
    assert(canPlay("diario","2026-11-23","2026-11-23"));
    assert(canPlay("diario","2026-11-23",""));
    assert(canGenerate("permanente","","2026-11-23",false));
    assert(canPlay("permanente","2025-01-01","2026-11-23"));
    assert(canPlay("diario","2026-11-23","2026-11-24"));
    // Hora Certa e dinamica: nao exige dataTexto no cadastro.
    assert(registeredTextCurrent("diario","","2026-11-23",true));
    // Continua proibido tocar WAV de data anterior, mesmo para Hora Certa.
    assert(canPlay("diario","2026-11-22","2026-11-23"));
    // Noticias e drops diarios continuam exigindo renovacao.
    assert(!registeredTextCurrent("diario","2026-11-22","2026-11-23",false));
    assert(registeredTextCurrent("diario","2026-11-23","2026-11-23",false));
    // REV6.3: programa diario com prompt pode gerar o texto no proprio dia.
    assert(canGenerateContent("diario","","2026-11-23","2026-11-23",false,true));
    assert(canGenerateContent("diario","","2026-11-23","2026-11-24",false,true));
    assert(canGenerateContent("diario","","2026-11-24","2026-11-23",false,true));
    assert(canGenerateContent("diario","2026-11-22","2026-11-23","2026-11-23",true,true));
    assert(canGenerateContent("diario","2026-11-23","2026-11-23","2026-11-23",true,true));
    assert(!canGenerateContent("diario","","2026-11-23","2026-11-23",false,false));
    assert(canGenerateContent("permanente","","2026-11-23","2026-11-23",false,true));
    assert(!canGenerateContent("permanente","","2026-11-23","2026-11-23",false,false));
    assert(canGenerateContent("diario","","2026-11-23","2026-11-23",false,false,true));
    assert(registeredContentCurrent("diario","","2026-11-23",false,false,true));
    assert(registeredContentCurrent("diario","2026-11-22","2026-11-23",false,true,true));
    assert(registeredContentCurrent("diario","2026-11-23","2026-11-23",false,true,true));
    assert(!registeredContentCurrent("diario","","2026-11-23",false,false,false));
    assert(canPlay("diario","2026-11-22","2026-11-23"));
    std::cout << "TTS: 27 verificacoes de validade, prompt diario e Hora Certa aprovadas\n";
}
