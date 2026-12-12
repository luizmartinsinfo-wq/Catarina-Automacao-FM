#pragma once
// Operational mix transport, initially opt-in over local IPC.
// Reuses the existing AirMixSession rather than a second mix algorithm.
// A batch does not own GRADE/MAPA scheduling, FIXO, TTS generation or BG.
#include "airmixsession.hpp"
#include "fixed_fade.hpp"
#include "fixed_schedule.hpp"
#include "fixojournal.hpp"
#include "motor_prepared_tts.hpp"
#include "operational_window.hpp"
#include "motor_clock_bank.hpp"
#include "tts_worker.hpp"
#include <QFutureWatcher>
#include <QtConcurrent/QtConcurrentRun>
#include "stream_host.hpp"
#include "programbackground.hpp"
#include "studiovu.hpp"
#include <QDateTime>
#include <QAudioDevice>
#include <QCoreApplication>
#include <QDate>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QMediaDevices>
#include <QSet>
#include <QHash>
#include <QUuid>
#include <QTimer>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>

class MotorMixHost final {
    // Reuse the PCM analyzer in the process which actually owns the AR decks.
    AirVuAnalyzer arMeter_{nullptr};
    AirMixSession mix;
    MotorStreamHost stream;
    ProgramBackground background;
    QAudioDevice audioRoute_;
    QHash<QString,catarina::radio::Program> backgrounds_;
    QHash<QString,QString> voiceFiles_;
    QString lastVoice_;
    void beginIntro(const QString& id){
        if(backgrounds_.contains(id))background.startIntro(id,backgrounds_.value(id),voiceFiles_.value(id),audioRoute_);
    }
    QJsonArray events;
    qint64 sequence=0, sessionStartSequence_=0;
    QString lastError, day, recoveredId, sessionId_, sessionRoute_;
    QString rolloverDrainDate_;
    QString restartGrant_,restartOperator_,restartSession_;
    QElapsedTimer restartGrantAge_;
    qint64 recoveredOffset=0;
    QTimer fixedClock_;
    QString rigidSlot_,rigidBlock_;
    qint64 rigidDeadline_=0;
    QJsonObject rigidStream_,streamNext_;
    bool waitingRigidStream_=false;
    QString lastCueId_;
    QJsonObject clockPlan_,activeClockPlan_;
    TtsWorker ttsWorker_;
    qint64 nextTtsPoll_=0;
    QHash<QString,qint64> ttsAttempt_;
    void prepareTts(const QJsonObject& plan){
        const auto id=plan.value("id").toString(),path=plan.value("ttsPath").toString(),
            code=plan.value("command").toString(),signature=plan.value("ttsSignature").toString();
        if(QFileInfo::exists(path)||QFileInfo::exists(path+".json")||ttsWorker_.running(id)||
           ttsWorker_.runningCount()>=2||
           !catarina::motor_tts::jobMatches(path,id,code,today(),signature))return;
        const auto now=QDateTime::currentMSecsSinceEpoch();
        if(ttsAttempt_.value(id)>now)return;
        if(ttsAttempt_.size()>256)ttsAttempt_.clear();
        ttsAttempt_.insert(id,now+60000);
        const auto exe=catarina::motor_tts::generatorExecutable(QCoreApplication::applicationDirPath());
        if(exe.isEmpty()){
            event("tts_generation_failed",id,"Executavel TTS 1.0.17 ausente");return;
        }
        ttsWorker_.start(exe,path+".job.json",id,[this,id](bool ok,QString){
            event(ok?"tts_generated":"tts_generation_failed",id);
            if(!ok)ttsAttempt_.insert(id,QDateTime::currentMSecsSinceEpoch()+60000);
        });
    }
    QString clockId_,clockBankKey_,previousClockVoice_,previousClockPhrase_;
    std::shared_ptr<catarina::motor_clock::Bank> clockBank_;
    void clearClock(){clockPlan_={};activeClockPlan_={};clockId_.clear();}
    void prepareClockBank(const QJsonObject& plan){
        const auto registry=plan.value("registry").toString(),catalog=plan.value("catalog").toString(),markers=plan.value("markers").toString();
        QString key;
        for(const auto& path:{registry,catalog,markers}){
            const QFileInfo file(path);
            key+=path+"|"+QString::number(file.lastModified().toMSecsSinceEpoch())+"|"+QString::number(file.size())+";";
        }
        if(key==clockBankKey_)return;
        clockBankKey_=key;clockBank_.reset();
        auto* watcher=new QFutureWatcher<std::shared_ptr<catarina::motor_clock::Bank>>(&fixedClock_);
        QObject::connect(watcher,&QFutureWatcherBase::finished,&fixedClock_,[this,watcher,key]{
            if(key==clockBankKey_)clockBank_=watcher->result();
            watcher->deleteLater();
        });
        watcher->setFuture(QtConcurrent::run([registry,catalog,markers]{return catarina::motor_clock::load(registry,catalog,markers);}));
    }
    qint64 flexNominal_=0,flexDeadline_=0;
    QString flexSlot_,flexBlock_;
    QJsonObject flexAudio_;
    bool flexDraining_=false;
    double flexBaseVolume_=1.0;
    double commandedVolume_=1.0,rigidBaseVolume_=1.0;
    void setOutputVolume(double volume){if(stream.active())stream.setMaster(volume);else mix.setMasterVolume(volume);background.setMaster(volume);}
    void clearRigidGuard(){
        rigidSlot_.clear();rigidBlock_.clear();rigidDeadline_=0;rigidStream_={};waitingRigidStream_=false;
        setOutputVolume(commandedVolume_);
    }
    void clearFlexGuard(){
        flexSlot_.clear();flexBlock_.clear();flexNominal_=0;flexDeadline_=0;
        flexAudio_={};flexDraining_=false;
        setOutputVolume(commandedVolume_);
    }
    void tickRigidGuard(){
        if(!active()||mix.paused())return;
        if(day!=today()){
            const bool waiting=waitingRigidStream_;clearRigidGuard();clearFlexGuard();
            if(waiting)event("complete");
            return;
        }
        const auto now=QDateTime::currentMSecsSinceEpoch();
        double cap=commandedVolume_;
        if(rigidDeadline_>0)
            cap=std::min(cap,rigidBaseVolume_*catarina::fixedfade::gain(rigidDeadline_-now));
        if(flexDeadline_>0&&now>=flexNominal_)
            cap=std::min(cap,flexBaseVolume_*catarina::fixedfade::gain(flexDeadline_-now));
        setOutputVolume(cap);
        const bool rigidDue=rigidDeadline_>0&&now>=rigidDeadline_;
        const bool flexDue=flexDeadline_>0&&now>=flexDeadline_;
        if(!rigidDue&&!flexDue){
            // At the nominal time, finish only decks already on air.
            // Keep the scheduler's prepared future separate from this mix.
            if(!flexAudio_.isEmpty()&&flexNominal_>0&&now>=flexNominal_&&!flexDraining_&&mix.active()&&clockId_.isEmpty()){
                flexDraining_=true;clearReserve();QString why;
                if(!mix.refreshFuture(why))event("prefetch_warning",{},why);
                event("fixed_flex_wait",flexBlock_,flexSlot_);
            }
            return;
        }
        // A rigid appointment wins if both are due. Natural flexible
        // completion remains an existing scheduler callback.
        const auto slot=rigidDue?rigidSlot_:flexSlot_;
        const auto block=rigidDue?rigidBlock_:flexBlock_;
        if(rigidDue&&rigidStream_.contains("audio")){
            dispatchFixedAudio(rigidStream_,slot,block,now);
            return;
        }
        if(!rigidDue&&flexDue&&!flexAudio_.isEmpty()){
            dispatchFixedAudio(flexAudio_,slot,block,now,true,false);
            return;
        }
        if(rigidDue&&!rigidStream_.isEmpty()){
            // A complete, explicitly armed stream target. The motor owns
            // the clock and reserves the shared slot BEFORE cutting output.
            const auto plan=rigidStream_;
            const auto begin=rigidDeadline_,end=plan.value("end").toInteger();
            const auto id=plan.value("id").toString();
            const QUrl url(plan.value("url").toString(),QUrl::StrictMode);
            const auto dev=findDevice(QByteArray::fromBase64(sessionRoute_.toLatin1()));
            const double volume=rigidBaseVolume_;
            QString why;std::set<std::string> reservedSlots;
            if(dev.isNull()||end<=now||!FixoJournal::reserve(plan.value("journal").toString(),
                    slot,block,"MOTOR_FIXO_STREAM",reservedSlots,why)){
                // Keep the old audio audible if the reservation or route
                // cannot be verified; do not perform an unjournaled cut.
                const bool waiting=waitingRigidStream_;
                commandedVolume_=volume;clearRigidGuard();clearFlexGuard();
                event("fixed_stream_rejected",block,why.isEmpty()?QString("invalid route or expired stream"):why);
                if(waiting)event("complete");
                return;
            }
            clearClock();clearReserve();mix.stop();stream.stop();background.stopAll();streamNext_={};
            backgrounds_.clear();voiceFiles_.clear();lastVoice_.clear();intros.clear();preparedTts_.clear();acceptedIds.clear();
            recoveredId.clear();recoveredOffset=0;commandedVolume_=volume;
            clearRigidGuard();clearFlexGuard();
            if(!stream.start(id,url,dev,begin,end,volume)){
                lastError="FIXO reservado; streaming nao iniciou";
                event("failure",id,lastError);return;
            }
            // Preserve the same exclusive session; controller adopts
            // this event rather than opening the same stream again.
            streamNext_=plan.value("next").toObject();
            event("fixed_stream_started",block,slot,{{"streamId",id}});
            return;
        }
        clearClock();clearReserve();mix.stop();stream.stop();background.stopAll();streamNext_={};clearRigidGuard();clearFlexGuard();
        event(rigidDue?"fixed_due":"fixed_flex_limit",block,slot);
    }
    QSet<QString> acceptedIds;
    QHash<QString,QJsonObject> preparedTts_;
    QHash<QString,int> intros;
    struct Batch {
        std::vector<catarina::Item> items;
        std::vector<catarina::mix::Profile> profiles;
        std::vector<std::optional<catarina::AudioMarkers>> markers;
        std::vector<std::string> blocks;
        QHash<QString,int> intros;
        QHash<QString,QJsonObject> ttsProofs;
        QHash<QString,catarina::radio::Program> backgrounds;
        QHash<QString,QString> voiceFiles;
    };
    // A small, validated future reserve is data only. The real mixer opens
    // the next decoder on demand, so GUI stalls do not require opening eight
    // simultaneous decoders. Do not cross caller-supplied operational barriers.
    Batch reserve_;
    void clearReserve(){reserve_=Batch{};}
    bool refillFromReserve(const std::string& tail){
        if(day!=today()||!mix.active()||reserve_.items.empty())return false;
        const auto at=std::find_if(reserve_.items.begin(),reserve_.items.end(),
            [&](const auto& item){return item.id==tail;});
        if(at==reserve_.items.end()||at+1==reserve_.items.end())return false;
        const auto n=std::size_t(at-reserve_.items.begin()+1);
        QString why;
        if(mix.append({reserve_.items[n]},{reserve_.profiles[n]},{reserve_.markers[n]},{reserve_.blocks[n]},why)){
            event("reserve_prefetch",QString::fromStdString(reserve_.items[n].id));return true;
        }
        event("prefetch_warning",{},why);clearReserve();return false;
    }
    static QString today(){return QDate::currentDate().toString(Qt::ISODate);}
    static QJsonObject reject(const QString& why){return {{"ok",false},{"error",why}};}
    static QAudioDevice findDevice(const QByteArray& id){
        for(const auto& d:QMediaDevices::audioOutputs())if(!id.isEmpty()&&d.id()==id)return d;
        return {};
    }
    void event(const QString& type,const QString& id={},const QString& detail={},const QJsonObject& extra={}){
        QJsonObject e=extra;e.insert("seq",++sequence);e.insert("type",type);e.insert("id",id);e.insert("detail",detail);
        events.append(e);
        while(events.size()>512)events.removeFirst();
    }
    static bool integer(const QJsonObject& o,const char* key,qint64& n,qint64 lo,qint64 hi){
        const auto v=o.value(QLatin1String(key));
        if(!v.isDouble())return false;
        const auto x=v.toDouble();
        if(!std::isfinite(x)||x<double(lo)||x>double(hi)||std::floor(x)!=x)return false;
        n=static_cast<qint64>(x);return true;
    }
    static bool parse(const QJsonObject& request,Batch& out,QString& why){
        if(request.value("date").toString()!=today()){why="batch must be dated today";return false;}
        const auto a=request.value("items").toArray();
        const auto limit=request.value("extendedReserve").toBool()?qsizetype(catarina::mix::operationalReserveLimit):qsizetype(8);
        if(a.isEmpty()||a.size()>limit){why="batch exceeds descriptor reserve";return false;}
        QSet<QString> ids;
        for(const auto& v:a){
            if(!v.isObject()){why="invalid batch item";return false;}
            const auto o=v.toObject();
            const auto id=o.value("id").toString(), path=o.value("path").toString(), block=o.value("block").toString();
            qint64 type=-1;
            if(id.isEmpty()||id.size()>512||ids.contains(id)||block.isEmpty()||block.size()>512||
               path.size()>32768||!QDir::isAbsolutePath(path)||
               !integer(o,"type",type,0,7)||type==4||type==5){
                why="invalid or unsupported occurrence";return false;
            }
            const QFileInfo info(path);
            if(!info.isFile()||!info.isReadable()){why="audio unavailable: "+path;return false;}
            if(!o.value("profile").isObject()){why="explicit mix profile required";return false;}
            const auto p=o.value("profile").toObject();
            qint64 style,overlap,duck,fadeIn,fadeOut;
            if(!integer(p,"style",style,0,3)||!integer(p,"overlapMs",overlap,0,3600000)||
               !integer(p,"duckDb",duck,0,36)||!integer(p,"fadeInMs",fadeIn,0,3600000)||
               !integer(p,"fadeOutMs",fadeOut,0,3600000)||!p.value("protectSpeech").isBool()){
                why="invalid mix profile";return false;
            }
            catarina::mix::Profile profile{static_cast<catarina::mix::Style>(style),overlap,
                static_cast<int>(duck),fadeIn,fadeOut,p.value("protectSpeech").toBool()};
            std::string error;
            if(!catarina::mix::validProfile(profile,error)){why=QString::fromStdString(error);return false;}
            std::optional<catarina::AudioMarkers> marker;
            if(o.contains("markers")&&!o.value("markers").isNull()){
                if(!o.value("markers").isObject()){why="invalid markers";return false;}
                const auto m=o.value("markers").toObject();
                catarina::AudioMarkers x;
                x.recordId=m.value("recordId").toString().toStdString();
                qint64 start;
                if(!integer(m,"usefulStartMs",start,0,86400000)){why="invalid useful start";return false;}
                x.usefulStartMs=start;
                const auto readOptional=[&](const char* key,std::optional<std::int64_t>& target){
                    if(!m.contains(QLatin1String(key))||m.value(QLatin1String(key)).isNull())return true;
                    qint64 t;if(!integer(m,key,t,0,86400000))return false;target=t;return true;
                };
                if(!readOptional("usefulEndMs",x.usefulEndMs)||!readOptional("mixPointMs",x.mixPointMs)||
                   !readOptional("mixInDurationMs",x.mixInDurationMs)||!readOptional("introEndMs",x.introEndMs)||
                   !catarina::validateMarkers(x,std::nullopt,error)){
                    why=error.empty()?QString("invalid markers"):QString::fromStdString(error);return false;
                }
                marker=x;
            }
            qint64 intro=-1;
            if(o.contains("introMs")&&!integer(o,"introMs",intro,-1,60000)){why="invalid voice intro";return false;}
            if(o.contains("background")){
                const auto b=o.value("background").toObject();
                const auto folder=b.value("folder").toString();
                qint64 db,duck,in,outro,attack,release,pause;
                if(folder.isEmpty()||!QDir::isAbsolutePath(folder)||folder.size()>32768||
                   !integer(b,"db",db,-100,0)||!integer(b,"duck",duck,0,100)||
                   !integer(b,"intro",in,0,60000)||in!=intro||
                   !integer(b,"outro",outro,0,60000)||!integer(b,"attack",attack,1,60000)||
                   !integer(b,"release",release,1,60000)||!integer(b,"pause",pause,0,60000)||
                   !b.value("ducking").isBool()||!b.value("loop").isBool()){
                    why="invalid voice background profile";return false;
                }
                catarina::radio::Program p;
                p.bgFolder=folder.toStdString();p.bgDb=int(db);p.duckDb=int(duck);
                p.introMs=int(in);p.outroMs=int(outro);p.attackMs=int(attack);p.releaseMs=int(release);p.pauseMs=int(pause);
                p.ducking=b.value("ducking").toBool();p.bgLoop=b.value("loop").toBool();
                out.backgrounds.insert(id,p);out.voiceFiles.insert(id,path);
            }
            if(o.contains("ttsProof")){
                const auto p=o.value("ttsProof").toObject();
                if(type!=int(catarina::ItemType::Tts)||p.value("id").toString()!=id||
                   p.value("path").toString()!=path||p.value("code")!=o.value("code")||
                   !catarina::motor_tts::matches(p,today(),true)){
                    why="prepared TTS expired or changed";return false;
                }
                out.ttsProofs.insert(id,p);
            }
            out.intros.insert(id,int(intro));
            ids.insert(id);
            out.items.push_back({id.toStdString(),o.value("code").toString().toStdString(),
                o.value("title").toString().toStdString(),path.toStdString(),
                static_cast<catarina::ItemType>(type),0});
            out.profiles.push_back(profile);out.markers.push_back(marker);out.blocks.push_back(block.toStdString());
        }
        return true;
    }
    bool validateStreamNext(const QJsonObject& next,const QString& streamId,Batch& batch,QString& why){
        if(next.isEmpty())return false;
        if(!parse(next,batch,why))return false;
        for(const auto& item:batch.items){
            const auto id=QString::fromStdString(item.id);
            if(id==streamId||batch.intros.value(id,-1)>=0||
               (item.type!=catarina::ItemType::Music&&item.type!=catarina::ItemType::Vinheta&&item.type!=catarina::ItemType::Commercial&&
                !(item.type==catarina::ItemType::Tts&&batch.ttsProofs.contains(id)))){
                why="unsafe stream successor";return false;
            }
        }
        // The event contains descriptors rather than audio/profile data.
        return true;
    }
    void dispatchFixedAudio(const QJsonObject& prepared,QString slot,QString block,qint64 now,
                            bool flexible=false,bool audioFinished=false){
        const auto plan=prepared;
        Batch batch;QString why;
        const auto dev=findDevice(QByteArray::fromBase64(sessionRoute_.toLatin1()));
        const double volume=flexible?flexBaseVolume_:rigidBaseVolume_;
        std::set<std::string> reservedSlots;
        const bool timeValid=flexible?(flexNominal_>0&&now>=flexNominal_&&
            (audioFinished||(flexDeadline_>0&&now>=flexDeadline_&&now<=flexDeadline_+5000))):
            (rigidDeadline_>0&&now>=rigidDeadline_&&now<=rigidDeadline_+5000);
        if(dev.isNull()||!timeValid||
           !validateStreamNext(plan.value("audio").toObject(),QString(),batch,why)||
           batch.blocks.empty()||QString::fromStdString(batch.blocks.front())!=block||
           !FixoJournal::reserve(plan.value("journal").toString(),slot,block,"MOTOR_FIXO_AUDIO",reservedSlots,why)){
            const bool waiting=waitingRigidStream_;
            commandedVolume_=volume;clearRigidGuard();clearFlexGuard();
            event("fixed_stream_rejected",block,why.isEmpty()?QString("invalid fixed audio or output"):why);
            if(waiting||audioFinished)event("complete");
            return;
        }
        clearClock();clearReserve();mix.stop();stream.stop();background.stopAll();streamNext_={};
        backgrounds_.clear();voiceFiles_.clear();lastVoice_.clear();intros=batch.intros;preparedTts_=batch.ttsProofs;acceptedIds.clear();
        recoveredId.clear();recoveredOffset=0;lastCueId_.clear();lastError.clear();
        audioRoute_=dev;commandedVolume_=volume;
        clearRigidGuard();clearFlexGuard();
        QJsonArray live;
        for(std::size_t i=0;i<batch.items.size();++i){
            const auto& item=batch.items[i];const auto id=QString::fromStdString(item.id);
            acceptedIds.insert(id);
            live.append(QJsonObject{{"id",id},{"code",QString::fromStdString(item.code)},
                {"title",QString::fromStdString(item.title)},{"path",QString::fromStdString(item.path)},
                {"type",int(item.type)},{"block",QString::fromStdString(batch.blocks[i])}});
        }
        if(batch.items.size()>2){reserve_=batch;batch.items.resize(2);batch.profiles.resize(2);batch.markers.resize(2);batch.blocks.resize(2);}
        sessionStartSequence_=sequence;
        event("fixed_audio_started",block,slot,{{"live",live},{"audioFinished",audioFinished}});
        if(!mix.start(batch.items,batch.profiles,dev,volume,batch.markers,batch.blocks,why)){
            clearReserve();mix.stop();acceptedIds.clear();lastError=why.isEmpty()?QString("fixed audio failed to start"):why;
            event("failure",{},lastError);
        }
    }
    bool resumeAfterStream(const QString& streamId,bool clock=false){
        const auto plan=streamNext_;streamNext_={};
        const auto now=QDateTime::currentMSecsSinceEpoch();
        if(plan.isEmpty()||day!=today()||
           (rigidDeadline_>0&&now>=rigidDeadline_)||
           (flexNominal_>0&&now>=flexNominal_))return false;
        Batch batch;QString why;
        const auto dev=findDevice(QByteArray::fromBase64(sessionRoute_.toLatin1()));
        if(dev.isNull()||!validateStreamNext(plan,streamId,batch,why)){
            event("prefetch_warning",{},why.isEmpty()?QString("stream successor unavailable"):why);return false;
        }
        background.stopAll();backgrounds_.clear();voiceFiles_.clear();lastVoice_.clear();
        acceptedIds.clear();intros=batch.intros;preparedTts_=batch.ttsProofs;audioRoute_=dev;
        recoveredId.clear();recoveredOffset=0;lastCueId_.clear();lastError.clear();clearReserve();
        QJsonArray live;
        for(std::size_t i=0;i<batch.items.size();++i){
            const auto& item=batch.items[i];const auto id=QString::fromStdString(item.id);
            acceptedIds.insert(id);
            live.append(QJsonObject{{"id",id},{"code",QString::fromStdString(item.code)},
                {"title",QString::fromStdString(item.title)},{"path",QString::fromStdString(item.path)},
                {"type",int(item.type)},{"block",QString::fromStdString(batch.blocks[i])}});
        }
        if(batch.items.size()>2){reserve_=batch;batch.items.resize(2);batch.profiles.resize(2);batch.markers.resize(2);batch.blocks.resize(2);}
        // Publish the transition before start(): synchronous cue callbacks
        // must follow it in the event journal. Never request another PLAY
        // if decoder startup fails after this transition.
        sessionStartSequence_=sequence;
        event(clock?"clock_resumed":"stream_resumed",streamId,{},{{"live",live}});
        if(!mix.start(batch.items,batch.profiles,dev,commandedVolume_,batch.markers,batch.blocks,why)){
            clearReserve();mix.stop();acceptedIds.clear();lastError=why.isEmpty()?QString("stream successor failed to start"):why;
            event("failure",{},lastError);
        }
        return true;
    }
    void finishClock(){
        const auto id=clockId_;
        clockId_.clear();activeClockPlan_={};
        if(!resumeAfterStream(id,true)){clearRigidGuard();clearFlexGuard();event("complete");}
    }
    void dispatchClock(){
        const auto plan=clockPlan_;clockPlan_={};activeClockPlan_=plan;
        clockId_=plan.value("id").toString();lastCueId_=clockId_;
        streamNext_=plan.value("next").toObject();
        const auto now=QTime::currentTime();
        if(plan.contains("ttsPath")){
            const auto id=clockId_,path=plan.value("ttsPath").toString(),code=plan.value("command").toString();
            event("clock_started",id,"TTS");
            const auto p=catarina::motor_tts::proof(path,id,code,today(),true);
            if(p.isEmpty()||p.value("signature")!=plan.value("ttsSignature")||
               !catarina::motor_tts::jobMatches(path,id,code,today(),plan.value("ttsSignature").toString())){
                event("clock_skipped",id,"TTS pendente ou alterado");finishClock();return;
            }
            auto audio=plan.value("ttsAudio").toObject();
            auto items=audio.value("items").toArray();
            if(items.size()!=1){event("clock_skipped",id,"TTS sem perfil");finishClock();return;}
            auto item=items[0].toObject();item.insert("ttsProof",p);items[0]=item;audio.insert("items",items);
            Batch clips;QString why;
            const auto dev=findDevice(QByteArray::fromBase64(sessionRoute_.toLatin1()));
            if(dev.isNull()||!parse(audio,clips,why)||clips.items.size()!=1||clips.items.front().id!=id.toStdString()||
               clips.items.front().path!=path.toStdString()||clips.items.front().type!=catarina::ItemType::Tts){
                event("clock_skipped",id,"TTS indisponivel");finishClock();return;
            }
            acceptedIds.clear();acceptedIds.insert(id);preparedTts_=clips.ttsProofs;
            intros.clear();backgrounds_.clear();voiceFiles_.clear();lastVoice_.clear();clearReserve();
            audioRoute_=dev;recoveredId.clear();recoveredOffset=0;lastError.clear();
            if(!mix.start(clips.items,clips.profiles,dev,commandedVolume_,clips.markers,clips.blocks,why)&&clockId_==id){
                event("clock_skipped",id,why);finishClock();
            }
            return;
        }
        const auto bank=clockBank_;
        catarina::hora_certa::Sequence sequence;
        if(bank)sequence=catarina::hora_certa::resolveIndexed(bank->registry,bank->indexes,
            plan.value("command").toString().toStdString(),now.hour(),now.minute(),
            previousClockVoice_.toStdString(),previousClockPhrase_.toStdString());
        const auto id=clockId_;
        event("clock_started",id,now.toString("HH:mm"));
        if(!sequence.ok){
            event("clock_skipped",id,sequence.error.empty()?QString("Banco ainda indisponivel"):QString::fromStdString(sequence.error));
            finishClock();return;
        }
        const auto dev=findDevice(QByteArray::fromBase64(sessionRoute_.toLatin1()));
        Batch clips;
        for(std::size_t n=0;n<sequence.clips.size();++n){
            const auto path=catarina::motor_clock::pathString(sequence.clips[n]);
            const QFileInfo file(path);
            if(!file.isFile()||!file.isReadable()){event("clock_skipped",id,"Trecho indisponivel");finishClock();return;}
            clips.items.push_back({("HCSEG|"+id+"|"+QString::number(n)).toStdString(),"HC_SEG",
                file.fileName().toStdString(),path.toStdString(),catarina::ItemType::Other,0});
            clips.profiles.push_back({catarina::mix::Style::DryOverlap,0,0,0,0});
            const auto key=catarina::motor_clock::markerKey(path);
            clips.markers.push_back(bank->markers.contains(key)?std::optional<catarina::AudioMarkers>{bank->markers.value(key)}:std::nullopt);
            clips.blocks.push_back(plan.value("block").toString().toStdString());
        }
        if(dev.isNull()||clips.items.empty()){event("clock_skipped",id,"Saida AR ou banco indisponivel");finishClock();return;}
        acceptedIds.clear();intros.clear();preparedTts_.clear();backgrounds_.clear();voiceFiles_.clear();lastVoice_.clear();clearReserve();
        audioRoute_=dev;recoveredId.clear();recoveredOffset=0;lastError.clear();
        for(const auto& item:clips.items)acceptedIds.insert(QString::fromStdString(item.id));
        previousClockVoice_=QString::fromStdString(sequence.voiceCode);
        previousClockPhrase_=sequence.hasIntro?catarina::motor_clock::pathString(sequence.clips.front()):QString();
        QString why;
        if(!mix.start(clips.items,clips.profiles,dev,commandedVolume_,clips.markers,clips.blocks,why)&&clockId_==id){
            event("clock_skipped",id,why);finishClock();
        }
    }
public:
    MotorMixHost(){
        const auto attach=[this](QMediaPlayer* player,QAudioOutput* output){arMeter_.attach(player,output);};
        mix.onPlayerCreated=attach;background.onPlayerCreated=attach;stream.onPlayerCreated=attach;
        arMeter_.remoteReadings=[this]{return stream.vuReadings();};
        fixedClock_.setInterval(40);fixedClock_.setTimerType(Qt::PreciseTimer);
        QObject::connect(&fixedClock_,&QTimer::timeout,&fixedClock_,[this]{
            tickRigidGuard();
            // Retry only an authorized current-day job, independently of UI
            // retransmission of an identical plan. Never block on synthesis.
            const auto pollNow=QDateTime::currentMSecsSinceEpoch();
            if(pollNow>=nextTtsPoll_){
                nextTtsPoll_=pollNow+1000;
                if(active()&&day==today()&&clockId_.isEmpty()&&clockPlan_.contains("ttsPath"))
                    prepareTts(clockPlan_);
            }
            const auto streamId=stream.id();
            const auto state=stream.tick();
            if(state==MotorStreamHost::Tick::Connected)event("stream_connected",streamId);
            else if(state==MotorStreamHost::Tick::Complete||state==MotorStreamHost::Tick::Failed){
                if(state==MotorStreamHost::Tick::Failed)event("stream_failed",streamId,stream.error());
                const auto now=QDateTime::currentMSecsSinceEpoch();
                if(day==today()&&!flexAudio_.isEmpty()&&now>=flexNominal_&&
                   (rigidDeadline_==0||now<rigidDeadline_))
                    dispatchFixedAudio(flexAudio_,flexSlot_,flexBlock_,now,true,true);
                else if(!resumeAfterStream(streamId)){clearRigidGuard();clearFlexGuard();event("complete");}
            }
        });
        fixedClock_.start();
        mix.onCue=[this](const std::string& id){
            const auto q=QString::fromStdString(id);
            if(!acceptedIds.contains(q))return false;
            if(preparedTts_.contains(q)&&!catarina::motor_tts::matches(preparedTts_.value(q),today(),false)){
                event("prefetch_warning",q,"TTS preparado alterado ou vencido; reproducao recusada");
                return false;
            }
            if(!clockId_.isEmpty())return true; // logical occurrence already emitted
            if(!lastVoice_.isEmpty()&&lastVoice_!=q)background.finishVoice(lastVoice_);
            beginIntro(q);background.startVoice(q);lastVoice_=q;
            lastCueId_=q;event("cue",q);return true;
        };
        mix.onAudioStarted=[this](const catarina::Item& item){if(clockId_.isEmpty())event("audio_started",QString::fromStdString(item.id));};
        mix.onComplete=[this]{
            clearReserve();background.stopAll();
            const auto now=QDateTime::currentMSecsSinceEpoch();
            if(day==today()&&!flexAudio_.isEmpty()&&now>=flexNominal_&&
               (rigidDeadline_==0||now<rigidDeadline_)){
                dispatchFixedAudio(flexAudio_,flexSlot_,flexBlock_,now,true,true);return;
            }
            if(!clockId_.isEmpty()){finishClock();return;}
            // Only the exact, naturally completed predecessor may wait.
            // Do not skip pending flexible appointments or another item.
            if(!rigidStream_.isEmpty()&&day==today()&&rigidDeadline_>0&&
               flexNominal_==0&&!lastCueId_.isEmpty()&&
               rigidStream_.value("after").toString()==lastCueId_&&
               rigidStream_.value("end").toInteger()>now){
                waitingRigidStream_=true;
                event("fixed_stream_wait",rigidBlock_,rigidSlot_);
                tickRigidGuard();return;
            }
            if(day==today()&&!clockPlan_.isEmpty()&&clockPlan_.value("after").toString()==lastCueId_&&
               (rigidDeadline_==0||now<rigidDeadline_)&&(flexNominal_==0||now<flexNominal_)){
                dispatchClock();return;
            }
            clockPlan_={};clearRigidGuard();clearFlexGuard();event("complete");
        };
        mix.onFailure=[this](const QString& why){
            if(!clockId_.isEmpty()){
                const auto id=clockId_;
                QTimer::singleShot(0,&fixedClock_,[this,id,why]{if(clockId_==id){event("clock_skipped",id,why);finishClock();}});
                return;
            }
            clearClock();background.stopAll();clearReserve();clearRigidGuard();clearFlexGuard();lastError=why;event("failure",{},why);
        };
        mix.onNeedMore=[this](const std::string& tail){
            if(day!=today()||flexDraining_||!clockId_.isEmpty())return;
            if(!refillFromReserve(tail))event("need_more",QString::fromStdString(tail));
        };
        mix.onQueueExtended=[this](const std::vector<std::string>& ids){
            return std::all_of(ids.begin(),ids.end(),[this](const auto& id){return acceptedIds.contains(QString::fromStdString(id));});
        };
        mix.isSequenceStillSafe=[this]{
            const auto currentDate=today();
            if(day==currentDate){rolloverDrainDate_.clear();return true;}
            if(!catarina::nextCivilDay(day.toStdString(),currentDate.toStdString()))return false;
            if(rolloverDrainDate_==currentDate)return true;
            // At midnight keep only decks already started, including overlap.
            // Never refill a prior-day reserve. The ordinary complete event
            // returns control to the GUI scheduler (including pending FIXO).
            if(mix.currentCueItemId().empty())return false;
            clearReserve();
            QString why;
            if(!mix.refreshFuture(why))return false;
            rolloverDrainDate_=currentDate;
            event("prefetch_warning",{},"VIRADA_DIA: audio em execucao preservado; reserva anterior liberada");
            return true;
        };
        mix.onPrefetchWarning=[this](const QString& why){event("prefetch_warning",{},why);};
        mix.onVoiceIntroMs=[this](const std::string& id){return intros.value(QString::fromStdString(id),-1);};
        mix.onVoiceIntro=[this](const std::string& id){beginIntro(QString::fromStdString(id));event("voice_intro",QString::fromStdString(id));};
        mix.onVoiceFinished=[this](const std::string& id){background.finishVoice(QString::fromStdString(id));event("voice_finished",QString::fromStdString(id));};
    }
    ~MotorMixHost(){fixedClock_.stop();background.stopAll();stream.stop();mix.stop();}
    bool active() const{return mix.active()||stream.active()||waitingRigidStream_||!clockId_.isEmpty();}
    void stop(){restartGrant_.clear();restartOperator_.clear();restartSession_.clear();restartGrantAge_.invalidate();clearClock();streamNext_={};background.stopAll();backgrounds_.clear();voiceFiles_.clear();lastVoice_.clear();clearReserve();stream.stop();mix.stop();clearRigidGuard();clearFlexGuard();acceptedIds.clear();intros.clear();preparedTts_.clear();recoveredId.clear();recoveredOffset=0;event("stop");}
    QJsonObject status(qint64 after=0) const {
        QJsonArray visible;
        for(const auto& v:events)if(v.toObject().value("seq").toInteger()>after)visible.append(v);
        const auto first=events.isEmpty()?sequence+1:events.first().toObject().value("seq").toInteger();
        const auto current=!clockId_.isEmpty()?clockId_:(stream.active()?stream.id():(waitingRigidStream_?lastCueId_:QString::fromStdString(mix.currentCueItemId())));
        const auto offset=current==recoveredId&&mix.currentDuration()>0?recoveredOffset:0;
        return {{"ok",true},{"active",active()},{"paused",mix.paused()},{"waitingFixed",waitingRigidStream_},{"clock",!clockId_.isEmpty()},{"stream",stream.active()},{"streamConnected",stream.connected()},{"streamMeters",stream.meters()},{"arVu",arMeter_.snapshot()},
            {"current",current},{"session",sessionId_},{"route",sessionRoute_},{"date",day},
            {"rigidSlot",rigidSlot_},{"rigidDeadline",rigidDeadline_},{"flexSlot",flexSlot_},{"flexDeadline",flexDeadline_},
            {"position",stream.active()?stream.position():mix.currentPosition()+offset},{"duration",stream.active()?stream.duration():mix.currentDuration()+offset},
            {"tail",!clockId_.isEmpty()?clockId_:(stream.active()?stream.id():(waitingRigidStream_?lastCueId_:QString::fromStdString(mix.lastQueuedId())))},
            {"reserveTail",reserve_.items.empty()?QString():QString::fromStdString(reserve_.items.back().id)},
            {"tailLoop",mix.lastQueuedIsLoopTrack()},{"looping",mix.loopingTrack()},
            {"file",mix.currentPlaybackFile()},
            {"nextCueMs",mix.millisecondsToNextCue()?QJsonValue(*mix.millisecondsToNextCue()):QJsonValue(QJsonValue::Null)},
            {"error",lastError},{"seq",sequence},{"eventsLost",after<first-1},{"events",visible},
            {"pid",QCoreApplication::applicationPid()}};
    }
    QJsonObject request(const QJsonObject& r,bool queueStopped){
        const auto op=r.value("op").toString();
        if(op=="mix_status")return status(r.value("after").toInteger());
        // Same Windows user only (QLocalServer::UserAccessOption).
        // One-time, short-lived grant, scoped to the live audio session.
        // A ticket or command-line username alone cannot bypass login.
        if(op=="mix_restart_grant"){
            const auto name=r.value("operator").toString();
            if(!active()||mix.paused()||sessionId_.isEmpty()||day!=today()||
               r.value("expectedSession").toString()!=sessionId_||name.isEmpty()||name.size()>256)
                return reject("Sessao de operador nao autorizada para reinicio");
            restartGrant_=QUuid::createUuid().toString(QUuid::WithoutBraces)+QUuid::createUuid().toString(QUuid::WithoutBraces);
            restartOperator_=name;restartSession_=sessionId_;restartGrantAge_.start();
            return {{"ok",true},{"pid",QCoreApplication::applicationPid()},{"grant",restartGrant_}};
        }
        if(op=="mix_restart_consume"){
            if(restartGrant_.isEmpty()||r.value("grant").toString()!=restartGrant_||
               !restartGrantAge_.isValid()||restartGrantAge_.elapsed()>=60000||
               !active()||day!=today()||sessionId_!=restartSession_||
               r.value("session").toString()!=restartSession_)return reject("Autorizacao de reinicio ausente ou vencida");
            const auto name=restartOperator_;
            restartGrant_.clear();restartOperator_.clear();restartSession_.clear();restartGrantAge_.invalidate();
            return {{"ok",true},{"operator",name}};
        }
        if(op=="mix_attach"){
            if(!active()||mix.paused()||sessionId_.isEmpty()||day!=today()||
               r.value("session").toString()!=sessionId_||
               r.value("route").toString()!=sessionRoute_)
                return reject("live session does not match recovery checkpoint");
            const auto checkpointId=r.value("current").toString();
            if(checkpointId.isEmpty())return reject("missing recovery occurrence");
            // An exact stream or timed wait can be adopted without opening a
            // second decoder. The GUI independently proves URL/slot/identity.
            if(stream.active()||waitingRigidStream_){
                const auto id=stream.active()?stream.id():lastCueId_;
                if(id!=checkpointId)return reject("stream or waiting cursor changed");
                auto result=status(sequence);
                result.insert("live",QJsonArray{QJsonObject{{"id",id}}});
                result.insert("advance",QJsonArray{id});
                if(stream.active()){
                    result.insert("streamUrl",stream.url());
                    result.insert("streamStart",stream.startTime());
                    result.insert("streamEnd",stream.endTime());
                }else{
                    result.insert("waitingBlock",rigidBlock_);
                    result.insert("waitingAfter",rigidStream_.value("after"));
                }
                return result;
            }
            if(!clockId_.isEmpty()){
                const auto after=activeClockPlan_.value("after").toString();
                if((checkpointId!=clockId_&&checkpointId!=after)||!mix.active()||
                   activeClockPlan_.value("id").toString()!=clockId_)
                    return reject("clock occurrence changed");
                auto result=status(sequence);
                result.insert("live",QJsonArray{QJsonObject{{"id",clockId_}}});
                result.insert("advance",QJsonArray{clockId_});
                result.insert("clockAfter",after);
                result.insert("clockBlock",activeClockPlan_.value("block"));
                result.insert("clockTts",activeClockPlan_.contains("ttsPath"));
                if(activeClockPlan_.contains("ttsPath")){
                    result.insert("clockPath",activeClockPlan_.value("ttsPath"));
                    result.insert("clockCode",activeClockPlan_.value("command"));
                    result.insert("clockSignature",activeClockPlan_.value("ttsSignature"));
                }
                return result;
            }
            if(!mix.active()||mix.currentDuration()<=0)return reject("no ordinary audible mix to attach");
            const auto liveId=QString::fromStdString(mix.currentCueItemId());
            if(checkpointId.isEmpty()||liveId.isEmpty())return reject("missing recovery occurrence");
            QJsonArray advance;
            QString streamOrigin,clockOrigin;
            if(checkpointId==liveId)advance.append(liveId);
            else{
                // Prove forward movement using actual cues from this session.
                bool found=false;
                for(const auto& value:events){
                    const auto e=value.toObject();
                    if(e.value("seq").toInteger()<=sessionStartSequence_)continue;
                    const auto type=e.value("type").toString(),id=e.value("id").toString();
                    if((type=="stream_resumed"||type=="clock_resumed")&&id==checkpointId){
                        advance=QJsonArray{};found=true;
                        streamOrigin=type=="stream_resumed"?id:QString();
                        clockOrigin=type=="clock_resumed"?id:QString();
                        continue;
                    }
                    if(type=="cue"&&id==checkpointId){advance=QJsonArray{};advance.append(id);found=true;streamOrigin.clear();clockOrigin.clear();continue;}
                    if(!found)continue;
                    if(type=="stop"||type=="complete"||type=="failure"||type=="fixed_due"||type=="fixed_flex_limit"||
                       type=="stream_start"||type=="fixed_audio_started"||type=="fixed_stream_started"){
                        found=false;advance=QJsonArray{};streamOrigin.clear();clockOrigin.clear();continue;
                    }
                    if(type=="cue")advance.append(id);
                }
                const auto advanceLimit=(streamOrigin.isEmpty()&&clockOrigin.isEmpty())?qsizetype(catarina::mix::operationalReserveLimit):qsizetype(8);
                if(!found||advance.size()<((streamOrigin.isEmpty()&&clockOrigin.isEmpty())?2:1)||advance.size()>advanceLimit||advance.last().toString()!=liveId)
                    return reject("live advancement not proven");
            }
            auto items=mix.liveItems();auto blocks=mix.liveBlocks();
            if(items.empty()||items.size()!=blocks.size())return reject("invalid live snapshot");
            if(!reserve_.items.empty()){
                const auto it=std::find_if(reserve_.items.begin(),reserve_.items.end(),
                    [&](const auto& i){return i.id==items.back().id;});
                if(it==reserve_.items.end())return reject("reserve not reconciled");
                for(auto p=it+1;p!=reserve_.items.end();++p){
                    items.push_back(*p);blocks.push_back(reserve_.blocks[std::size_t(p-reserve_.items.begin())]);
                }
            }
            // Keep the existing worker and validate its exact prepared future.
            QJsonArray live;
            for(std::size_t n=0;n<items.size();++n){
                const auto& item=items[n];const auto id=QString::fromStdString(item.id);
                const int intro=intros.value(id,-1);
                if(!catarina::mix::recoverablePreparedFile(item.type,n==0,intro))
                    return reject("Ocorrencia nao reconciliavel: "+QString::fromStdString(item.title)+
                        QString(" | tipo=%1 intro=%2ms atual=%3").arg(int(item.type)).arg(intro).arg(n==0?1:0));
                if(n==0&&id!=liveId)return reject("Cursor de audio divergente");
                live.append(QJsonObject{{"id",id},{"path",QString::fromStdString(item.path)},
                    {"code",QString::fromStdString(item.code)},{"introMs",intro},
                    {"block",QString::fromStdString(blocks[n])},{"type",int(item.type)}});
            }
            if(live.size()>qsizetype(catarina::mix::operationalReserveLimit))return reject("live snapshot exceeds recovery window");
            auto result=status(sequence);result.insert("live",live);result.insert("advance",advance);
            bool audible=false;
            for(const auto& value:events){
                const auto e=value.toObject();
                if(e.value("seq").toInteger()>sessionStartSequence_&&
                   e.value("type").toString()=="audio_started"&&e.value("id").toString()==liveId)audible=true;
            }
            result.insert("audible",audible);
            if(!streamOrigin.isEmpty())result.insert("streamOrigin",streamOrigin);
            if(!clockOrigin.isEmpty())result.insert("clockOrigin",clockOrigin);
            return result;
        }
        if(r.contains("expectedSession")&&r.value("expectedSession").toString()!=sessionId_)
            return reject("stale session token");
        if(op=="mix_release_idle"){
            if(!queueStopped||active()||sessionId_.isEmpty()||
               r.value("expectedSession").toString()!=sessionId_)
                return reject("motor is not idle or session token mismatch");
            // Allow the successful acknowledgement to flush before exit.
            const auto releaseSession=sessionId_;
            QTimer::singleShot(100,QCoreApplication::instance(),[this,releaseSession]{
                if(!active()&&sessionId_==releaseSession)QCoreApplication::quit();
            });
            return status();
        }
        if(op=="mix_stop"){stop();return status();}
        if(op=="mix_stream_start"){
            if(!queueStopped||active()||r.value("date").toString()!=today())return reject("stream requires idle AR and current day");
            qint64 start=0,end=0;
            const auto dev=findDevice(QByteArray::fromBase64(r.value("route").toString().toLatin1()));
            const auto volume=r.value("volume");
            if(!integer(r,"start",start,1,9007199254740991LL)||!integer(r,"end",end,1,9007199254740991LL)||
               !volume.isDouble()||volume.toDouble()<0||volume.toDouble()>1||
               !stream.start(r.value("id").toString(),QUrl(r.value("url").toString(),QUrl::StrictMode),dev,start,end,volume.toDouble()))
                return reject("invalid stream, time window or output");
            clearClock();background.stopAll();backgrounds_.clear();voiceFiles_.clear();lastVoice_.clear();clearReserve();acceptedIds.clear();intros.clear();preparedTts_.clear();recoveredId.clear();recoveredOffset=0;lastError.clear();
            day=today();sessionStartSequence_=sequence;sessionId_=QUuid::createUuid().toString(QUuid::WithoutBraces);
            sessionRoute_=QString::fromLatin1(dev.id().toBase64());commandedVolume_=volume.toDouble();
            clearRigidGuard();clearFlexGuard();streamNext_={};
            Batch next;QString why;
            const auto plan=r.value("next").toObject();
            if(validateStreamNext(plan,stream.id(),next,why))streamNext_=plan;
            event("stream_start",stream.id());return status();
        }
        if(op=="mix_clock_plan"){
            if(!queueStopped||!active()||stream.active()||waitingRigidStream_||!clockId_.isEmpty())return reject("clock plan requires ordinary AR");
            const auto plan=r.value("plan").toObject();
            if(plan.isEmpty()){clockPlan_={};return status();}
            const auto id=plan.value("id").toString(),after=plan.value("after").toString();
            if(id.isEmpty()||id.size()>480||after.isEmpty()||after==id||!acceptedIds.contains(after)||
               plan.value("date").toString()!=today()||plan.value("block").toString().isEmpty()||
               plan.value("command").toString().isEmpty())return reject("invalid clock boundary");
            if(plan.contains("ttsPath")){
                if(!catarina::motor_tts::jobMatches(plan.value("ttsPath").toString(),id,plan.value("command").toString(),
                    today(),plan.value("ttsSignature").toString()))return reject("invalid TTS job");
                const auto items=plan.value("ttsAudio").toObject().value("items").toArray();
                if(items.size()!=1||items[0].toObject().value("id").toString()!=id||
                   items[0].toObject().value("path")!=plan.value("ttsPath"))return reject("invalid TTS descriptor");
            }else for(const auto& key:{"registry","catalog","markers"})
                if(!QDir::isAbsolutePath(plan.value(key).toString()))return reject("invalid clock catalog path");
            const auto next=plan.value("next").toObject();
            if(!next.isEmpty()){
                Batch b;QString why;if(!validateStreamNext(next,id,b,why))return reject(why);
            }
            clockPlan_=plan;
            if(plan.contains("ttsPath"))prepareTts(plan);else prepareClockBank(plan);
            return status();
        }
        if(op=="mix_clock_next"){
            if(!queueStopped||clockId_.isEmpty()||r.value("id").toString()!=clockId_)return reject("clock occurrence changed");
            const auto next=r.value("next").toObject();
            streamNext_={};
            if(!next.isEmpty()){
                Batch b;QString why;if(!validateStreamNext(next,clockId_,b,why))return reject(why);
                streamNext_=next;
            }
            return status();
        }
        if(op=="mix_stream_next"){
            if(!queueStopped||!stream.active()||r.value("id").toString()!=stream.id())return reject("stream changed");
            const auto plan=r.value("next").toObject();
            streamNext_={};
            if(!plan.isEmpty()){
                Batch next;QString why;
                if(!validateStreamNext(plan,stream.id(),next,why))return reject(why);
                streamNext_=plan;
            }
            return status();
        }
        if(stream.active()&&op!="mix_volume"&&op!="mix_flex_guard"&&op!="mix_rigid_guard")
            return reject("stream owns AR; use STOP or volume");
        if(op=="mix_validate"||op=="mix_start"||op=="mix_append"){
            Batch batch;QString why;
            if(!parse(r,batch,why))return reject(why);
            if(op=="mix_validate")return {{"ok",true},{"count",static_cast<int>(batch.items.size())}};
            if(!queueStopped)return reject("single-player queue owns audio");
            if(batch.items.size()>8&&((op=="mix_start"&&!r.value("reserve").toBool())||
               (op=="mix_append"&&r.value("manualAfterLoop").toBool())))
                return reject("extended reserve requires lazy automatic playback");
            if(op=="mix_start"){
                if(active())return reject("mix already active");
                const auto dev=findDevice(QByteArray::fromBase64(r.value("route").toString().toLatin1()));
                const auto volume=r.value("volume");
                if(dev.isNull()||!volume.isDouble()||volume.toDouble()<0||volume.toDouble()>1)
                    return reject("explicit valid route and volume required");
                qint64 offset=0,duration=0;
                if(r.contains("recoveryOffsetMs")||r.contains("recoveryDurationMs")){
                    if(!integer(r,"recoveryOffsetMs",offset,1,86400000)||
                       !integer(r,"recoveryDurationMs",duration,15000,86400000)||
                       duration-offset<15000||
                       batch.items.front().type!=catarina::ItemType::Music||
                       batch.profiles.front().protectSpeech||
                       batch.intros.value(QString::fromStdString(batch.items.front().id),-1)>=0)
                        return reject("invalid musical recovery point");
                }
                clearClock();streamNext_={};acceptedIds.clear();intros=batch.intros;preparedTts_=batch.ttsProofs;backgrounds_=batch.backgrounds;voiceFiles_=batch.voiceFiles;audioRoute_=dev;lastVoice_.clear();lastError.clear();day=today();
                commandedVolume_=volume.toDouble();clearRigidGuard();clearFlexGuard();
                lastCueId_.clear();sessionStartSequence_=sequence;
                sessionId_=QUuid::createUuid().toString(QUuid::WithoutBraces);
                sessionRoute_=QString::fromLatin1(dev.id().toBase64());
                recoveredId=offset>0?QString::fromStdString(batch.items.front().id):QString();
                recoveredOffset=offset;
                for(const auto& item:batch.items)acceptedIds.insert(QString::fromStdString(item.id));
                clearReserve();
                if(r.value("reserve").toBool()&&batch.items.size()>2){
                    // Only the current and immediate next are opened now.
                    reserve_=batch;
                    batch.items.resize(2);batch.profiles.resize(2);
                    batch.markers.resize(2);batch.blocks.resize(2);
                }
                if(!mix.start(batch.items,batch.profiles,dev,volume.toDouble(),batch.markers,batch.blocks,why,offset,duration)){
                    clearReserve();mix.stop();acceptedIds.clear();return reject(why.isEmpty()?lastError:why);
                }
                event("start");return status();
            }
            if(flexDraining_||!clockId_.isEmpty())return reject("FIXO ou Hora Certa controla a sequencia");
            if(!mix.active()||day!=today()||r.value("tail").toString()!=QString::fromStdString(mix.lastQueuedId()))
                return reject("stale or inactive mix tail");
            // AirMixSession rejects IDs already in its live snapshot. A future
            // occurrence removed by refreshFuture may be prepared again.
            QSet<QString> added;
            for(const auto& item:batch.items){
                const auto id=QString::fromStdString(item.id);
                if(!acceptedIds.contains(id))added.insert(id);
            }
            if(acceptedIds.size()+added.size()>10000)return reject("batch identity budget exceeded");
            clearReserve(); // a new explicit operational append supersedes old reserve
            acceptedIds.unite(added);
            for(auto it=batch.intros.cbegin();it!=batch.intros.cend();++it)intros.insert(it.key(),it.value());
            for(const auto& item:batch.items)preparedTts_.remove(QString::fromStdString(item.id));
            for(auto it=batch.ttsProofs.cbegin();it!=batch.ttsProofs.cend();++it)preparedTts_.insert(it.key(),it.value());
            for(auto it=batch.backgrounds.cbegin();it!=batch.backgrounds.cend();++it)backgrounds_.insert(it.key(),it.value());
            for(auto it=batch.voiceFiles.cbegin();it!=batch.voiceFiles.cend();++it)voiceFiles_.insert(it.key(),it.value());
            const bool manual=r.value("manualAfterLoop").toBool();
            if(!manual&&batch.items.size()>1){
                // Replenish the lazy reserve on every automatic extension,
                // not only the first PLAY. Open only one new decoder now.
                reserve_=batch;
                batch.items.resize(1);batch.profiles.resize(1);
                batch.markers.resize(1);batch.blocks.resize(1);
            }
            if(!mix.append(batch.items,batch.profiles,batch.markers,batch.blocks,why,manual)){
                clearReserve();
                for(const auto& id:added)acceptedIds.remove(id);
                return reject(why);
            }
            return status();
        }
        if(op=="mix_flex_guard"){
            if(!active())return reject("no active mix");
            if(r.value("clear").toBool()){clearFlexGuard();return status();}
            qint64 nominal=0,wait=0;
            const auto slot=r.value("slot").toString(),block=r.value("block").toString();
            const auto base=r.value("baseVolume");
            const auto now=QDateTime::currentDateTime();
            const auto parts=slot.split('|');
            bool minuteOk=false;
            const int minute=parts.size()==2?parts[1].toInt(&minuteOk):-1;
            if(parts.size()!=2||parts[0]!=today()||!minuteOk||minute<0||minute>=1440||
               block.isEmpty()||block.size()>512||!base.isDouble()||base.toDouble()<0||base.toDouble()>1||
               !integer(r,"nominal",nominal,1,9007199254740991LL)||!integer(r,"waitSeconds",wait,0,3600))
                return reject("invalid flexible guard");
            const QDateTime expected(now.date(),QTime(minute/60,minute%60));
            const auto deadline=wait>0?nominal+wait*1000:0;
            if(nominal!=expected.toMSecsSinceEpoch()||(deadline>0&&deadline<now.toMSecsSinceEpoch()-5000))
                return reject("stale or inconsistent flexible deadline");
            QJsonObject prepared=r.value("preparedAudio").toObject();
            if(!prepared.isEmpty()){
                Batch audio;QString why;
                const QFileInfo journal(prepared.value("journal").toString());
                if(!journal.isAbsolute()||journal.fileName()!="fixos_executados_v1.json"||
                   !QFileInfo(journal.absolutePath()).isDir()||
                   !validateStreamNext(prepared.value("audio").toObject(),QString(),audio,why)||
                   audio.blocks.empty()||QString::fromStdString(audio.blocks.front())!=block)
                    return reject("invalid flexible audio batch: "+why);
            }else if(wait==0)return reject("unlimited flexible guard requires a prepared target");
            if(flexSlot_!=slot||flexBlock_!=block)flexDraining_=false;
            flexAudio_=prepared;flexSlot_=slot;flexBlock_=block;flexNominal_=nominal;flexDeadline_=deadline;flexBaseVolume_=base.toDouble();
            return status();
        }
        if(op=="mix_rigid_guard"){
            if(!active())return reject("no active mix");
            if(r.value("clear").toBool()){
                const bool waiting=waitingRigidStream_;clearRigidGuard();
                if(waiting)event("complete");
                return status();
            }
            qint64 deadline=0;
            const auto slot=r.value("slot").toString(),block=r.value("block").toString();
            const auto base=r.value("baseVolume");
            const auto now=QDateTime::currentDateTime();
            const auto slotParts=slot.split('|');
            bool minuteOk=false;
            const int minute=slotParts.size()==2?slotParts[1].toInt(&minuteOk):-1;
            if(slotParts.size()!=2||slotParts[0]!=today()||!minuteOk||minute<0||minute>=1440||
               block.isEmpty()||block.size()>512||!base.isDouble()||base.toDouble()<0||base.toDouble()>1||
               !integer(r,"deadline",deadline,1,9007199254740991LL))
                return reject("invalid rigid guard");
            const QDateTime expected(now.date(),QTime(minute/60,minute%60));
            if(deadline!=expected.toMSecsSinceEpoch()||deadline<now.toMSecsSinceEpoch()-5000)
                return reject("stale or inconsistent rigid deadline");
            QJsonObject prepared;
            if(r.contains("preparedStream")){
                if(!r.value("preparedStream").isObject())return reject("invalid prepared stream");
                prepared=r.value("preparedStream").toObject();
                const auto id=prepared.value("id").toString(),after=prepared.value("after").toString();
                if(after.size()>512||(!after.isEmpty()&&after==id))return reject("invalid preceding occurrence");
                const QFileInfo journal(prepared.value("journal").toString());
                qint64 end=0;
                if(id.isEmpty()||id.size()>512||
                   !journal.isAbsolute()||journal.fileName()!="fixos_executados_v1.json"||
                   !QFileInfo(journal.absolutePath()).isDir()||
                   !integer(prepared,"end",end,1,9007199254740991LL)||
                   end<=deadline||end-deadline>86400000)
                    return reject("invalid prepared fixed target");
                if(prepared.contains("audio")){
                    Batch audio;QString why;
                    if(!validateStreamNext(prepared.value("audio").toObject(),QString(),audio,why)||
                       audio.blocks.empty()||QString::fromStdString(audio.blocks.front())!=block||
                       QString::fromStdString(audio.items.front().id)!=id||end!=deadline+5000)
                        return reject("invalid fixed audio batch: "+why);
                }else{
                    const QUrl url(prepared.value("url").toString(),QUrl::StrictMode);
                    if(!url.isValid()||url.host().isEmpty()||!url.userInfo().isEmpty()||
                       (url.scheme()!="http"&&url.scheme()!="https"))return reject("invalid prepared fixed stream target");
                }
            }
            if(!prepared.isEmpty()){
                const auto next=prepared.value("next").toObject();
                if(!next.isEmpty()){
                    Batch successor;QString why;
                    if(!validateStreamNext(next,prepared.value("id").toString(),successor,why))prepared.remove("next");
                }
            }
            if(waitingRigidStream_&&(slot!=rigidSlot_||block!=rigidBlock_||
                prepared.value("after").toString()!=lastCueId_||prepared!=rigidStream_)){
                clearRigidGuard();event("complete");return status();
            }
            rigidStream_=prepared;
            rigidSlot_=slot;rigidBlock_=block;rigidDeadline_=deadline;rigidBaseVolume_=base.toDouble();
            return status();
        }
        if(!active())return reject("no active mix");
        if(waitingRigidStream_&&op!="mix_volume")return reject("waiting for the scheduled FIXO; use STOP to cancel");
        if(op=="mix_pause"){mix.pause();background.setPaused(true);}
        else if(op=="mix_resume"){mix.resume();background.setPaused(false);}
        else if(op=="mix_volume"){
            const auto v=r.value("volume");if(!v.isDouble()||v.toDouble()<0||v.toDouble()>1)return reject("invalid volume");
            commandedVolume_=v.toDouble();
            if(rigidDeadline_>0)rigidBaseVolume_=commandedVolume_;
            if(flexDeadline_>0)flexBaseVolume_=commandedVolume_;
            if((rigidDeadline_>0||flexDeadline_>0)&&!mix.paused())tickRigidGuard();else setOutputVolume(commandedVolume_);
        }else if(op=="mix_next"||op=="mix_fade"){
            qint64 fade;QString why;
            if(!integer(r,"fadeMs",fade,0,10000))return reject("invalid fade");
            if(op=="mix_next"&&!clockId_.isEmpty())return reject("Hora Certa: use fade ate o proximo item");
            if(!(op=="mix_next"?mix.manualNext(int(fade),why):mix.manualFadeToBarrier(int(fade),why)))return reject(why);
        }else if(op=="mix_seek"){
            if(recoveredOffset>0&&QString::fromStdString(mix.currentCueItemId())==recoveredId)
                return reject("seek disabled during recovered cue");
            qint64 value;QString why;
            if(!integer(r,"permille",value,0,1000)||!mix.seekCurrentMusic(r.value("id").toString().toStdString(),int(value),why))
                return reject(why.isEmpty()?QString("invalid seek"):why);
        }else if(op=="mix_check_processed"){
            const bool processed=mix.checkProcessedFuture();
            auto result=status();result.insert("processed",processed);return result;
        }else if(op=="mix_refresh"){
            clockPlan_={};
            clearReserve(); // invalidate before refresh can synchronously request another deck
            QString why;if(!mix.refreshFuture(why))return reject(why);
        }else return reject("unknown mix op");
        return status();
    }
};
