#include "tts_refrain.hpp"
#include <cstdlib>
#include <iostream>
using namespace catarina;
using namespace catarina::ttsrefrain;
static void check(bool ok,const char* m){if(!ok){std::cerr<<m<<'\n';std::exit(1);}}
static std::vector<uint8_t> wave(unsigned rate,unsigned ch,unsigned frames,int a,int b){
    std::vector<uint8_t> w(44+frames*ch*2,0);
    auto put=[&](size_t p,uint32_t v){for(int i=0;i<4;++i)w[p+i]=uint8_t(v>>(8*i));};
    memcpy(w.data(),"RIFF",4);put(4,uint32_t(w.size()-8));memcpy(w.data()+8,"WAVEfmt ",8);put(16,16);
    ttsfx::put16(w.data()+20,1);ttsfx::put16(w.data()+22,ch);put(24,rate);put(28,rate*ch*2);
    ttsfx::put16(w.data()+32,ch*2);ttsfx::put16(w.data()+34,16);memcpy(w.data()+36,"data",4);put(40,frames*ch*2);
    for(unsigned n=0;n<frames;++n)for(unsigned c=0;c<ch;++c)ttsfx::put16(w.data()+44+(n*ch+c)*2,c?b:a);
    return w;
}
int main(){
    auto plain=parse("Bom dia Catarina");check(!plain.present&&plain.speech=="Bom dia Catarina","plain unchanged");
    auto c=parse("Daqui a pouco! @REFRAO");check(c.present&&c.valid&&!c.previous&&c.seconds==0&&c.speech=="Daqui a pouco! ","default token");
    c=parse("Ouvimos @refrao_anterior(12)");check(c.present&&c.valid&&c.previous&&c.seconds==12&&c.speech=="Ouvimos ","previous cap");
    c=parse("@REFRAO_PROXIMA(15)");check(c.valid&&!c.previous&&c.seconds==15,"next explicit");
    for(const auto* invalid:{"@REFRAO(0)","@REFRAO(61)","@REFRAO(abc)","@REFRAO @REFRAO","@REFRAO_FAKE","@REFRAO(1234)"})check(!parse(invalid).valid,"invalid token");
    Block b1{"one","2026-12-03",60,BlockType::Musical,"",{{"song1","M","a","a.mp3",ItemType::Music,180},{"tts","TTS_X","voice","v.wav",ItemType::Tts,0}}};
    Block b2{"two","2026-12-03",120,BlockType::Musical,"",{{"jingle","V","j","j.mp3",ItemType::Vinheta,4},{"song2","M","b","b.mp3",ItemType::Music,180}}};
    std::vector<Block> blocks{b1,b2};check(musicNear(blocks,"tts",true)->id=="song1","previous");check(musicNear(blocks,"tts",false)->id=="song2","next across blocks");check(!musicNear(blocks,"missing",false),"missing target");
    auto voice=wave(24000,1,240,1000,0),clip=wave(48000,2,480,1500,-2500);
    auto joined=append(voice,clip);check(bool(joined),"append");auto info=pcm(*joined);check(info&&info->rate==48000&&info->channels==2&&info->frames==960,"stereo and duration");
    check(ttsfx::read16(joined->data()+44)==1000&&ttsfx::read16(joined->data()+46)==1000,"voice stereo");
    check(ttsfx::read16(joined->data()+44+480*4)==1500&&ttsfx::read16(joined->data()+44+480*4+2)==-2500,"original stereo clip retained");
    clip.resize(20);check(!append(voice,clip),"invalid clip rejected");
    std::cout<<"TTS refrain command, neighboring music, WAV assembly OK\n";
}
