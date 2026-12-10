#include "air_seek_policy.hpp"
#include <cstdlib>
#include <iostream>
using catarina::mix::safeAirSeek;
static void check(bool b){if(!b){std::cerr<<"seek protection failure\n";std::exit(1);}}
int main(){
 check(safeAirSeek(20000,180000,170000,500,true,false)==90000);
 check(safeAirSeek(90000,180000,170000,0,true,false)==0);
 check(safeAirSeek(20000,180000,170000,1000,true,false)==169000);
 check(!safeAirSeek(169500,180000,170000,500,true,false));
 check(!safeAirSeek(20000,180000,170000,500,false,false));
 check(!safeAirSeek(20000,180000,170000,500,true,true));
 check(!safeAirSeek(20,1000,1000,500,true,false));
 check(!safeAirSeek(20,180000,170000,1001,true,false));
 std::cout<<"8 seek policy checks passed\n";
}
