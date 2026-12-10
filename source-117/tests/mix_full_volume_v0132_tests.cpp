#include "mix_engine.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>

using namespace catarina::mix;
#define CHECK(x) do {if(!(x)){std::fprintf(stderr,"FALHOU linha %d: %s\n",__LINE__,#x);std::exit(1);}}while(false)

static bool near(double a,double b) {return std::fabs(a-b)<0.00000001;}

int main() {
    Globals defaults;
    const Profile explicitLegacyFade{Style::Crossfade,2000,0,2000,2000};
    // Mesmo que o usuario tenha salvo 18 dB de reducao e fades na vinheta,
    // a previa V0.13.2 em modo 100% ignora a atenuacao SEM alterar o perfil.
    Profile bridge{Style::Bridge,10000,18,2000,2000};
    const auto preview=planLivePreview(120000,140000,16000,
        explicitLegacyFade,explicitLegacyFade,bridge);
    CHECK(preview.has_value());
    CHECK(preview->bridge);
    CHECK(preview->duckDb==18); // Configuracao original permanece preservada.
    CHECK(preview->startV==112000);
    CHECK(preview->startB==118000);
    CHECK(preview->end==258000);
    const auto full=PreviewGainMode::FullVolumeBridge;
    const auto standard=PreviewGainMode::Standard;

    auto before=gainsAt(*preview,-1,full);
    CHECK(near(before.a,0)&&near(before.b,0)&&near(before.v,0));
    auto alone=gainsAt(*preview,50000,full);
    CHECK(near(alone.a,1)&&near(alone.b,0)&&near(alone.v,0));
    auto startV=gainsAt(*preview,preview->startV,full);
    CHECK(near(startV.a,1)&&near(startV.b,0)&&near(startV.v,1));
    auto triple=gainsAt(*preview,119000,full);
    CHECK(near(triple.a,1)&&near(triple.b,1)&&near(triple.v,1));
    CHECK(near(triple.a+triple.b+triple.v,3)); // SEM normalizacao da soma.
    const auto oldTriple=gainsAt(*preview,119000,standard);
    CHECK(oldTriple.a+oldTriple.b+oldTriple.v<=1.00001);
    CHECK(oldTriple.a<1&&oldTriple.b<1&&oldTriple.v<1);
    auto afterA=gainsAt(*preview,120000,full);
    CHECK(near(afterA.a,0)&&near(afterA.b,1)&&near(afterA.v,1));
    auto afterV=gainsAt(*preview,128000,full);
    CHECK(near(afterV.a,0)&&near(afterV.b,1)&&near(afterV.v,0));
    auto end=gainsAt(*preview,258000,full);
    CHECK(near(end.a,0)&&near(end.b,0)&&near(end.v,0));

    // Apenas dois decks: a forma original do crossfade foi preservada.
    const auto two=planLivePreview(10000,12000,0,
        explicitLegacyFade,explicitLegacyFade,defaults.vinheta);
    CHECK(two.has_value()&&!two->bridge);
    CHECK(two->startB==8000);
    auto stdTwo=gainsAt(*two,9000,standard);
    auto newTwo=gainsAt(*two,9000,full);
    CHECK(near(stdTwo.a,newTwo.a));CHECK(near(stdTwo.b,newTwo.b));
    CHECK(near(stdTwo.v,newTwo.v));
    CHECK(near(stdTwo.a+stdTwo.b+stdTwo.v,1));

    // Nenhum marcador, duracao ou id da playlist e alterado por esse modo.
    CHECK(preview->durationA==120000);
    CHECK(preview->durationV==16000);
    CHECK(preview->durationB==140000);
    std::puts("MixPonteVolume100V0132: 3 decks 100%, sem duck/fade/normalizacao; dois decks preservados. OK");
}
