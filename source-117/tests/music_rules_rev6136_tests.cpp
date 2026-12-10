#include "music_rules.hpp"
#include <iostream>
using namespace catarina::rules;
#define CHECK(c) do {if(!(c)){std::cerr<<"failed "<<__LINE__<<'\n';return 1;}}while(false)
int main(){
    Index i;Policy p;
    const std::vector<Key> keys{{Kind::Track,"song"},{Kind::Artist,"artist"},{Kind::Folder,"folder"}};
    i.add(keys,{"self","same",10000,false});
    i.add({{Kind::Artist,"artist"}},{"a","artist other song",10900,false});
    i.add({{Kind::Track,"song"}},{"b","same recording",4600,true});
    i.add({{Kind::Artist,"artist"}},{"c","boundary",13600,false});
    i.add({{Kind::Folder,"folder"}},{"d","other artist",10001,false});
    i.finish();const Entry candidate{"self","same",10000,false};
    auto c=i.check(keys,candidate,p);CHECK(c.size()==2);CHECK(c[0].kind==Kind::Artist&&c[0].gap==900);CHECK(c[1].kind==Kind::Track&&c[1].gap==5400);
    p.future=false;CHECK(i.check(keys,candidate,p).size()==1);p.past=false;CHECK(i.check(keys,candidate,p).empty());
    p.future=true;p.folder=15;CHECK(i.check(keys,candidate,p).size()==2);p.artist=0;CHECK(i.check(keys,candidate,p).size()==1);
    Index dup;dup.add({{Kind::Track,"song"},{Kind::Track,"code"}},{"other","same",10001,false});dup.finish();p.track=180;
    CHECK(dup.check({{Kind::Track,"song"},{Kind::Track,"code"}},candidate,p).size()==1);
    return 0;
}
