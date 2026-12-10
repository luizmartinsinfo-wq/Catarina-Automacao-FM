#include "audio_catalog.hpp"
using namespace catarina::catalog;
int main(){
    Record r;r.validFrom="2026-12-07T08:30";r.validUntil="2026-12-21T12:00";
    if(!Catalog::validRange(r.validFrom,r.validUntil)||Catalog::validBoundary("2026-12-21T24:00")||Catalog::validBoundary("2026-12-21T12:60"))return 1;
    if(Catalog::inValidity(r,"2026-12-07",509)||!Catalog::inValidity(r,"2026-12-07",510))return 2;
    if(!Catalog::inValidity(r,"2026-12-21",719)||Catalog::inValidity(r,"2026-12-21",720))return 3;
    r.validUntil="2026-12-21";if(!Catalog::inValidity(r,"2026-12-21",1439)||Catalog::inValidity(r,"2026-12-22",0))return 4;
    if(Catalog::validRange("2026-12-21T12:00","2026-12-21T12:00")||!Catalog::validRange("2026-12-21T12:00","2026-12-21"))return 5;
    return 0;
}
