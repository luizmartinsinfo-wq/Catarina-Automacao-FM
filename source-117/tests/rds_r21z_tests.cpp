#include "rds_policy.hpp"
#include <cassert>
using namespace catarina;
int main(){
    Item music{"id","M1","Artista - Musica","/tmp/m.mp3",ItemType::Music,180};
    Item commercial=music;commercial.type=ItemType::Commercial;
    Item vinheta=music;vinheta.type=ItemType::Vinheta;
    Item track=music;track.type=ItemType::Track;
    Item pause=music;pause.type=ItemType::Pause;
    assert(rds::publishMusic(&music,true,false,false,false,false));
    assert(!rds::publishMusic(&music,false,false,false,false,false));
    assert(!rds::publishMusic(&music,true,true,false,false,false));
    assert(!rds::publishMusic(&music,true,false,true,false,false));
    assert(!rds::publishMusic(&music,true,false,false,true,false));
    assert(!rds::publishMusic(&music,true,false,false,false,true));
    assert(!rds::publishMusic(&commercial,true,false,false,false,false));
    assert(!rds::publishMusic(&vinheta,true,false,false,false,false));
    assert(!rds::publishMusic(&track,true,false,false,false,false));
    assert(!rds::publishMusic(&pause,true,false,false,false,false));
    assert(!rds::publishMusic(nullptr,true,false,false,false,false));
}
