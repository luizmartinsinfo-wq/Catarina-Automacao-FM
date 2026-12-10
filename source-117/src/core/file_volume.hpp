#pragma once
#include <algorithm>
namespace catarina::filevolume {
constexpr int percent(int n) noexcept {return std::clamp(n,0,200);}
constexpr double output(double master,int trim,double envelope=1.0) noexcept {
    return std::clamp(std::clamp(master,0.0,1.0)*percent(trim)/100.0,0.0,1.0)*std::clamp(envelope,0.0,1.0);
}
}
