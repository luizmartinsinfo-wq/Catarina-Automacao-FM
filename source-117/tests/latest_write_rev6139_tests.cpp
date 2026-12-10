#include "latest_write_queue.hpp"
#include <chrono>
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <vector>
using namespace std::chrono_literals;
int main(){
    std::mutex mutex;std::condition_variable cv;bool entered=false,release=false;std::vector<int> writes;
    catarina::LatestWriteQueue<int,int> queue([&](int n){std::unique_lock lock(mutex);writes.push_back(n);if(n==1){entered=true;cv.notify_all();cv.wait(lock,[&]{return release;});}return n==4?-1:n;});
    queue.submit(1);{std::unique_lock lock(mutex);if(!cv.wait_for(lock,5s,[&]{return entered;})){release=true;cv.notify_all();return 1;}}
    const bool wasBusy=queue.busy();queue.submit(2);queue.submit(3);{std::lock_guard lock(mutex);release=true;}cv.notify_all();
    auto r=queue.flush();if(!wasBusy||!r||r->sequence!=3||r->result!=3||queue.busy()||writes!=std::vector<int>{1,3})return 3;
    queue.submit(4);r=queue.flush();if(!r||r->result!=-1||r->sequence!=4)return 4;
    queue.submit(5);r=queue.flush();if(!r||r->result!=5)return 5;
    int last=0;{catarina::LatestWriteQueue<int,int> close([&](int x){last=x;return x;});close.submit(6);close.submit(7);}if(last!=7)return 6;
    std::cout<<"Single writer, latest snapshot, flush, failure/retry and shutdown OK\n";
}
