#!/usr/bin/env python3
"""Candidate 1.0.13: recover invalid TTS without overwriting published WAVs.
Apply after patch-qt-112.py. Exact anchors are mandatory."""
from pathlib import Path
import sys
root=Path(sys.argv[1])
def edit(rel,pairs):
    p=root/rel
    t=p.read_text(encoding="utf-8")
    for a,b in pairs:
        if t.count(a)!=1:
            raise SystemExit(f"{rel}: expected one anchor, got {t.count(a)}: {a[:160]!r}")
        t=t.replace(a,b,1)
    p.write_text(t,encoding="utf-8")

edit("src/ui/mainwindow.cpp",[
('''                // An already published file must not be overwritten automatically.
                // If externally modified or inconsistent, require operator review.
                if(QFileInfo(originalOut+".json").isFile()){
                    ttsLastError_.insert(id,ttsValidationIssue(item,false));
                    ttsRetryAfter_.insert(id,now.addSecs(900));
                    continue;
                }
            }
            if(explicitRefresh&&!e.isHour)out=newTtsRevisionPath(item);
            if(!explicitRefresh&&!e.isHour&&ttsRetryAfter_.value(id)>now)continue;''',
'''                // Preserve the old trio, but never freeze an invalid occurrence.
                // A new immutable revision is staged and published only after validation.
                if(ttsRetryAfter_.value(id)>now)continue;
                if(QFileInfo(originalOut+".json").exists()||QFileInfo(originalOut).exists()){
                    ttsLastError_.insert(id,ttsValidationIssue(item,false));
                    out=newTtsRevisionPath(item);
                    // Bound automatic recovery attempts, even if publication fails.
                    ttsRetryAfter_.insert(id,now.addSecs(900));
                }
            }
            if(explicitRefresh&&!e.isHour)out=newTtsRevisionPath(item);
            if(!explicitRefresh&&!e.isHour&&out==originalOut&&ttsRetryAfter_.value(id)>now)continue;'''),
('    if(ttsRetryAfter_.value(id)>now && !manual)continue;',
 '    if(out==originalOut && ttsRetryAfter_.value(id)>now && !manual)continue;'),
('''            QString currentTimeForSpeech=QTime(block.minuteOfDay/60,block.minuteOfDay%60).toString("HH:mm");
            if(!e.isHour && !explicitRefresh &&
               previousJob.value("dataReferencia").toString()==date.toString("yyyy-MM-dd") &&
               previousJob.value("commandId").toString()==e.id){
                const QString cached=previousJob.value("context").toObject()
                    .value("HORA_CERTA").toString();
                if(!cached.isEmpty())currentTimeForSpeech=cached;
            }''',
'''            // Ordinary pre-produced speech uses its scheduled block plus the
            // preceding nominal durations, never the wall clock at generation.
            qint64 plannedSeconds=qint64(block.minuteOfDay)*60;
            for(std::size_t k=0;k<index;++k)
                plannedSeconds+=qMax(0,block.items[k].durationSeconds);
            const QString currentTimeForSpeech=QTime(0,0).addSecs(int(plannedSeconds%86400)).toString("HH:mm");'''),
('            context["HORA_PROGRAMADA"]=QTime(block.minuteOfDay/60,block.minuteOfDay%60).toString("HH:mm");',
 '            context["HORA_PROGRAMADA"]=currentTimeForSpeech;'),
('''            context["MUSICA_ANTERIOR"]=previousMusic;
            context["PROXIMA_MUSICA"]=nextMusic;''',
'''            // Music-only context relative to this occurrence and its civil day.
            // Before/after are scheduled order, NOT a claim of actual playback.
            QStringList beforeMusic,afterMusic,blockBefore,blockAfter;
            QStringList rankMusic;
            bool reached=false,insideRank=false;
            int rankAnchors=0,firstHalf=0;
            QString normalizedProgram=e.programName;
            normalizedProgram.remove(' ');
            const bool top10=normalizedProgram.compare("TOP10",Qt::CaseInsensitive)==0;
            for(const auto& dayBlock:timeline_.blocks()){
                if(dayBlock.date!=block.date)continue;
                for(const auto& candidate:dayBlock.items){
                    if(candidate.id==item.id)reached=true;
                    if(top10 && candidate.type==ItemType::Tts){
                        TtsShortcuts::Entry other;
                        if(ttsShortcuts_->byCode(toQt(candidate.code),other)&&
                           other.programName.compare(e.programName,Qt::CaseInsensitive)==0){
                            ++rankAnchors;
                            if(rankAnchors==2)firstHalf=int(rankMusic.size());
                            insideRank=rankAnchors<4;
                        }
                    }
                    if(candidate.type!=ItemType::Music||candidate.title.empty()||
                       candidate.path.empty()||!QFileInfo(toQt(candidate.path)).isFile())continue;
                    const QString name=toQt(candidate.title);
                    if(reached){
                        if(afterMusic.size()<25)afterMusic<<name;
                        if(dayBlock.id==block.id)blockAfter<<name;
                    }else{
                        beforeMusic<<name;
                        if(beforeMusic.size()>25)beforeMusic.removeFirst();
                        if(dayBlock.id==block.id)blockBefore<<name;
                    }
                    if(insideRank && rankMusic.size()<11)rankMusic<<name;
                }
            }
            previousMusic=beforeMusic.isEmpty()?QString{}:beforeMusic.last();
            nextMusic=afterMusic.isEmpty()?QString{}:afterMusic.first();
            context["MUSICA_ANTERIOR"]=previousMusic;
            context["PROXIMA_MUSICA"]=nextMusic;
            context["ULTIMAS_MUSICAS_LISTA"]=QJsonArray::fromStringList(beforeMusic);
            context["PROXIMAS_MUSICAS_LISTA"]=QJsonArray::fromStringList(afterMusic);
            context["MUSICAS_ANTERIORES_BLOCO"]=blockBefore.join(" | ");
            context["MUSICAS_PROXIMO_BLOCO"]=blockAfter.join(" | ");
            if(top10 && rankAnchors==4 && firstHalf==5 && rankMusic.size()==10){
                QStringList positions;
                for(int k=0;k<10;++k)positions<<QString::number(10-k)+" - "+rankMusic.at(k);
                context["TOP10_RANKING"]=positions.join(" | ");
                context["TOP10_10_A_6"]=positions.mid(0,5).join(" | ");
                context["TOP10_5_A_1"]=positions.mid(5,5).join(" | ");
                context["TOP10_CAMPEA"]=rankMusic.last();
            }'''),
('''                if(!refrainCommand.present){context["MUSICA_ANTERIOR"]="";context["PROXIMA_MUSICA"]="";}''',
'''                if(!refrainCommand.present){context["MUSICA_ANTERIOR"]="";context["PROXIMA_MUSICA"]="";}
                for(const auto& key:{"ULTIMAS_MUSICAS_LISTA","PROXIMAS_MUSICAS_LISTA",
                    "MUSICAS_ANTERIORES_BLOCO","MUSICAS_PROXIMO_BLOCO","TOP10_RANKING",
                    "TOP10_10_A_6","TOP10_5_A_1","TOP10_CAMPEA"})context.remove(key);'''),
('''                    context[key]=(reuse&&!oldValue.isEmpty() && (ttsWorker_->running(id)||ttsItemReady(item)))?oldValue:currentWeather.value(key).toString();''',
'''                    // Today's observation is not tomorrow's forecast. Omit
                    // rather than announce stale temperature on a future day.
                    context[key]=date==now.date()?
                        ((reuse&&!oldValue.isEmpty() && (ttsWorker_->running(id)||ttsItemReady(item)))?oldValue:currentWeather.value(key).toString()):
                        QString{};''')
])

edit("src/ui/tts_production/batch_tts.cpp",[
('    const QString manualText=cmd.value("textoManual").toString().trimmed();',
 '    QString manualText=cmd.value("textoManual").toString().trimmed();'),
('''    const QString date=job.value("dataReferencia").toString();
    if(!catarina::ttspolicy::canGenerateContent(''',
'''    const QString date=job.value("dataReferencia").toString();
    // A stale daily manual text must not mask a valid generation prompt.
    if(!hour && job.value("validadeAudio").toString("diario")!="permanente" &&
       cmd.value("dataTexto").toString()!=date && !manualText.isEmpty()){
        if(hasPrompt)manualText.clear();
        else{err<<"Texto manual de outra data; atualize ou forneca um prompt."<<Qt::endl;return 18;}
    }
    if(!catarina::ttspolicy::canGenerateContent('''),
('''    const QStringList names={"HORA_CERTA","HORA_PROGRAMADA","DATA_ATUAL","PROXIMA_MUSICA","MUSICA_ANTERIOR","PROGRAMA"};''',
r'''    static const QRegularExpression musicalList(R"(\{(ULTIMAS_MUSICAS|PROXIMAS_MUSICAS)(?:\((\d{1,2})\))?\})",QRegularExpression::CaseInsensitiveOption);
    for(;;){
        const auto match=musicalList.match(text);
        if(!match.hasMatch())break;
        const QString name=match.captured(1).toUpper();
        const int count=qBound(1,match.captured(2).isEmpty()?5:match.captured(2).toInt(),25);
        const auto list=c.value(name+"_LISTA").toArray();
        const int size=int(list.size());
        const int first=name=="ULTIMAS_MUSICAS"?qMax(0,size-count):0;
        const int last=name=="ULTIMAS_MUSICAS"?size:qMin(size,count);
        QStringList items;
        for(int i=first;i<last;++i)items<<list.at(i).toString();
        text.replace(match.capturedStart(),match.capturedLength(),items.isEmpty()?QString("informacao musical indisponivel"):items.join(" | "));
    }
    const QStringList names={"HORA_CERTA","HORA_PROGRAMADA","DATA_ATUAL","PROXIMA_MUSICA","MUSICA_ANTERIOR","PROGRAMA",
        "MUSICAS_ANTERIORES_BLOCO","MUSICAS_PROXIMO_BLOCO","TOP10_RANKING","TOP10_10_A_6","TOP10_5_A_1","TOP10_CAMPEA"};'''),
('''            else if(n=="MUSICA_ANTERIOR")repl="a musica anterior";''',
'''            else if(n=="MUSICA_ANTERIOR")repl="a musica anterior";
            else repl="informacao musical indisponivel";'''),
('''        prompt+="Nao invente noticias, temperaturas, artistas, musicas ou horarios. Se faltar informacao, responda: DADOS ATUALIZADOS NECESSARIOS.";''',
r'''        prompt+="\nContexto musical confirmado da GRADE programada (nao e historico comprovado): ";
        const QString commandName=cmd.value("nome").toString().toUpper();
        QString rankKey;
        if(commandName.contains("FECHA")&&commandName.contains("1"))rankKey="TOP10_10_A_6";
        else if(commandName.contains("ENCERR"))rankKey="TOP10_5_A_1";
        if(!rankKey.isEmpty()&&!context.value(rankKey).toString().isEmpty())
            prompt+=context.value(rankKey).toString()+"\n";
        prompt+="Musica anterior: "+context.value("MUSICA_ANTERIOR").toString()+"\n";
        prompt+="Proxima musica: "+context.value("PROXIMA_MUSICA").toString()+"\n";
        prompt+="Use apenas dados confirmados. Para locucao musical, omita dados opcionais ausentes e faca uma transicao natural; "
                "nao recuse a fala inteira por falta de nomes. As datas e horas do exemplo NAO sao dados desta edicao. "
                "Hora de uma locucao preproduzida e apenas prevista: se houver incerteza, omita. "
                "Nao invente noticias, temperaturas, artistas, musicas ou horarios. "
                "Se a pauta factual essencial (noticia, saude, alerta) nao tiver dados suficientes, responda: DADOS ATUALIZADOS NECESSARIOS.";''')
])
edit("src/ui/tts_production/tts_production.cpp",[
('''        for(const auto& future:{"ULTIMAS_MUSICAS","NOTICIAS_ATUAIS","DROPS_ATUAIS"}){''',
'''        for(const auto& future:{"NOTICIAS_ATUAIS","DROPS_ATUAIS"}){'''),
('''        menu->addSeparator();section("AINDA NAO DISPONIVEIS AUTOMATICAMENTE");''',
'''        menu->addSeparator();section("CONTEXTO MUSICAL DA GRADE");
        add("ULTIMAS_MUSICAS","ultimas cinco musicas programadas antes da fala");
        add("ULTIMAS_MUSICAS(10)","ultimas dez musicas programadas antes da fala");
        add("PROXIMAS_MUSICAS","proximas cinco musicas programadas");
        add("PROXIMAS_MUSICAS(10)","proximas dez musicas programadas");
        add("MUSICAS_ANTERIORES_BLOCO","musicas anteriores no bloco");
        add("MUSICAS_PROXIMO_BLOCO","musicas seguintes no bloco");
        add("TOP10_RANKING","ranking quando houver quatro falas e dez musicas");
        add("TOP10_10_A_6","decima a sexta");
        add("TOP10_5_A_1","quinta a primeira");
        add("TOP10_CAMPEA","primeira colocada");
        menu->addSeparator();section("AINDA NAO DISPONIVEIS AUTOMATICAMENTE");''')
])
for rel in ("CMakeLists.txt","src/ui/main.cpp","src/ui/mainwindow.cpp","src/ui/performance_monitor_dialog.hpp","src/ui/txtpreviewdialog.cpp","src/ui/acervodialog.cpp"):
    p=root/rel
    if p.is_file():p.write_text(p.read_text(encoding="utf-8").replace("1.0.12","1.0.13"),encoding="utf-8")
print("Patch 1.0.13 TTS recuperacao e contexto musical aplicado.")
