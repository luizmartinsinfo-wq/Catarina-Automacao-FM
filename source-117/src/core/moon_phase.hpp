#pragma once
// Fase lunar calculada localmente (sem API e sem depender de rede).
// Precisao pratica para apresentacao da fase e iluminacao aproximada.
namespace catarina::astro {
struct MoonPhase {
    // 0 = nova, 0.25 = quarto crescente, 0.5 = cheia,
    // 0.75 = quarto minguante (sempre no intervalo [0,1)).
    double cycle = 0.0;
    double illumination = 0.0; // 0 a 1
};
// Dia juliano UTC; JD Unix epoch = 2440587.5
MoonPhase moonPhaseFromJulianDay(double julianDay);
}
