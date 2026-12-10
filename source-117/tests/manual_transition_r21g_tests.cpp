#include "manual_transition.hpp"
#include <cassert>
#include <iostream>
using namespace catarina::mix;
int main(){
    std::string err;
    {
        LabPlan plan;plan.cues={{"musica",0,180000,0,0,false},
            {"vinheta",175000,15000,0,0,false},
            {"comercial",188000,30000,0,0,false}};
        assert(retimeManualNext(plan,0,40000,1800,false,err));
        assert(plan.cues[0].durationMs==41800 && plan.cues[0].fadeOutMs==1800);
        assert(plan.cues[1].startMs==40040 && plan.cues[1].fadeInMs==0);
        assert(plan.cues[2].startMs==53040);
        assert(plan.endMs==83040);
    }
    {
        LabPlan p;p.cues={{"curto",0,10000,0,0,false},{"prox",9500,20000,0,0,false}};
        assert(retimeManualNext(p,0,9750,1800,false,err));
        assert(p.cues[0].fadeOutMs==250 && p.cues[1].startMs==9790);
    }
    {
        LabPlan p;p.cues={{"trilha",0,10000,0,0,false},{"audio",10000,30000,0,0,false}};
        assert(retimeManualNext(p,0,74000,1800,true,err));
        assert(p.cues[1].startMs==74040 && p.cues[0].fadeOutMs==1800);
    }
    {
        LabPlan p;p.cues={{"loop",0,10000,0,0,false}};
        assert(retimeManualBarrier(p,0,74000,1800,true,err));
        assert(p.cues[0].durationMs==75800 && p.cues[0].fadeOutMs==1800);
    }
    {
        LabPlan p;p.cues={{"vinheta",0,9000,0,0,false}};
        assert(retimeManualBarrier(p,0,5000,1800,false,err));
        assert(p.endMs==6800);
    }
    std::cout<<"R21G: transicoes manuais aprovadas\n";
}
