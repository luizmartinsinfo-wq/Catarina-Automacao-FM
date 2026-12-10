#pragma once
#include <string_view>
#include <algorithm>

namespace catarina::buttons {
// Indexacao por linha da aba ativa: nunca transita para outra aba.
inline int afterPlayback(int index,int columns,int count,std::string_view action){
    if(index<0||columns<1||columns>2||index>=count)return -1;
    int candidate=-1;
    if(action=="down")candidate=index+columns;
    else if(action=="up")candidate=index-columns;
    else if(action=="right" && index%columns+1<columns)candidate=index+1;
    else if(action=="left" && index%columns>0)candidate=index-1;
    else if(action=="loop")candidate=index;
    return candidate>=0 && candidate<count ? candidate : -1;
}
}
