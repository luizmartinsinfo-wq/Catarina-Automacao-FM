#include "fixed_fade.hpp"
#include "fixed_schedule.hpp"
#include "file_volume.hpp"
#include <iostream>
#include <cmath>
using namespace catarina;
int checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"Falha linha "<<__LINE__<<": "<<#x<<'\n';return 1;}}while(0)
int main(){
 using namespace fixedfade;
 CHECK(gain({})==1.0);CHECK(gain(60000)==1.0);CHECK(gain(1801)==1.0);CHECK(gain(1800)==1.0);
 CHECK(gain(900)==0.5);CHECK(gain(450)==0.25);CHECK(gain(0)==0.0);CHECK(gain(-50)==0.0);
 CHECK(gain(0,false)==1.0);CHECK(gain(400,false)==1.0);
 double old=1;for(int ms=1800;ms>=0;ms-=40){const auto g=gain(ms);CHECK(g<=old&&g>=0);old=g;}
 CHECK(!flexibleDeadline(-60000,0));CHECK(flexibleDeadline(0,120)==120000);CHECK(flexibleDeadline(-118200,120)==1800);
 CHECK(flexibleDeadline(-119100,120)==900);CHECK(flexibleDeadline(-120000,120)==0);
 CHECK(!flexibleMustFire(119100,120,false));CHECK(flexibleMustFire(120000,120,false));CHECK(flexibleMustFire(200,120,true));
 CHECK(earliest(900,1800)==900);CHECK(earliest(1800,900)==900);CHECK(earliest({},900)==900);CHECK(earliest(900,{})==900);CHECK(!earliest({},{}));
 CHECK(gain(earliest(900,flexibleDeadline(-118200,120)))==0.5);
 CHECK(gain(earliest({},flexibleDeadline(-5000,0)))==1.0);
 CHECK(filevolume::output(.8,150,gain(900))==.5);CHECK(filevolume::output(.8,150,gain({}))==1.0);
 CHECK(std::abs(filevolume::output(.8,100,gain(900))-.4)<1e-10);
 CHECK(std::abs(filevolume::output(.8,100,gain({}))-.8)<1e-10);
 Block midnight;midnight.date="2026-12-06";midnight.minuteOfDay=0;
 CHECK(millisecondsUntilBlock(midnight,"2026-12-05",86399100)==900);
 CHECK(gain(millisecondsUntilBlock(midnight,"2026-12-05",86399100))==.5);
 CHECK(gain(millisecondsUntilBlock(midnight,"2026-12-06",0))==0.0);
 std::cout<<"FIXO FADE REV6.14.9F: "<<checks<<" verificacoes OK\n";
}
