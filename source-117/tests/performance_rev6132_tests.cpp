#include "performance_monitor.hpp"
#include <cstdlib>
#include <iostream>
#include <cmath>
#include <limits>
using namespace catarina::performance;
void check(bool ok,const char* what){if(!ok){std::cerr<<what<<'\n';std::exit(1);}}
int main(){
    Monitor m;
    check(m.stats(Operation::Save).samples==0,"initial empty");
    m.record(Operation::Save,100);m.record(Operation::Save,250);m.record(Operation::Save,400);
    auto s=m.stats(Operation::Save);
    check(s.samples==3&&s.slow==2&&s.last==400&&s.max==400&&std::abs(s.mean-250)<1e-9,"stats");
    check(m.stats(Operation::Playlist).samples==0,"independent operations");
    check(m.eventCount()==2&&m.newest(0).milliseconds==400,"latest events");
    for(int i=0;i<100000;++i)m.record(Operation::Playlist,300+i);
    check(m.eventCount()==historyCapacity&&m.newest(0).milliseconds==100299&&m.newest(31).milliseconds==100268,"bounded ring and order");
    m.record(Operation::Save,-1);m.record(Operation::Save,std::numeric_limits<double>::quiet_NaN());
    check(m.stats(Operation::Save).samples==3,"invalid values rejected");
    const auto t=Clock::now();m.startHeartbeat(t);m.heartbeat(t+std::chrono::milliseconds(990));m.heartbeat(t+std::chrono::milliseconds(2500));
    auto h=m.stats(Operation::Heartbeat);check(h.samples==2&&h.slow==1&&h.last==510&&h.max==510&&h.mean==255,"heartbeat delay");
    Monitor windows;windows.startHeartbeat(t);
    windows.record(Operation::Save,45,t);windows.record(Operation::Save,25,t);windows.record(Operation::Playlist,300,t);
    auto slow=windows.heartbeat(t+std::chrono::milliseconds(1600));
    check(slow.delayMs==600&&slow.peaks[static_cast<std::size_t>(Operation::Save)]==45&&slow.peaks[static_cast<std::size_t>(Operation::Playlist)]==300,"heartbeat window keeps peak by operation");
    auto next=windows.heartbeat(t+std::chrono::milliseconds(2600));
    check(next.delayMs==0&&next.peaks[static_cast<std::size_t>(Operation::Save)]==0,"window resets");
    {Scope a(m,Operation::Sync,false);}check(m.stats(Operation::Sync).samples==0,"disabled scope");
    {Scope a(m,Operation::Sync);{Scope b(m,Operation::Tts);}}check(m.stats(Operation::Sync).samples==1&&m.stats(Operation::Tts).samples==1,"nested scopes");
    {Scope a(m,Operation::ManualEdit);{Scope b(m,Operation::MusicRules);}}
    check(m.stats(Operation::ManualEdit).samples==1&&m.stats(Operation::MusicRules).samples==1,"manual edit and rule diagnostics");
    check(sizeof(Monitor)<4096,"constant small memory");
    std::cout<<"Monitor: agregacao, limiar, buffer circular, atraso, escopos e memoria aprovados. Tamanho: "<<sizeof(Monitor)<<" bytes\n";
}
