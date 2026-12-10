#include "parallel_day_check.hpp"
#include <array>
#include <atomic>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <vector>
using catarina::firstFailedDay;
static void check(bool ok,const char* msg){if(!ok){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
    for(std::size_t n: {0,1,7,8,18,366}){
        for(bool parallel:{false,true}){
            std::vector<unsigned> visits(n,0);
            check(firstFailedDay(n,[&](std::size_t i){++visits[i];return true;},parallel)==n,"all valid");
            for(auto v:visits)check(v==1,"every day checked once");
            for(std::size_t bad=0;bad<n;++bad)
                check(firstFailedDay(n,[&](std::size_t i){return i!=bad;},parallel)==bad,"every possible bad day rejected");
        }
    }
    for(int repeat=0;repeat<50;++repeat){
        check(firstFailedDay(18,[](std::size_t i){return i!=3&&i!=6;})==3,"first failure deterministic");
        check(firstFailedDay(18,[](std::size_t i){if(i==5)throw std::runtime_error("read failed");return true;})==5,"exception fails closed");
    }
    std::cout<<"Parallel day validation: full coverage, sequential path, first error, exceptions verified\n";
}
