#include "file_volume.hpp"
#include "dry_overlap_levels.hpp"
#include <cmath>
#include <iostream>
int main(){
 using catarina::filevolume::output;
 auto eq=[](double a,double b){return std::abs(a-b)<1e-10;};
 for(int i=0;i<=100;++i)for(int j=0;j<=100;++j){double m=i/100.,f=j/100.;if(!eq(output(m,100,f),catarina::mix::deckOutputVolume(m,f)))return 1;}
 if(!eq(output(.85,80),.68)||!eq(output(.85,120),1)||!eq(output(.5,150),.75)||!eq(output(0,200),0)||!eq(output(.85,0),0)||!eq(output(.85,200,.3),.3)||!eq(output(1,300),1)||!eq(output(.5,-10),0))return 2;
 std::cout<<"Volume individual: padrao, margem, mute e fade preservados\n";
}
