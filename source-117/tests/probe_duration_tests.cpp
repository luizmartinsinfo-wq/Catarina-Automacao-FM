#include "probe_duration.hpp"
#include <cstdlib>
using catarina::probe::durationMs;
static void check(bool ok){if(!ok)std::abort();}
int main(){
 check(durationMs("Input #0, mp3, from 'music.mp3':\n  Duration: 00:03:25.37, start: 0.0")==205370);
 check(durationMs("Input #0, wav, from 'voz.wav':\n  Duration: 00:00:01.005, bitrate: 100")==1005);
 check(durationMs("Input #0, mp3:\n  Duration: N/A, start: 0.0")==0);
 check(durationMs("error\n Duration: 00:01:00.00")==0);
 check(durationMs("Input #0, wav:\n Duration: 00:99:00.00")==0);
 check(durationMs("Input #0, wav:\n Duration: 24:00:00.00")==86400000);
 check(durationMs("Input #0, wav:\n Duration: 24:00:00.01")==0);
 check(durationMs("Input #0, wav:\n Duration: 00:00:00.00")==0);
 check(durationMs("Input #0, wav:\n Duration: 00:00")==0);
}
