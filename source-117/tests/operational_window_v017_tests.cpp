#include "operational_window.hpp"
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>
using namespace catarina;
using namespace catarina::mix;
static int checks=0;
#define CHECK(x) do{++checks;if(!(x))throw std::runtime_error(std::string("Falhou linha ")+std::to_string(__LINE__)+": " #x);}while(false)
static Item a(const char* id,ItemType type=ItemType::Music){
    return Item{id,"C1",id,type==ItemType::Pause?"":std::string(id)+".mp3",type,120};
}
static Block b(const char* id,int minute,std::initializer_list<Item> its,
               BlockType type=BlockType::Musical,bool fixed=false){
    Block block{id,"2026-11-18",minute,type,id,{},fixed};
    block.items=its;return block;
}
int main(){try{
    CHECK(recoverablePreparedFile(ItemType::Music,true,-1));
    CHECK(!recoverablePreparedFile(ItemType::Music,true,1000));
    CHECK(recoverablePreparedFile(ItemType::Other,true,-1));
    CHECK(!recoverablePreparedFile(ItemType::Other,true,1000));
    CHECK(recoverablePreparedFile(ItemType::Track,true,-1));
    CHECK(!recoverablePreparedFile(ItemType::Tts,true,-1));
    CHECK(recoverablePreparedFile(ItemType::Other,false,1500));
    CHECK(recoverablePreparedFile(ItemType::Tts,false,2000));
    CHECK(recoverablePreparedFile(ItemType::Track,false,-1));
    CHECK(!recoverablePreparedFile(ItemType::Pause,false,-1));
    CHECK(!recoverablePreparedFile(ItemType::Txt,false,-1));
    Timeline dynamicFuture;
    CHECK(dynamicFuture.addBlock(b("DYNAMIC",480,{a("song"),a("news",ItemType::Other),a("voice",ItemType::Tts),a("bed",ItemType::Track),a("after")})));
    CHECK(dynamicFuture.startFromBeginning());
    const auto dynamicWindow=operationalWindow(dynamicFuture,"song",operationalReserveLimit,true);
    CHECK(dynamicWindow.items.size()==4&&dynamicWindow.items.back().id=="bed");
    CHECK(verifiedRecoveryAdvance(dynamicFuture,{"song"}));
    CHECK(verifiedRecoveryAdvance(dynamicFuture,{"song","news"}));
    CHECK(!verifiedRecoveryAdvance(dynamicFuture,{"song","news","voice"}));
    Timeline voiceOfBrazil;
    CHECK(voiceOfBrazil.addBlock(b("VOZ",1261,{a("voz",ItemType::Other),a("vinheta",ItemType::Vinheta)},BlockType::Musical,true)));
    CHECK(voiceOfBrazil.startFromBeginning());
    CHECK(verifiedRecoveryAdvance(voiceOfBrazil,{"voz"}));
    CHECK(verifiedRecoveryAdvance(voiceOfBrazil,{"voz","vinheta"}));
    CHECK(!verifiedRecoveryAdvance(voiceOfBrazil,{"vinheta"}));
    Timeline loopRecovery;
    CHECK(loopRecovery.addBlock(b("LOOP",480,{a("loop",ItemType::Track),a("next")})));
    CHECK(loopRecovery.startFromBeginning());
    CHECK(verifiedRecoveryAdvance(loopRecovery,{"loop"}));
    CHECK(!verifiedRecoveryAdvance(loopRecovery,{"loop","next"}));
    Timeline t;
    CHECK(t.addBlock(b("G1",480,{a("a"),a("v",ItemType::Vinheta),a("b")})));
    CHECK(t.addBlock(b("E",490,{})));
    CHECK(t.addBlock(b("M1",500,{a("c1",ItemType::Commercial),a("c2",ItemType::Commercial)},BlockType::Commercial)));
    CHECK(t.addBlock(b("G2",510,{a("d"),a("e")})));
    CHECK(t.addBlock(b("P",520,{a("pause",ItemType::Pause),a("f")})));
    CHECK(t.addBlock(b("G3",530,{a("g")})));
    CHECK(t.startFromBeginning());
    CHECK(verifiedRecoveryAdvance(t,{"a"}));
    CHECK(verifiedRecoveryAdvance(t,{"a","v","b","c1"}));
    CHECK(!verifiedRecoveryAdvance(t,{"a","b"}));
    CHECK(!verifiedRecoveryAdvance(t,{"v","a"}));
    CHECK(!verifiedRecoveryAdvance(t,{"a","v","b","c1","c2","d","e","pause"}));
    CHECK(!verifiedRecoveryAdvance(t,{}));
    auto w=operationalWindow(t,"a",16,true);
    CHECK(w.items.size()==7 && w.blockIds.size()==7);
    CHECK(w.items[0].id=="a" && w.items[2].id=="b");
    CHECK(w.items[3].id=="c1" && w.blockIds[3]=="M1");
    CHECK(w.items[5].id=="d" && w.items[6].id=="e");
    CHECK(w.stopReason.find("PAUSA")!=std::string::npos);
    auto refill=operationalWindow(t,"c1",4,false);
    CHECK(refill.items.size()==3 && refill.items[0].id=="c2" && refill.items[2].id=="e");
    CHECK(operationalWindow(t,"e",6,false).items.empty());
    CHECK(operationalWindow(t,"nope",6,true).items.empty());
    CHECK(t.protectQueuedIds({"a","v","b","c1","c2"}));
    // R15: o que JA TOCA e protegido; todo futuro, mesmo em pre-carga, editavel.
    const auto rev=t.revision();
    CHECK(t.moveItem("c2","M1","c1",InsertSide::Before));
    CHECK(t.revision()>rev && t.upcoming()->id=="v");
    CHECK(t.deleteItem("v"));
    CHECK(t.insertItem("G1",a("novo"),"b",InsertSide::Before));
    CHECK(t.upcoming()->id=="novo");
    CHECK(t.moveItem("e","G2","d",InsertSide::Before));
    CHECK(t.current()->id=="a");
    CHECK(t.protectQueuedIds({"a","novo","b","c2","c1","e","d"}));
    CHECK(t.moveItem("d","G2","e",InsertSide::Before));
    CHECK(t.next() && t.current()->id=="novo");
    CHECK(!t.deleteItem("novo")); // ja comecou a tocar
    CHECK(t.next() && t.current()->id=="b");
    CHECK(t.next() && t.current()->id=="c2");
    CHECK(t.next() && t.current()->id=="c1");
    CHECK(t.next() && t.current()->id=="d");
    CHECK(t.next() && t.current()->id=="e");
    t.clearQueuedIds();
    CHECK(t.moveItem("g","G3",{},InsertSide::After)); // no-op permitido
    Timeline f;
    CHECK(f.addBlock(b("A",480,{a("m")})));
    CHECK(f.addBlock(b("F",490,{a("fixed",ItemType::Commercial)},BlockType::Commercial,true)));
    CHECK(f.addBlock(b("B",500,{a("after")})));
    CHECK(f.startFromBeginning());
    CHECK(!verifiedRecoveryAdvance(f,{"m","fixed"}));
    CHECK(rigidWaitPredecessor(f,"F")=="m");
    const auto fixedAudio=fixedAudioWindow(f,"F");
    CHECK(fixedAudio.items.size()==2&&fixedAudio.items[0].id=="fixed"&&fixedAudio.items[1].id=="after");
    CHECK(fixedAudio.blockIds[0]=="F"&&fixedAudio.blockIds[1]=="B");
    CHECK(fixedAudioWindow(f,"F",1).items.size()==1);
    CHECK(fixedAudioWindow(f,"B").items.empty());
    CHECK(f.insertItem("F",a("prepared_tts",ItemType::Tts),"fixed",InsertSide::After));
    const auto withTts=fixedAudioWindow(f,"F");
    CHECK(withTts.items.size()==3&&withTts.items[1].type==ItemType::Tts);
    CHECK(f.deleteItem("prepared_tts"));
    CHECK(fixedAudioWindow(f,"A").items.empty());
    CHECK(rigidWaitPredecessor(f,"A").empty());
    CHECK(rigidWaitPredecessor(f,"B").empty());
    CHECK(f.insertItem("A",a("extra"),{},InsertSide::After));
    CHECK(rigidWaitPredecessor(f,"F")=="extra");
    CHECK(f.deleteItem("extra"));
    CHECK(rigidWaitPredecessor(f,"F")=="m");
    Timeline paused;
    CHECK(paused.addBlock(b("PA",480,{a("music"),a("pause",ItemType::Pause)})));
    CHECK(paused.addBlock(b("PF",490,{a("fixed")},BlockType::Musical,true)));
    CHECK(paused.startFromBeginning());
    CHECK(rigidWaitPredecessor(paused,"PF").empty());
    auto beforeFixed=operationalWindow(f,"m",10,true);
    CHECK(beforeFixed.items.size()==1 && beforeFixed.stopReason=="Proximo bloco FIXO");
    CHECK(f.next());
    auto afterFixed=operationalWindow(f,"fixed",10,true);
    CHECK(afterFixed.items.size()==2 && afterFixed.items[1].id=="after");
    Timeline midnight;
    auto late=b("LATE",1430,{a("late")});
    auto early=b("EARLY",0,{a("early")});early.date="2026-11-19";
    CHECK(midnight.addBlock(late));CHECK(midnight.addBlock(early));
    CHECK(midnight.startFromBeginning());
    CHECK(!verifiedRecoveryAdvance(midnight,{"late","early"}));
    CHECK(rigidWaitPredecessor(midnight,"EARLY").empty());
    const auto reserve=operationalWindow(midnight,"late",8,true);
    CHECK(reserve.items.size()==1 && reserve.items.front().id=="late");
    CHECK(reserve.stopReason=="Mudanca de dia civil");
    CHECK(operationalWindow(midnight,"late",8,false).items.empty());
    // Stream -> ordinary audio, without crossing a second FIXO or pause.
    Timeline afterStream;
    Item stream{"stream","@STREAMING","Voz","https://example.org/live",ItemType::Other,3600};
    CHECK(afterStream.addBlock(b("S",480,{stream,a("v",ItemType::Vinheta)},BlockType::Musical,true)));
    CHECK(afterStream.addBlock(b("C",540,{a("c",ItemType::Commercial),a("m")})));
    CHECK(afterStream.addBlock(b("N",550,{a("fixed")},BlockType::Musical,true)));
    CHECK(afterStream.startFromBeginning());
    auto streamNext=afterStreamWindow(afterStream);
    CHECK(streamNext.items.size()==3&&streamNext.items[0].id=="v"&&streamNext.items[2].id=="m");
    CHECK(streamNext.blockIds[0]=="S"&&streamNext.blockIds[1]=="C");
    CHECK(afterStreamWindow(afterStream,1).items.size()==1);
    CHECK(verifiedStreamRecoveryAdvance(afterStream,{"v"}));
    CHECK(verifiedStreamRecoveryAdvance(afterStream,{"v","c","m"}));
    CHECK(!verifiedStreamRecoveryAdvance(afterStream,{"c","m"}));
    CHECK(!verifiedStreamRecoveryAdvance(afterStream,{"v","m"}));
    CHECK(!verifiedStreamRecoveryAdvance(afterStream,{"v","c","m","fixed"}));
    CHECK(afterStream.insertItem("C",a("pause",ItemType::Pause),"c"));
    CHECK(afterStreamWindow(afterStream).items.size()==1);
    CHECK(afterStream.deleteItem("pause"));
    CHECK(afterStream.next());
    CHECK(afterStreamWindow(afterStream).items.empty());
    Timeline nextFixed;
    CHECK(nextFixed.addBlock(b("S",480,{stream})));
    CHECK(nextFixed.addBlock(b("F",540,{a("f")},BlockType::Musical,true)));
    CHECK(nextFixed.startFromBeginning());
    CHECK(afterStreamWindow(nextFixed).items.empty());
    // Native hour is a logical occurrence, never a guessed future minute.
    Timeline clockTimeline;
    Item clock{"clock","HORA_CERTA","HORA CERTA (SORTEIO DE VOZ)","",ItemType::Other,0};
    CHECK(clockTimeline.addBlock(b("CLOCK",480,{a("before"),clock,a("afterclock")})));
    CHECK(clockTimeline.addBlock(b("CLOCKFIX",490,{a("fixedclock")},BlockType::Musical,true)));
    CHECK(clockTimeline.startFromBeginning());
    const auto clockProbe=clockBoundaryAfter(clockTimeline,"before");
    CHECK(clockProbe&&clockProbe->current()->id=="clock");
    CHECK(clockTimeline.current()->id=="before");
    CHECK(afterClockWindow(*clockProbe).items.size()==1&&afterClockWindow(*clockProbe).items.front().id=="afterclock");
    CHECK(!clockBoundaryAfter(clockTimeline,"afterclock"));
    Timeline clockFixed;
    CHECK(clockFixed.addBlock(b("PRE",480,{a("pre")})));
    CHECK(clockFixed.addBlock(b("FIX",490,{clock,a("post")},BlockType::Commercial,true)));
    CHECK(clockFixed.startFromBeginning());
    CHECK(!clockBoundaryAfter(clockFixed,"pre"));
    Timeline ttsBoundary;
    Item tts{"tts","TTS_AVISO","Aviso","/tmp/voice.wav",ItemType::Tts,0};
    CHECK(ttsBoundary.addBlock(b("TTS",480,{a("pretts"),tts,a("posttts")})));
    CHECK(ttsBoundary.startFromBeginning());
    const auto ttsProbe=clockBoundaryAfter(ttsBoundary,"pretts");
    CHECK(ttsProbe&&ttsProbe->current()->id=="tts");
    CHECK(afterClockWindow(*ttsProbe).items.size()==1&&afterClockWindow(*ttsProbe).items.front().id=="posttts");
    CHECK(verifiedClockRecoveryAdvance(*ttsProbe,{"posttts"}));
    CHECK(verifiedClockRecoveryAdvance(*clockProbe,{"afterclock"}));
    CHECK(!verifiedClockRecoveryAdvance(*clockProbe,{"afterclock","fixedclock"}));
    CHECK(!verifiedClockRecoveryAdvance(clockTimeline,{"afterclock"}));
    CHECK(!verifiedClockRecoveryAdvance(*ttsProbe,{"pretts"}));
    // Ensaiar 65 itens repartidos em 5 blocos: nenhuma perda durante refills.
    Timeline stress;
    for(int k=0;k<5;++k){
        Block block=b(("X"+std::to_string(k)).c_str(),480+k*10,{});
        for(int i=0;i<13;++i)block.items.push_back(a(("ID"+std::to_string(k*13+i)).c_str()));
        CHECK(stress.addBlock(std::move(block)));
    }
    CHECK(stress.startFromBeginning());
    const auto longReserve=operationalWindow(stress,stress.current()->id,operationalReserveLimit,true);
    CHECK(longReserve.items.size()==32&&longReserve.items.back().id=="ID31");
    std::vector<std::string> longObserved;
    for(const auto& item:longReserve.items)longObserved.push_back(item.id);
    CHECK(verifiedRecoveryAdvance(stress,longObserved));
    CHECK(preparedFutureMatches(stress,longReserve.items,longReserve.blockIds));
    longObserved[10]="ID11";
    CHECK(!verifiedRecoveryAdvance(stress,longObserved));
    CHECK(operationalWindow(stress,stress.current()->id,operationalReserveLimit+1,true).items.empty());
    std::string tail=stress.current()->id;
    auto initial=operationalWindow(stress,tail,6,true);
    CHECK(initial.items.size()==6);
    tail=initial.items.back().id;std::size_t total=initial.items.size();
    for(int k=0;k<12;++k){
        auto next=operationalWindow(stress,tail,6,false);
        if(next.items.empty())break;
        total+=next.items.size();tail=next.items.back().id;
    }
    CHECK(total==65 && tail=="ID64");
    std::cout<<"PASSOU: "<<checks<<" verificacoes de continuidade, GRADE/MAPA, PAUSA/FIXO e edicao\n";
    return EXIT_SUCCESS;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return EXIT_FAILURE;}}
