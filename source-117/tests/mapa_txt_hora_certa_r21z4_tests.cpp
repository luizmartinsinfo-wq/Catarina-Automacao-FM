#include "audio_catalog.hpp"
#include "drop_position.hpp"
#include "operational_window.hpp"
#include "plan_staging.hpp"
#include "registered_folders.hpp"
#include "timeline.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs=std::filesystem;
using namespace catarina;
static int tests=0;
static void check(bool result,const std::string& message){
    ++tests;if(!result)throw std::runtime_error(message);
}
static void write(const fs::path& path,const std::string& text){
    fs::create_directories(path.parent_path());
    std::ofstream file(path,std::ios::binary|std::ios::trunc);
    file<<text;
    check(bool(file),"falha ao criar arquivo de teste");
}
int main(){
    const auto root=fs::temp_directory_path()/"catarina_mapa_txt_hora_certa_r21z4";
    fs::remove_all(root);
    try{
        write(root/"comerciais"/"C001 - Anuncio.mp3","audio teste");
        write(root/"leitura"/"Boletim Rural.txt","texto da leitura");
        write(root/"carlos"/"HORAS"/"HORA_23.mp3","hora 23");
        catalog::FolderRegistry registry;
        std::string error;
        check(registry.add("COMERCIAIS","COMERCIAL",root/"comerciais",error),"cadastro de comerciais");
        check(registry.add("HC_CARLOS","HORA_CERTA",root/"carlos",error),"cadastro de voz");
        catalog::Catalog catalog;
        for(const auto& f:registry.folders())catalog.scanRegistered(f,&registry);
        const auto hourPath=(root/"leitura"/"Boletim Rural.txt").string();
        txt::ReadResult source;
        txt::PlannedBlock map;
        map.id="MAPA|2026-11-22|14:15";
        map.date="2026-11-22";map.minuteOfDay=855;map.source="MAPA";
        map.codes="C001 [TXT:"+hourPath+"] HC_CARLOS HORA_CERTA PAUSA C001";
        source.blocks.push_back(map);
        // Prova de ponta a ponta: ler um MAPA DOMINGO.txt que mistura
        // codigo comercial, TXT com espacos no caminho, Hora Certa e PAUSA.
        write(root/"GRADE"/"DOMINGO.txt","14:00 PAUSA\n");
        write(root/"MAPA"/"DOMINGO.txt","14:15 "+map.codes+"\n");
        const auto fromTxt=txt::readWindow(root/"GRADE",root/"MAPA","2026-11-22",1);
        check(fromTxt.errors.empty() && fromTxt.blocks.size()==2,"MAPA semanal carrega os comandos TXT e Hora Certa");
        check(fromTxt.blocks.front().source=="GRADE" && fromTxt.blocks.back().source=="MAPA", "GRADE e MAPA mantem ordem por horario");
        check(fromTxt.blocks.back().codes==map.codes,"tokens do MAPA TXT preservados pelo leitor");
        catalog::SelectionJournal journal;
        auto resolved=catalog::resolve(map,catalog,journal,nullptr,&registry);
        check(resolved.tokens.size()==6,"todos os seis tokens reconhecidos no MAPA");
        check(resolved.tokens[1].status=="COMANDO_TXT","TXT permitido no MAPA");
        check(resolved.tokens[2].status=="COMANDO_HORA_CERTA","Hora Certa por locutor permitida no MAPA");
        check(resolved.tokens[3].status=="COMANDO_HORA_CERTA","Hora Certa sorteada permitida no MAPA");
        check(resolved.tokens[4].status=="COMANDO_PAUSA","Pausa segue permitida no MAPA");
        auto prepared=staging::prepare(source,catalog,journal,&registry);
        check(prepared.ready(),"preparo MAPA com comandos passa na validacao");
        const auto& block=prepared.timeline.blocks().front();
        check(block.type==BlockType::Commercial,"tipo de bloco continua comercial");
        check(block.items.size()==6,"todos os comandos mantidos no MAPA");
        check(block.items[1].type==ItemType::Txt && block.items[1].path==hourPath,"TXT inserido como leitura real");
        check(block.items[2].type==ItemType::Other && block.items[2].code=="HC_CARLOS" && block.items[2].path.empty(),"Hora Certa fica comando sem MP3 fixo");
        check(block.items[3].type==ItemType::Other && block.items[3].code=="HORA_CERTA","sorteio de voz na hora da execucao");
        check(block.items[4].type==ItemType::Pause,"PAUSA comercial preservada");
        check(prepared.timeline.startFromBeginning(),"inicia MAPA com comercial no AR");
        const auto next=prepared.timeline.current();
        check(next && next->type==ItemType::Commercial,"comercial inicial preservado");
        const auto window=mix::operationalWindow(prepared.timeline,next->id,16,true);
        check(window.items.size()==1 && window.items.front().id==next->id,"nao enfileira comercial alem de TXT");
        check(prepared.timeline.next() && prepared.timeline.current()->type==ItemType::Txt,"TXT chega no AR no bloco MAPA");
        check(prepared.timeline.next() && prepared.timeline.current()->code=="HC_CARLOS","Hora Certa escolhida chega no AR");
        check(prepared.timeline.next() && prepared.timeline.current()->code=="HORA_CERTA","Hora Certa aleatoria chega no AR");
        check(prepared.timeline.next() && prepared.timeline.current()->type==ItemType::Pause,"PAUSA chega no AR");
        check(prepared.timeline.next() && prepared.timeline.current()->type==ItemType::Commercial,"MAPA volta ao comercial seguinte");

        // O arrastar manual deve aceitar todos os mesmos tipos em blocos MAPA,
        // mantendo a ordem e a protecao contra edicao do item NO AR.
        Timeline drag;
        check(drag.addBlock(Block{"manual","2026-11-22",930,BlockType::Commercial,"MAPA",{
            Item{"a","C001","C001", "anuncio.mp3", ItemType::Commercial,15},
            Item{"b","C002","C002", "anuncio2.mp3", ItemType::Commercial,15}}}),"cria bloco comercial manual");
        check(drag.startFromBeginning(),"inicia bloco manual");
        check(drag.insertItem("manual",Item{"txt","TXT","Boletim Rural",hourPath,ItemType::Txt,0},"b",InsertSide::Before),"arrasta leitura ao bloco comercial");
        check(drag.insertItem("manual",Item{"hc","HC_CARLOS","HORA CERTA - HC_CARLOS","",ItemType::Other,0},"b",InsertSide::Before),"arrasta Hora Certa ao bloco comercial");
        check(!drag.deleteItem("a"),"item NO AR protegido");
        check(drag.next() && drag.current()->id=="txt","proximo apos comercial e leitura TXT");
        check(drag.next() && drag.current()->id=="hc","proximo apos leitura e Hora Certa");
        check(drag.next() && drag.current()->id=="b","retorna ao intervalo comercial");
        fs::remove_all(root);
        std::cout<<"R21Z4: "<<tests<<" verificacoes TXT, Hora Certa e PAUSA no MAPA OK\n";
        return 0;
    }catch(const std::exception& e){
        std::cerr<<"FALHOU R21Z4: "<<e.what()<<"\n";
        fs::remove_all(root);
        return 1;
    }
}
