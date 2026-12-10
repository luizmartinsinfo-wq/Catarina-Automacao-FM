#include "moon_phase.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
using catarina::astro::moonPhaseFromJulianDay;
int main(){
    // 21/11/2026 20h UTC: Lua gibosa crescente, aproximadamente 89% iluminada.
    // Confirmado contra calendarios astronomicos. Proximo plenilunio: 24/11/2026.
    const auto waxing=moonPhaseFromJulianDay(2461366.333333333);
    assert(waxing.cycle>0.35 && waxing.cycle<0.47);
    assert(waxing.illumination>0.80 && waxing.illumination<0.99);
    // Novilunio de 09/11/2026 ~07h UTC.
    const auto newMoon=moonPhaseFromJulianDay(2461353.79);
    assert(newMoon.illumination<0.07);
    // Plenilunio de 24/11/2026 ~14h UTC.
    const auto full=moonPhaseFromJulianDay(2461369.08);
    assert(full.illumination>0.96);
    const auto invalid=moonPhaseFromJulianDay(NAN);
    assert(invalid.cycle==0.0 && invalid.illumination==0.0);
    std::cout<<"Moon phase offline OK\n";
}
