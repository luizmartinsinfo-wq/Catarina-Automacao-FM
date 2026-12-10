#include "fixed_indicator.hpp"
#include "fixed_schedule.hpp"
#include <iostream>
using namespace catarina;
int n=0;
#define CHECK(x) do{++n;if(!(x)){std::cerr<<"Falha linha "<<__LINE__<<": "<<#x<<'\n';return 1;}}while(0)
Block b(std::string id,int m,bool fixed=false,bool flex=false,std::string date="2026-12-05"){
 Block a;a.id=id;a.date=date;a.minuteOfDay=m;a.hardStart=fixed;a.flexibleStart=flex;Item i;i.id=id+"#1";i.path="/teste.mp3";a.items.push_back(i);return a;
}
int main(){
 Timeline t;CHECK(t.addBlock(b("atual",1080)));CHECK(t.addBlock(b("flex",1100,true,true)));CHECK(t.addBlock(b("rigido",1110,true)));CHECK(t.addBlock(b("amanha",1025,true,false,"2026-12-06")));CHECK(t.startFromBeginning());
 auto w=[&](long long ms,int lead=5,std::string pending="",std::set<std::string> recorded={}){return nextFixedForWarning(t,"2026-12-05",ms,"",false,recorded,lead,pending);};
 const long long f=1100LL*60000,r=1110LL*60000;
 CHECK(!w(f-300001));auto x=w(f-300000);CHECK(x&&x->blockId=="flex");
 CHECK(w(f-60000));CHECK(w(f-10000));CHECK(w(f));CHECK(!w(f-1,0));
 CHECK(!w(f-60001,1));CHECK(w(f-60000,1));CHECK(!w(f-180001,3));CHECK(w(f-180000,3));CHECK(w(f-600000,10));CHECK(w(f-900000,15));
 CHECK(w(f+5000));CHECK(!w(f+5001));x=w(f+120000,5,"flex");CHECK(x&&x->blockId=="flex");CHECK(!w(f+120000,0,"flex"));CHECK(!w(f+120000,5,"rigido"));
 x=w(r-300000);CHECK(x&&x->blockId=="rigido");CHECK(!w(r+5001));CHECK(!w(r,5,"",{"2026-12-05|1110"}));CHECK(!w(r+3600000));CHECK(!w(86400000));
 x=nextFixedForWarning(t,"2026-12-06",1025LL*60000-300000,"",false,{},5);CHECK(x&&x->blockId=="amanha");
 x=nextFixedForIndicator(t,"2026-12-05",r-300000,"",false);CHECK(x&&x->blockId=="flex");
 auto y=nextFixedTarget(t,"2026-12-05",r-300000);CHECK(y&&y->blockId=="rigido");
 Timeline m;CHECK(m.addBlock(b("atual",1430)));CHECK(m.addBlock(b("meia-noite",0,true,true,"2026-12-06")));CHECK(m.startFromBeginning());
 CHECK(!nextFixedForWarning(m,"2026-12-05",86400000-300001,"",false,{},5));x=nextFixedForWarning(m,"2026-12-05",86400000-300000,"",false,{},5);CHECK(x&&x->blockId=="meia-noite");
 CHECK(nextFixedForWarning(m,"2026-12-06",120000,"",false,{},5,"meia-noite"));CHECK(!nextFixedForWarning(m,"2026-12-06",120000,"",false,{},5));CHECK(m.jumpToFixedBlock("meia-noite"));CHECK(!nextFixedForWarning(m,"2026-12-06",120000,"",false,{},5));
 std::cout<<"AVISO FIXO REV6.14.9E: "<<n<<" verificacoes OK\n";
}
