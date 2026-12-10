#include "refrain_range.hpp"
#include <cassert>
int main(){
 using catarina::resolveRefrainRange;
 auto r=resolveRefrainRange(10000,-1,120000);assert(r&&r->startMs==10000&&r->endMs==25000);
 r=resolveRefrainRange(10000,35000,120000);assert(r&&r->endMs==35000);
 r=resolveRefrainRange(115000,-1,120000);assert(r&&r->endMs==120000);
 r=resolveRefrainRange(10000,-1,120000,30);assert(r&&r->endMs==40000);
 r=resolveRefrainRange(10000,130000,120000);assert(r&&r->endMs==120000);
 assert(!resolveRefrainRange(-1,-1,120000));assert(!resolveRefrainRange(120000,-1,120000));
 assert(!resolveRefrainRange(10000,10000,120000));assert(!resolveRefrainRange(10000,9000,120000));
 assert(!resolveRefrainRange(10000,-1,0));
}
