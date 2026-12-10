#include "audio_catalog.hpp"
#include <iostream>
using namespace catarina::catalog;
int main(){
    Record r;r.validFrom="2026-12-01";r.validUntil="2026-12-21";
    if(!Catalog::validDate("")||!Catalog::validDate("2028-02-29")||Catalog::validDate("2026-02-29")||
       Catalog::validDate("2026-13-01")||Catalog::validDate("2026-12-32"))return 1;
    if(Catalog::inValidity(r,"2026-11-30")||!Catalog::inValidity(r,"2026-12-01")||
       !Catalog::inValidity(r,"2026-12-21")||Catalog::inValidity(r,"2026-12-22"))return 2;
    r.validFrom.clear();r.validUntil.clear();if(!Catalog::inValidity(r,""))return 3;
    std::cout<<"Validity dates OK\n";return 0;
}
