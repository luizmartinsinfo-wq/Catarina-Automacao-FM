#include "tts_identity.hpp"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <iostream>
int main(){
 using namespace catarina::ttsbridge;
 assert(validCode("TTS_AC_01"));
 assert(!validCode("TTS_../test"));assert(!validCode("PAUSA"));
 assert(outputFile("/tmp/audio","grade#1") == outputFile("/tmp/audio","grade#1"));
 assert(outputFile("/tmp/audio","grade#1") != outputFile("/tmp/audio","grade#2"));
 assert(outputFile("/tmp/audio","grade#1").find(".wav")!=std::string::npos);
 std::cout << "PASSOU: codigos TTS e destinos estaveis por ocorrencia\n";
}
