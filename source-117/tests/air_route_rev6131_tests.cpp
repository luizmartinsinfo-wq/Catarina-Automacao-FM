#include "air_route_policy.hpp"
#include <cstdlib>
#include <iostream>
using namespace catarina::air_route;
void check(bool pass,const char* reason){if(!pass){std::cerr<<reason<<'\n';std::exit(1);}}
int main(){
    check(select(true,false,true,false)==Selection::Block,"busy: block manual change");
    check(select(true,true,true,false)==Selection::Keep,"same device: no backend call");
    check(select(false,false,true,false)==Selection::Apply,"stopped: allow explicit change");
    check(select(false,true,true,true)==Selection::Apply,"explicit reconnection confirmation");
    check(select(true,true,true,true)==Selection::Block,"never change on busy reconnection");
    check(select(false,false,false,false)==Selection::Unavailable,"missing device rejected");
    check(refresh(false,false,false)==Refresh::Initial,"initial enumeration");
    check(refresh(true,true,false)==Refresh::Keep,"unrelated hotplug keeps AR");
    check(refresh(true,false,false)==Refresh::Missing,"physical loss detected");
    check(refresh(true,true,true)==Refresh::AwaitConfirmation,"replug does not restart");
    check(refresh(true,false,true)==Refresh::AwaitConfirmation,"repeated loss notification no repeated stop");
    check(refresh(false,true,true)==Refresh::AwaitConfirmation,"initial no device requires confirmation");
    std::cout<<"12 cenarios de politica de saida AR aprovados.\n";
}
