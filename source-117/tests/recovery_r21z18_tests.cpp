#include "../src/core/recovery_policy.hpp"
#include <cstdio>
#include <cstdlib>
using namespace catarina;
static void check(bool ok){if(!ok){std::fputs("FALHOU R21Z18 RECOVERY\n",stderr);std::abort();}}
int main(){
 const std::int64_t now=1000000;
 check(recovery::mayRestart({},now));
 check(recovery::mayRestart({now-600000,now-50},now)); // fronteira expirada
 check(!recovery::mayRestart({now-120000,now-100},now));
 check(recovery::mayRestart({now-700000,now-100},now));
 check(recovery::mayRestart({now-100,now-100},now)); // duplicado conta uma vez
 Timeline timeline;
 Block b; b.id="B1";b.date="2026-11-22";b.minuteOfDay=900;b.type=BlockType::Musical;
 b.items.push_back({"A","","A","",ItemType::Music,1});
 b.items.push_back({"B","","B","",ItemType::Music,1});
 b.items.push_back({"C","","C","",ItemType::Music,1});
 check(timeline.addBlock(std::move(b)));
 check(recovery::verifiedFollowingItem(timeline,"A","B"));
 check(recovery::verifiedFollowingItem(timeline,"B","C"));
 check(!recovery::verifiedFollowingItem(timeline,"A","C")); // nunca pular sem confirmacao
 check(!recovery::verifiedFollowingItem(timeline,"C","A")); // nunca retroceder
 check(!recovery::verifiedFollowingItem(timeline,"B","B"));
 check(!recovery::verifiedFollowingItem(timeline,"","B"));
 check(recovery::musicalResumeOffset(ItemType::Music,60000,180000,40000,false)==59000);
 check(!recovery::musicalResumeOffset(ItemType::Music,60000,180000,40000,true));
 check(!recovery::musicalResumeOffset(ItemType::Commercial,60000,180000,40000,false));
 check(!recovery::musicalResumeOffset(ItemType::Tts,60000,180000,40000,false));
 check(!recovery::musicalResumeOffset(ItemType::Music,3000,180000,40000,false));
 check(!recovery::musicalResumeOffset(ItemType::Music,170000,180000,std::nullopt,false));
 check(!recovery::musicalResumeOffset(ItemType::Music,60000,180000,4000,false));
 check(!recovery::musicalResumeOffset(ItemType::Music,180000,180000,std::nullopt,false));
 check(recovery::musicalResumeOffset(ItemType::Music,60000,180000,std::nullopt,false)==59000);
 std::puts("R21Z18: circuito anti-loop, checkpoint consecutivo e retomada musical OK");
}
