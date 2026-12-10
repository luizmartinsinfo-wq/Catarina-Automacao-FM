#include "button_navigation.hpp"
#include <cassert>
#include <iostream>

int main(){
    using catarina::buttons::afterPlayback;
    assert(afterPlayback(0,2,6,"down")==2);
    assert(afterPlayback(0,2,6,"right")==1);
    assert(afterPlayback(1,2,6,"left")==0);
    assert(afterPlayback(2,2,6,"up")==0);
    assert(afterPlayback(5,2,6,"right")==-1);
    assert(afterPlayback(4,2,5,"down")==-1);
    assert(afterPlayback(4,2,5,"right")==-1);
    assert(afterPlayback(0,1,5,"right")==-1);
    assert(afterPlayback(2,1,5,"up")==1);
    assert(afterPlayback(2,1,5,"down")==3);
    assert(afterPlayback(1,2,4,"loop")==1);
    assert(afterPlayback(1,2,4,"grade")==-1);
    assert(afterPlayback(1,2,4,"stop")==-1);
    assert(afterPlayback(0,2,4,"left")==-1);
    assert(afterPlayback(0,2,4,"up")==-1);
    assert(afterPlayback(0,3,4,"down")==-1);
    assert(afterPlayback(6,2,4,"loop")==-1);
    std::cout<<"R21Q: 17 cenarios de navegacao de botoneira OK\n";
}
