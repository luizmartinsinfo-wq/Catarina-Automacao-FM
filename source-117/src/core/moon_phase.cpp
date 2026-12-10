#include "moon_phase.hpp"
#include <cmath>
#include <algorithm>

namespace catarina::astro {
namespace {
constexpr double pi=3.14159265358979323846;
double sinDeg(double degrees){return std::sin(degrees*pi/180.0);}
double normalize(double degrees){
    double result=std::fmod(degrees,360.0);
    return result<0?result+360.0:result;
}
}
MoonPhase moonPhaseFromJulianDay(double julianDay){
    if(!std::isfinite(julianDay) || julianDay<2000000 || julianDay>3000000)return {};
    const double t=(julianDay-2451545.0)/36525.0;
    const double m=357.52911+35999.05029*t-0.0001537*t*t;
    const double l0=280.46646+36000.76983*t+0.0003032*t*t;
    const double sun=l0+(1.914602-0.004817*t-0.000014*t*t)*sinDeg(m)
        +(0.019993-0.000101*t)*sinDeg(2*m)+0.000289*sinDeg(3*m);
    const double mm=134.9633964+477198.8675055*t;
    const double d=297.8501921+445267.1114034*t;
    const double f=93.2720950+483202.0175233*t;
    const double moon=218.3164477+481267.88123421*t
        +6.289*sinDeg(mm)+1.274*sinDeg(2*d-mm)+0.658*sinDeg(2*d)
        +0.214*sinDeg(2*mm)-0.186*sinDeg(m)-0.114*sinDeg(2*f);
    const double phase=normalize(moon-sun)/360.0;
    return {phase,std::clamp((1-std::cos(2*pi*phase))/2,0.0,1.0)};
}
}
