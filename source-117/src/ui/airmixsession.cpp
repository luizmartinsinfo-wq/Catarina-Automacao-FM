#include "air_seek_policy.hpp"
#include "stamp_audio.hpp"
#include "airmixsession.hpp"
#include "audio_processing.hpp"
#include "operational_window.hpp"
#include "prefetch_guard.hpp"
#include "audio_clock.hpp"
#include "dry_overlap_levels.hpp"
#include "manual_transition.hpp"
#include <QAudioOutput>
#include <QFileInfo>
#include <QMediaPlayer>
#include <QPointer>
#include <utility>
#include <QUrl>
#include <algorithm>
#include <cmath>

AirMixSession::AirMixSession(QObject* parent):QObject(parent){
    tickTimer_.setParent(this);
    tickTimer_.setInterval(30);
    tickTimer_.setTimerType(Qt::PreciseTimer);
    connect(&tickTimer_,&QTimer::timeout,this,[this]{tick();});
    loadTimeout_.setParent(this);
    loadTimeout_.setSingleShot(true);
    connect(&loadTimeout_,&QTimer::timeout,this,[this]{
        if(preparing_)fail("Tempo esgotado ao preparar as duracoes da sequencia.");
    });
}
AirMixSession::~AirMixSession(){stop();}

// Remove a retired deck from the active session before any backend calls.
// Decoder signals can be emitted synchronously by stop()/setSource().
static void retireDeck(QMediaPlayer*& player,QAudioOutput*& output,QObject* receiver){
    auto* p=std::exchange(player,nullptr);
    auto* o=std::exchange(output,nullptr);
    if(p)QObject::disconnect(p,nullptr,receiver,nullptr);
    if(o)o->setVolume(0);
    if(p){
        p->stop();
        p->deleteLater();
    }
    // The player is destroyed first; both live until the event loop returns.
    if(o)o->deleteLater();
}

void AirMixSession::observeAudioStart(QMediaPlayer* player,const catarina::Item& item){
    if(!onAudioStarted)return;
    connect(player,&QMediaPlayer::playbackStateChanged,this,
        [this,player,item,reported=false](QMediaPlayer::PlaybackState state) mutable {
            if(reported || state!=QMediaPlayer::PlayingState ||
               player->error()!=QMediaPlayer::NoError || !onAudioStarted)return;
            reported=true; // pausa/retomada e loop nao sao novas execucoes
            onAudioStarted(item);
        });
}

bool AirMixSession::start(const std::vector<catarina::Item>& items,
                         const std::vector<catarina::mix::Profile>& profiles,
                         const QAudioDevice& dev,double volume,
                         const std::vector<std::optional<catarina::AudioMarkers>>& markers,
                         const std::vector<std::string>& blockIds, QString& error,
                         qint64 recoveryOffsetMs,qint64 expectedUsefulDurationMs){
    error.clear();
    if(active()){error="Outra sequencia ainda esta ativa.";return false;}
    if(items.empty()||items.size()>8||profiles.size()!=items.size()||markers.size()!=items.size()||blockIds.size()!=items.size()||dev.isNull()){
        error="Lote invalido ou placa de AR ausente.";return false;
    }
    for(const auto& item:items){
        const QFileInfo info(QString::fromStdString(item.path));
        if(!info.isFile()||!info.isReadable()){
            error="Arquivo indisponivel: "+info.filePath();return false;
        }
    }
    if(recoveryOffsetMs<0||recoveryOffsetMs>86400000||expectedUsefulDurationMs<0||
       (recoveryOffsetMs>0&&(items.front().type!=catarina::ItemType::Music||
          profiles.front().protectSpeech||expectedUsefulDurationMs-recoveryOffsetMs<15000))){
        error="Ponto de recuperacao musical invalido.";return false;
    }
    stop();
    initialRecoveryOffset_=recoveryOffsetMs;initialRecoveryDuration_=expectedUsefulDurationMs;
    snapshot_=items;profiles_=profiles;markers_=markers;blockIds_=blockIds;
    introMs_.clear();introTriggered_.clear();
    for(const auto& i:items){
        introMs_.push_back(onVoiceIntroMs?onVoiceIntroMs(i.id):-1);
        introTriggered_.push_back(false);
    }
    master_=std::clamp(volume,0.,1.);device_=dev;
    preparing_=true;
    for(std::size_t k=0;k<items.size();++k){
        auto* output=new QAudioOutput(this);
        output->setDevice(dev);
        output->setVolume(0);
        auto* player=new QMediaPlayer(this);
        player->setAudioOutput(output);
        if(onPlayerCreated)onPlayerCreated(player,output);
        observeAudioStart(player,items[k]);
        decks_.push_back({player,output,false,false,catarina::fileprefs::volumePercent(QString::fromStdString(items[k].path))});
        const QPointer<QMediaPlayer> guard(player);
        connect(player,&QMediaPlayer::durationChanged,this,[this,guard](qint64){
            if(guard&&preparing_&&sourcesReady_&&std::any_of(decks_.begin(),decks_.end(),
                [&](const auto& d){return d.player==guard.data();}))tryBegin();
        },Qt::QueuedConnection);
        connect(player,&QMediaPlayer::errorOccurred,this,[this,guard,k](QMediaPlayer::Error e,const QString& why){
            if(guard&&e!=QMediaPlayer::NoError&&active()&&std::any_of(decks_.begin(),decks_.end(),
                [&](const auto& d){return d.player==guard.data();}))
                fail(QString("Falha no deck %1: %2").arg(k+1).arg(why));
        },Qt::QueuedConnection);
    }
    sourcesReady_=false;
    for(std::size_t k=0;k<items.size();++k){
        const auto path=QString::fromStdString(items[k].path);
        const auto selected=catarina::processing::select(path,catarina::stampaudio::playbackFile(path));
        decks_[k].volumePercent=selected.volume;
        decks_[k].player->setSource(QUrl::fromLocalFile(selected.path));
    }
    sourcesReady_=true;
    loadTimeout_.start(20000);
    tryBegin();
    return active();
}
std::vector<catarina::Item> AirMixSession::liveItems() const {
    if(!active()||snapshot_.empty())return {};
    const auto first=currentCue_>=0?std::size_t(currentCue_):0;
    if(first>=snapshot_.size())return {};
    std::vector<catarina::Item> result(snapshot_.begin()+first,snapshot_.end());
    result.insert(result.end(),pendingItems_.begin(),pendingItems_.end());
    return result;
}
std::vector<std::string> AirMixSession::liveBlocks() const {
    if(!active()||blockIds_.size()!=snapshot_.size()||snapshot_.empty())return {};
    const auto first=currentCue_>=0?std::size_t(currentCue_):0;
    if(first>=blockIds_.size())return {};
    std::vector<std::string> result(blockIds_.begin()+first,blockIds_.end());
    result.insert(result.end(),pendingBlockIds_.begin(),pendingBlockIds_.end());
    return result;
}
std::string AirMixSession::lastQueuedId() const {
    return snapshot_.empty()?std::string{}:snapshot_.back().id;
}
bool AirMixSession::lastQueuedIsLoopTrack() const {
    return !snapshot_.empty()&&snapshot_.back().type==catarina::ItemType::Track;
}
bool AirMixSession::loopingTrack() const {
    return playing_ && currentCue_>=0 && static_cast<std::size_t>(currentCue_)<snapshot_.size()
        && currentCue_!=manualLeavingTrackCue_
        && snapshot_[static_cast<std::size_t>(currentCue_)].type==catarina::ItemType::Track;
}
QString AirMixSession::currentPlaybackFile()const{
    const auto i=currentCue_>=0?std::size_t(currentCue_):std::size_t(0);
    return i<decks_.size()&&decks_[i].player?decks_[i].player->source().toLocalFile():QString();
}
std::string AirMixSession::currentCueItemId() const {
    if(currentCue_>=0 && static_cast<std::size_t>(currentCue_)<snapshot_.size())
        return snapshot_[static_cast<std::size_t>(currentCue_)].id;
    return snapshot_.empty()?std::string{}:snapshot_.front().id;
}

bool AirMixSession::preparedFutureMatches(const catarina::Timeline& timeline)const{
    // No modo manual, loop ou inicializacao, manter a reconciliacao anterior.
    if(!playing_ || preparing_ || !plan_ || currentCue_<0 || manualRequested_ ||
       manualAfterLoopQueued_ || manualClockActive_ || loopingTrack() || refreshWhenReady_)
        return false;
    const auto first=static_cast<std::size_t>(currentCue_);
    if(first>=snapshot_.size() || blockIds_.size()!=snapshot_.size() ||
       pendingBlockIds_.size()!=pendingItems_.size())return false;
    std::vector<catarina::Item> items(snapshot_.begin()+first,snapshot_.end());
    std::vector<std::string> blocks(blockIds_.begin()+first,blockIds_.end());
    items.insert(items.end(),pendingItems_.begin(),pendingItems_.end());
    blocks.insert(blocks.end(),pendingBlockIds_.begin(),pendingBlockIds_.end());
    return catarina::mix::preparedFutureMatches(timeline,items,blocks);
}
bool AirMixSession::checkProcessedFuture(){
    if(!active())return true;
    if(!playing_||preparing_||paused_||!plan_||currentCue_<0||manualRequested_||
       manualAfterLoopQueued_||manualClockActive_||loopingTrack()||refreshWhenReady_)return false;
    const auto next=millisecondsToNextCue();
    if(currentRemaining()<15000||(next&&*next<15000))return false;
    auto changed=[](const auto& items,const auto& decks){
        for(std::size_t k=0;k<items.size()&&k<decks.size();++k){
            const auto& d=decks[k];if(d.started||d.finished||!d.player)continue;
            const auto path=QString::fromStdString(items[k].path);
            const auto selected=catarina::processing::select(path,catarina::stampaudio::playbackFile(path),false);
            if(d.volumePercent!=selected.volume)return true;
            if(d.player->source().toLocalFile()!=selected.path)return true;
        }
        return false;
    };
    if(!changed(snapshot_,decks_)&&!changed(pendingItems_,pendingDecks_))return true;
    QString error;return refreshFuture(error);
}
bool AirMixSession::refreshFuture(QString& error){
    error.clear();
    if(preparing_ && !playing_){
        // A faixa atual ainda esta sendo decodificada. Nao interromper a
        // abertura: assim que o primeiro deck iniciar, refazer o FUTURO.
        refreshWhenReady_=true;
        return true;
    }
    if(!playing_ || !plan_ || currentCue_<0){
        error="Nenhum audio NO AR disponivel para reconciliar.";
        return false;
    }
    // Cancela somente as leituras da fila ainda nao incorporadas.
    for(auto& deck:pendingDecks_){
        retireDeck(deck.player,deck.output,this);
    }
    pendingDecks_.clear();pendingItems_.clear();pendingProfiles_.clear();
    pendingMarkers_.clear();pendingBlockIds_.clear();pendingIntroMs_.clear();

    // Durante a sobreposicao, dois audios podem ja estar NO AR.
    // Os dois permanecem intactos; apenas os proximos nao iniciados saem.
    std::size_t retain=0;
    for(std::size_t k=0;k<decks_.size();++k)
        if(decks_[k].started)retain=k+1;
    if(retain==0){error="Nenhum deck iniciado para reconciliar.";return false;}
    for(std::size_t k=retain;k<decks_.size();++k){
        auto& deck=decks_[k];
        retireDeck(deck.player,deck.output,this);
    }
    decks_.resize(retain);snapshot_.resize(retain);profiles_.resize(retain);
    introMs_.resize(retain);introTriggered_.resize(retain);
    markers_.resize(retain);blockIds_.resize(retain);windows_.resize(retain);
    plan_->cues.resize(retain);
    plan_->cues.back().fadeOutMs=0; // a nova transicao decidira o perfil
    plan_->endMs=0;
    for(const auto& cue:plan_->cues)
        plan_->endMs=std::max(plan_->endMs,cue.startMs+cue.durationMs);
    lastPrefetchRequested_.clear();
    if(onNeedMore && !lastQueuedIsLoopTrack())onNeedMore(lastQueuedId());
    return true;
}

bool AirMixSession::append(const std::vector<catarina::Item>& items,
                const std::vector<catarina::mix::Profile>& profiles,
                const std::vector<std::optional<catarina::AudioMarkers>>& markers,
                const std::vector<std::string>& blockIds,QString& error,
                bool manualAfterLoop){
    error.clear();
    if(!playing_ || !plan_ || (lastQueuedIsLoopTrack()&&!manualAfterLoop) || !pendingItems_.empty() || items.empty() || items.size()>8 ||
       profiles.size()!=items.size() || markers.size()!=items.size() || blockIds.size()!=items.size()){
        error="Nao foi possivel reservar novos decks.";return false;
    }
    // Reserva com margem: nao repetir IDs de ocorrencias ja preparados.
    for(const auto& i:items){
        if(std::any_of(snapshot_.begin(),snapshot_.end(),[&](const auto& old){return old.id==i.id;}) ||
           !QFileInfo(QString::fromStdString(i.path)).isReadable()){
            error="Item futuro repetido ou inacessivel: "+QString::fromStdString(i.id);return false;
        }
    }
    manualAfterLoopQueued_=manualAfterLoop;
    pendingItems_=items;pendingProfiles_=profiles;pendingMarkers_=markers;pendingBlockIds_=blockIds;
    pendingIntroMs_.clear();
    for(const auto& i:items)pendingIntroMs_.push_back(onVoiceIntroMs?onVoiceIntroMs(i.id):-1);
    // O ultimo deck pode ter sido liberado. Usa a saida fixa guardada na sessao.
    for(std::size_t k=0;k<items.size();++k){
        auto* output=new QAudioOutput(this);output->setDevice(device_);output->setVolume(0);
        auto* player=new QMediaPlayer(this);player->setAudioOutput(output);
        if(onPlayerCreated)onPlayerCreated(player,output);
        observeAudioStart(player,items[k]);
        pendingDecks_.push_back({player,output,false,false,catarina::fileprefs::volumePercent(QString::fromStdString(items[k].path))});
        const QPointer<QMediaPlayer> guard(player);
        connect(player,&QMediaPlayer::durationChanged,this,[this,guard](qint64){
            if(guard&&std::any_of(pendingDecks_.begin(),pendingDecks_.end(),
                [&](const auto& d){return d.player==guard.data();}))tryExtend();
        },Qt::QueuedConnection);
        connect(player,&QMediaPlayer::errorOccurred,this,[this,guard](QMediaPlayer::Error e,const QString& why){
            if(!guard||e==QMediaPlayer::NoError)return;
            if(std::any_of(pendingDecks_.begin(),pendingDecks_.end(),
                [&](const auto& d){return d.player==guard.data();})){
                rejectPending("Pre-carga: "+why);
            }else if(active()&&std::any_of(decks_.begin(),decks_.end(),
                [&](const auto& d){return d.player==guard.data();})){
                fail("Falha no deck incorporado: "+why);
            }
        },Qt::QueuedConnection);
    }
    for(std::size_t k=0;k<items.size();++k){
        const auto path=QString::fromStdString(items[k].path);
        const auto selected=catarina::processing::select(path,catarina::stampaudio::playbackFile(path));
        pendingDecks_[k].volumePercent=selected.volume;
        pendingDecks_[k].player->setSource(QUrl::fromLocalFile(selected.path));
    }
    tryExtend();
    return true;
}

void AirMixSession::rejectPending(const QString& why){
    for(auto& d:pendingDecks_){
        retireDeck(d.player,d.output,this);
    }
    pendingDecks_.clear();pendingItems_.clear();pendingProfiles_.clear();
    pendingMarkers_.clear();pendingBlockIds_.clear();pendingIntroMs_.clear();
    manualRequested_=false;manualAfterLoopQueued_=false;
    if(onPrefetchWarning)onPrefetchWarning(why);
}

void AirMixSession::tryExtend(){
    if(!playing_ || !plan_ || pendingItems_.empty() ||
       pendingDecks_.size()!=pendingItems_.size())return;
    for(const auto& d:pendingDecks_)if(!d.player || d.player->duration()<=0)return;
    std::vector<catarina::mix::PlaybackWindow> w;w.reserve(pendingDecks_.size());
    for(std::size_t k=0;k<pendingDecks_.size();++k){
        std::string why;
        auto window=catarina::mix::playbackWindow(pendingMarkers_[k],pendingDecks_[k].player->duration(),why);
        if(!window){rejectPending("Marcador futuro invalido: "+QString::fromStdString(why));return;}
        w.push_back(*window);
        if(pendingItems_[k].type==catarina::ItemType::Track){
            const bool full=window->beginMs==0 && window->endMs==pendingDecks_[k].player->duration();
            pendingDecks_[k].player->setLoops(full?QMediaPlayer::Infinite:QMediaPlayer::Once);
        }
    }
    std::vector<catarina::mix::LabItem> data;
    // O loop e barreira somente nas transicoes AUTOMATICAS.
    // Para o PRÓXIMO manual, o plano provisório usa tipo normal; o deck
    // permanece TRILHA e será encerrado pelo fade especial.
    data.push_back({snapshot_.back().id,
        (manualAfterLoopQueued_&&snapshot_.back().type==catarina::ItemType::Track)
            ?catarina::ItemType::Other:snapshot_.back().type,
        windows_.back().durationMs,profiles_.back()});
    for(std::size_t k=0;k<pendingItems_.size();++k){
        const auto previousType=k?pendingItems_[k-1].type:snapshot_.back().type;
        const auto previousBlock=k?pendingBlockIds_[k-1]:blockIds_.back();
        const auto previousWindow=k?w[k-1]:windows_.back();
        const auto previousRule=k?pendingProfiles_[k-1]:profiles_.back();
        auto rule=catarina::mix::operationalOutgoingProfile(
            previousType,pendingItems_[k].type,previousWindow,w[k],previousRule,pendingProfiles_[k].protectSpeech);
        (void)previousBlock; // fronteira de bloco nao veta transicao sonora
        data.push_back({pendingItems_[k].id,pendingItems_[k].type,w[k].durationMs,rule});
    }
    std::string why;
    auto extra=catarina::mix::planPlaylistMix(data,false,why);
    if(!extra){rejectPending("Planejamento da proxima sequencia: "+QString::fromStdString(why));return;}
    std::vector<std::string> ids;ids.reserve(snapshot_.size()+pendingItems_.size());
    for(const auto& item:snapshot_)ids.push_back(item.id);
    for(const auto& item:pendingItems_)ids.push_back(item.id);
    const auto shift=plan_->cues.back().startMs;
    const auto t=audioTimelineTime();
    if(data[1].profile.protectSpeech){
        qint64 priorEnd=shift;for(const auto& cue:plan_->cues)priorEnd=std::max<qint64>(priorEnd,cue.startMs+cue.durationMs);
        const qint64 delta=std::max<qint64>(0,priorEnd-shift-extra->cues[1].startMs);
        for(std::size_t k=1;k<extra->cues.size();++k)extra->cues[k].startMs+=delta;
    }
    const auto plannedAt=shift+extra->cues[1].startMs;
    if(plannedAt<t+100){
        // Troca de ultima hora: nao parar o audio no ar so porque o ponto
        // de sobreposicao planejado ja passou. Entrar na primeira janela
        // possivel, com volume integral. O MIX pode ficar mais curto.
        const auto late=(t+100)-plannedAt;
        for(std::size_t k=1;k<extra->cues.size();++k)
            extra->cues[k].startMs+=late;
        if(onPrefetchWarning)
            onPrefetchWarning("Proximo audio alterado perto do encaixe: nova entrada preparada sem cortar o AR.");
    }
    if(onQueueExtended && !onQueueExtended(ids)){
        rejectPending("A programacao mudou enquanto os audios futuros carregavam.");return;
    }
    // O ultimo cue antigo so recebe fade-out se a transicao de fato tiver overlap.
    const auto& outgoing=plan_->cues.back();
    plan_->cues.back().fadeOutMs=(shift+extra->cues[1].startMs<outgoing.startMs+outgoing.durationMs)
        ?extra->cues[0].fadeOutMs:0;
    for(std::size_t k=1;k<extra->cues.size();++k){
        auto cue=extra->cues[k];cue.startMs+=shift;
        if(onTransitionDetail){
            const auto fromType=k==1?snapshot_.back().type:pendingItems_[k-2].type;
            const auto toType=pendingItems_[k-1].type;
            const auto name=[](catarina::ItemType type){
                return type==catarina::ItemType::Track?"TRILHA LOOP":
                    type==catarina::ItemType::Music?"MUSICA":
                    type==catarina::ItemType::Vinheta?"VINHETA":
                    type==catarina::ItemType::Commercial?"COMERCIAL":
                    type==catarina::ItemType::Tts?"TTS":"OUTRO";
            };
            if(fromType==catarina::ItemType::Music||fromType==catarina::ItemType::Vinheta||
               fromType==catarina::ItemType::Commercial){
                const auto& prior=extra->cues[k-1];
                const auto actual=std::max<qint64>(0,prior.startMs+prior.durationMs-extra->cues[k].startMs);
                onTransitionDetail(QString("%1 -> %2 | encaixe: %3 s | modo: %4 | perfil: %5 s | "
                    "MIX SAIDA: %6 | MIX ENTRADA: %7")
                    .arg(name(fromType)).arg(name(toType)).arg(double(actual)/1000.0,0,'f',2)
                    .arg(data[k].profile.style==catarina::mix::Style::DryOverlap?"SECO":
                         data[k].profile.style==catarina::mix::Style::Sequential?"SEQUENCIAL":"OUTRO")
                    .arg(double(data[k].profile.overlapMs)/1000.0,0,'f',2)
                    .arg((k==1?windows_.back().mixAtMs:w[k-2].mixAtMs)?"INDIVIDUAL":"HERDADO")
                    .arg(w[k-1].mixInDurationMs?"INDIVIDUAL":"HERDADO"));
            }
        }
        const auto& original=w[k-1];
        if(data[k].profile.style==catarina::mix::Style::Crossfade && original.mixInDurationMs && pendingItems_[k-1].type==catarina::ItemType::Music)
            cue.fadeInMs=std::min(*original.mixInDurationMs,cue.durationMs);
        plan_->endMs=std::max(plan_->endMs,cue.startMs+cue.durationMs);
        plan_->cues.push_back(cue);
    }
    for(std::size_t k=0;k<pendingItems_.size();++k){
        snapshot_.push_back(std::move(pendingItems_[k]));
        introMs_.push_back(pendingIntroMs_[k]);introTriggered_.push_back(false);
        profiles_.push_back(pendingProfiles_[k]);markers_.push_back(pendingMarkers_[k]);
        blockIds_.push_back(std::move(pendingBlockIds_[k]));windows_.push_back(w[k]);
        decks_.push_back(pendingDecks_[k]);
    }
    pendingDecks_.clear();pendingItems_.clear();pendingProfiles_.clear();
    pendingMarkers_.clear();pendingBlockIds_.clear();pendingIntroMs_.clear();
    manualAfterLoopQueued_=false;
    if(manualRequested_){
        // A pre-carga concluiu: executar o salto sem esperar o ponto natural.
        // Fila e timeline ja estao protegidas, sem alterar o audio atual.
        QTimer::singleShot(0,this,[this]{
            if(!manualRequested_||!playing_)return;
            QString error;
            if(!manualNext(manualRequestedFadeMs_,error) && onPrefetchWarning)
                onPrefetchWarning("PRÓXIMO manual: "+error);
        });
    }
}

void AirMixSession::tryBegin(){
    if(!preparing_||!sourcesReady_)return;
    for(const auto& d:decks_)if(d.player->duration()<=0)return;
    std::vector<catarina::mix::LabItem> data;
    std::vector<catarina::mix::PlaybackWindow> prepared;
    std::string why;
    for(std::size_t k=0;k<snapshot_.size();++k){
        auto window=catarina::mix::playbackWindow(markers_[k],decks_[k].player->duration(),why);
        if(!window){
            fail("Marcador invalido: "+QString::fromStdString(snapshot_[k].title)+
                 " — "+QString::fromStdString(why));return;
        }
        if(k==0&&initialRecoveryOffset_>0){
            // Revalidate the original useful window after decoding. The
            // requested point is relative to the original marker start.
            const auto offset=initialRecoveryOffset_;
            if(window->durationMs!=initialRecoveryDuration_||
               offset>window->durationMs-15000||
               (window->mixAtMs&&window->beginMs+offset>=*window->mixAtMs)||
               (!introMs_.empty()&&introMs_.front()>=0)||!decks_[0].player->isSeekable()){
                fail("Recuperacao recusada: janela, marcador, BG ou seek do audio mudou.");return;
            }
            window->beginMs+=offset;window->durationMs-=offset;
            if(window->introEndRelativeMs)
                window->introEndRelativeMs=std::max<std::int64_t>(0,*window->introEndRelativeMs-offset);
            window->mixInDurationMs.reset();
        }
        prepared.push_back(*window);
        if(snapshot_[k].type==catarina::ItemType::Track){
            const bool full=window->beginMs==0 && window->endMs==decks_[k].player->duration();
            decks_[k].player->setLoops(full?QMediaPlayer::Infinite:QMediaPlayer::Once);
        }
    }
    for(std::size_t k=0;k<snapshot_.size();++k){
        auto rule=profiles_[k];
        if(k>0)rule=catarina::mix::operationalOutgoingProfile(
            snapshot_[k-1].type,snapshot_[k].type,
            prepared[k-1],prepared[k],profiles_[k-1],profiles_[k].protectSpeech);
        else if(rule.style==catarina::mix::Style::Bridge)
            rule.style=catarina::mix::Style::Sequential;
        data.push_back({snapshot_[k].id,snapshot_[k].type,prepared[k].durationMs,rule});
    }
    auto plan=catarina::mix::planPlaylistMix(data,false,why);
    if(!plan){fail("Mixagem recusada: "+QString::fromStdString(why));return;}
    if(onTransitionDetail){
        for(std::size_t k=1;k<data.size();++k){
            const auto tag=[](catarina::ItemType type){
                return type==catarina::ItemType::Track?"TRILHA LOOP":
                    type==catarina::ItemType::Music?"MUSICA":
                    type==catarina::ItemType::Vinheta?"VINHETA":
                    type==catarina::ItemType::Commercial?"COMERCIAL":
                    type==catarina::ItemType::Tts?"TTS":"OUTRO";
            };
            const auto actual=std::max<qint64>(0,plan->cues[k-1].startMs+
                plan->cues[k-1].durationMs-plan->cues[k].startMs);
            onTransitionDetail(QString("%1 -> %2 | encaixe: %3 s | modo: %4 | perfil: %5 s | "
                "MIX SAIDA: %6 | MIX ENTRADA: %7")
                .arg(tag(snapshot_[k-1].type)).arg(tag(snapshot_[k].type))
                .arg(double(actual)/1000.0,0,'f',2)
                .arg(data[k].profile.style==catarina::mix::Style::DryOverlap?"SECO":
                    data[k].profile.style==catarina::mix::Style::Sequential?"SEQUENCIAL":"OUTRO")
                .arg(double(data[k].profile.overlapMs)/1000.0,0,'f',2)
                .arg(prepared[k-1].mixAtMs?"INDIVIDUAL":"HERDADO")
                .arg(prepared[k].mixInDurationMs?"INDIVIDUAL":"HERDADO"));
        }
    }
    // Nao antecipar um item posterior se ele foi planejado antes do anterior.
    // A timeline oficial so pode avancar pelos IDs na ordem exata.
    for(std::size_t i=1;i<plan->cues.size();++i){
        if(plan->cues[i].startMs < plan->cues[i-1].startMs){
            fail("Marcacoes de mixagem fora de ordem: corrija tempos da vinheta.");return;
        }
    }
    // Fade de entrada marcado pelo operador, mesmo quando nao ha sobreposicao.
    // O arquivo comeca exatamente no INICIO UTIL: nenhum vocal e descartado.
    for(std::size_t k=0;k<plan->cues.size();++k){
        if(data[k].profile.style==catarina::mix::Style::Crossfade && prepared[k].mixInDurationMs && snapshot_[k].type==catarina::ItemType::Music){
            plan->cues[k].fadeInMs=std::min(*prepared[k].mixInDurationMs,
                                            plan->cues[k].durationMs);
        }
        // MIX SAIDA: se houver musica seguinte realmente sobreposta, o fade
        // percorre a sobreposicao real calculada, nao o perfil global antigo.
        if(k+1<plan->cues.size() && prepared[k].mixAtMs &&
           data[k+1].profile.style==catarina::mix::Style::Crossfade &&
           snapshot_[k].type==catarina::ItemType::Music &&
           snapshot_[k+1].type==catarina::ItemType::Music){
            const auto actualOverlap=std::max<qint64>(0,
                plan->cues[k].startMs+plan->cues[k].durationMs-plan->cues[k+1].startMs);
            if(actualOverlap>0)
                plan->cues[k].fadeOutMs=std::min(actualOverlap,plan->cues[k].durationMs);
        }
    }
    if(initialRecoveryOffset_>0)plan->cues.front().fadeInMs=0;
    // Quando a sessao inicia diretamente por uma locucao, tocar primeiro
    // os 2s de BG. O relogio do mix usa wallClock antes do primeiro cue,
    // portanto nao interfere nas janelas uteis de outros audios.
    if(!introMs_.empty()&&introMs_.front()>0){
        const auto delay=introMs_.front();
        for(auto& cue:plan->cues)cue.startMs+=delay;
        plan->endMs+=delay;
    }
    plan_=std::move(plan);
    windows_=std::move(prepared);
    preparing_=false;playing_=true;paused_=false;
    pausedAccumulatedMs_=0;lastAudioTimelineMs_=0;currentCue_=-1;
    loadTimeout_.stop();
    wallClock_.start();
    tickTimer_.start();
    tick();
    if(refreshWhenReady_){
        refreshWhenReady_=false;
        // O primeiro cue ja iniciou. Replanejar somente apos sair do tick.
        QTimer::singleShot(0,this,[this]{
            if(!playing_)return;
            QString why;
            if(!refreshFuture(why) && onPrefetchWarning)
                onPrefetchWarning("Edicao durante inicio: "+why);
        });
    }
}

double AirMixSession::gainAt(const catarina::mix::LabCue& cue,qint64 t){
    const auto at=t-cue.startMs;
    if(at<0||at>=cue.durationMs)return 0;
    double gain=1.0;
    if(cue.fadeInMs>0&&at<cue.fadeInMs)
        gain=std::min(gain,double(at)/double(cue.fadeInMs));
    if(cue.fadeOutMs>0&&at>cue.durationMs-cue.fadeOutMs)
        gain=std::min(gain,double(cue.durationMs-at)/double(cue.fadeOutMs));
    return std::clamp(gain,0.0,1.0);
}
qint64 AirMixSession::audioTimelineTime() const {
    if(!plan_)return 0;
    if(seekTargetMs_>=0&&currentCue_>=0&&static_cast<std::size_t>(currentCue_)<plan_->cues.size())
        return plan_->cues[static_cast<std::size_t>(currentCue_)].startMs+currentPosition();
    std::vector<catarina::mix::AudioClockSample> samples;
    // No maximo os 3 decks mais recentes, nao percorre todo historico a cada tick.
    if(currentCue_>=0){
        const auto first=std::max(0,currentCue_-2);
        for(int i=first;i<=currentCue_ && i<int(decks_.size());++i){
            const auto& deck=decks_[static_cast<std::size_t>(i)];
            if(!deck.started||deck.finished||!deck.player)continue;
            const bool ended=deck.player->mediaStatus()==QMediaPlayer::EndOfMedia;
            const bool playing=deck.player->playbackState()==QMediaPlayer::PlayingState;
            samples.push_back({plan_->cues[static_cast<std::size_t>(i)].startMs,
                deck.player->position()-windows_[static_cast<std::size_t>(i)].beginMs,
                windows_[static_cast<std::size_t>(i)].durationMs,playing,ended});
        }
    }
    const auto wall=wallClock_.elapsed()-pausedAccumulatedMs_;
    auto actual=catarina::mix::audibleTimelineTime(lastAudioTimelineMs_,
        wall,currentCue_>=0,samples);
    if(manualClockActive_)
        actual=std::max(actual,manualClockAudioMs_+std::max<qint64>(0,wall-manualClockWallMs_));
    return actual;
}
void AirMixSession::tick(){
    if(!playing_||paused_||!plan_)return;
    if(isSequenceStillSafe&&!isSequenceStillSafe()){
        fail("A grade ou a placa mudou durante a mixagem. PLAY MIXADO bloqueado para evitar item errado.");return;
    }
    if(seekTargetMs_>=0){
        const auto i=static_cast<std::size_t>(currentCue_);
        if(currentCue_<0||i>=decks_.size()||!decks_[i].player){seekTargetMs_=-1;return;}
        const qint64 actual=std::clamp<qint64>(decks_[i].player->position()-windows_[i].beginMs,0,windows_[i].durationMs);
        if(qAbs(actual-seekTargetMs_)>350 && seekClock_.elapsed()<600)return;
        lastAudioTimelineMs_=plan_->cues[i].startMs+actual;
        seekTargetMs_=-1;
    }
    const auto t=audioTimelineTime();
    lastAudioTimelineMs_=t;
    const auto& cues=plan_->cues;
    const auto speechStillPlaying=[&](std::size_t k){return !manualClockActive_&&profiles_[k].protectSpeech&&decks_[k].started&&!decks_[k].finished&&decks_[k].player&&decks_[k].player->mediaStatus()!=QMediaPlayer::EndOfMedia;};
    for(std::size_t k=0;k<cues.size()&&k<introMs_.size();++k){
        if(introMs_[k]<0 || introTriggered_[k])continue;
        if(k>0&&speechStillPlaying(k-1))continue;
        if(t>=std::max<qint64>(0,cues[k].startMs-introMs_[k])){
            introTriggered_[k]=true;
            if(onVoiceIntro)onVoiceIntro(snapshot_[k].id);
        }
    }
    // R12: ganho INDIVIDUAL de cada deck, sem normalizacao pela soma,
    // sem reduzir musica sob vinheta e sem volume automatico por categoria.
    // Fade so existe quando o operador escolher o perfil Crossfade.
    for(std::size_t k=0;k<cues.size();++k){
        const auto& cue=cues[k];
        auto& deck=decks_[k];
        if(deck.finished)continue;
        if(t>=cue.startMs&&!deck.started){
            if(k>0&&speechStillPlaying(k-1))continue;
            if(t>=cue.startMs+cue.durationMs){
                fail("O relogio do player atrasou alem da duracao do proximo audio. Sequencia preservada.");
                return;
            }
            // Nao avancar a playlist se a ocorrencia prevista nao for exatamente a proxima.
            if(onCue&&!onCue(cue.itemId)){
                fail("ID ou ordem da playlist alterados durante a transicao. Saida interrompida.");return;
            }
            // Confirmar caminho ainda existente ANTES de tocar qualquer novo cue.
            if(!QFileInfo(QString::fromStdString(snapshot_[k].path)).isReadable()){
                fail("Arquivo da proxima ocorrencia desapareceu. Sem substituicao automatica.");return;
            }
            deck.started=true;
            currentCue_=static_cast<int>(k);
            // Primeiro pedir o audio ao backend; telemetria e UI depois.
            // QMediaPlayer::play() e assincrono: audioTimelineTime() so avanca
            // com a posicao que o backend reporta ter reproduzido.
            deck.player->setPosition(windows_[k].beginMs);
            deck.player->play();
            // Avisar ao operador o plano REAL da fila (nao afirmar que
            // o som foi ouvido; Qt/Windows ainda precisa validacao pratica).
            if(k>0 && onMusicTransitionPlan &&
               snapshot_[k-1].type==catarina::ItemType::Music &&
               snapshot_[k].type==catarina::ItemType::Music){
                const auto& previous=cues[k-1];
                const auto overlap=std::max<qint64>(0,
                    previous.startMs+previous.durationMs-cue.startMs);
                onMusicTransitionPlan(overlap,blockIds_[k-1]!=blockIds_[k]);
            }
            if(k>0 && onMusicDeckState){
                const auto& prior=cues[k-1];
                const qint64 overlap=prior.startMs+prior.durationMs-cue.startMs;
                if(overlap>=500){
                    for(const int delayMs:{250,900}){
                        QTimer::singleShot(delayMs,this,[this,k,delayMs]{
                            if(!playing_ || k>=decks_.size() || k<1 ||
                               !decks_[k-1].player || !decks_[k].player)return;
                            const auto& a=decks_[k-1];
                            const auto& b=decks_[k];
                            const bool earlier=a.player->playbackState()==QMediaPlayer::PlayingState;
                            const bool later=b.player->playbackState()==QMediaPlayer::PlayingState;
                            if(delayMs==250 && onMusicDeckState)onMusicDeckState(earlier,later);
                            if(onMusicDeckTelemetry){
                                const auto aPosition=a.player->position()-windows_[k-1].beginMs;
                                const auto bPosition=b.player->position()-windows_[k].beginMs;
                                onMusicDeckTelemetry(QString("SOBREPOSICAO REAL +%1ms: A=%2 pos=%3ms vol=%4 | B=%5 pos=%6ms vol=%7 | planejamento=%8ms")
                                    .arg(delayMs)
                                    .arg(earlier?"PLAY":"NAO PLAY").arg(aPosition)
                                    .arg(a.output?a.output->volume():0.0,0,'f',2)
                                    .arg(later?"PLAY":"NAO PLAY").arg(bPosition)
                                    .arg(b.output?b.output->volume():0.0,0,'f',2)
                                    .arg(std::max<qint64>(0,plan_->cues[k-1].startMs+
                                        plan_->cues[k-1].durationMs-plan_->cues[k].startMs)));
                            }
                        });
                    }
                }
            }
        }
        if(deck.started&&!deck.finished){
            if(snapshot_[k].type==catarina::ItemType::Track &&
               static_cast<int>(k)!=manualLeavingTrackCue_){
                // TRILHA de LOCUCAO: repete ate PROXIMO, STOP, FIXO ou PAUSA MANUAL.
                // Sem fades, ducking ou novo onCue; o contador mostra a volta atual.
                // Para arquivo integral, a propria API Qt faz o loop. Para
                // marcadores, repetimos apenas [INICIO UTIL, FINAL UTIL).
                const auto& w=windows_[k];
                const bool full=w.beginMs==0 && w.endMs==deck.player->duration();
                if(!full && (deck.player->position()>=w.endMs ||
                              deck.player->mediaStatus()==QMediaPlayer::EndOfMedia)){
                    deck.player->setPosition(w.beginMs);
                    if(deck.player->playbackState()!=QMediaPlayer::PlayingState)
                        deck.player->play();
                }
                deck.output->setVolume(catarina::filevolume::output(master_,deck.volumePercent));
            }else if(t>=cue.startMs+cue.durationMs&&!speechStillPlaying(k)){
                if(onVoiceFinished && k<introMs_.size() && introMs_[k]>=0)
                    onVoiceFinished(snapshot_[k].id);
                deck.finished=true;
                retireDeck(deck.player,deck.output,this);
                if(static_cast<int>(k)==manualFadingCue_ && currentCue_!=manualFadingCue_){
                    manualClockActive_=false;
                    manualLeavingTrackCue_=-1;
                    manualFadingCue_=-1;
                }
            }else{
                deck.output->setVolume(catarina::filevolume::output(master_,deck.volumePercent,speechStillPlaying(k)?1.0:gainAt(cue,t)));
            }
        }
    }
    // Pre-carregamento com janela CURTA. Nao proteger um lote de 6/8 itens
    // enquanto o operador trabalha na grade. Vinheta/spot curto requer 1
    // item adicional para a passagem nao ficar dependente de leitura de disco.
    const auto cueIndex = currentCue_>=0?static_cast<std::size_t>(currentCue_):0;
    const qint64 nextUsefulMs = cueIndex+1<windows_.size()
        ? windows_[cueIndex+1].durationMs : 0;
    if(onNeedMore && !lastQueuedIsLoopTrack() && pendingItems_.empty() && currentCue_>=0 &&
       catarina::mix::shouldPrefetchDeck(cueIndex,decks_.size(),nextUsefulMs) &&
       lastPrefetchRequested_!=lastQueuedId()){
        lastPrefetchRequested_=lastQueuedId();
        onNeedMore(lastPrefetchRequested_);
    }
    if(t>=plan_->endMs && !loopingTrack() && !speechStillPlaying(cues.size()-1)){
        stop();
        if(onComplete)onComplete();
    }
}
bool AirMixSession::manualNext(int fadeMs,QString& error){
    if(seekTargetMs_>=0){seekTargetMs_=-1;if(plan_&&currentCue_>=0)lastAudioTimelineMs_=plan_->cues[static_cast<std::size_t>(currentCue_)].startMs+currentPosition();}
    error.clear();
    if(!playing_ || paused_ || !plan_ || currentCue_<0){
        error="Sem deck reproduzindo para a transição manual.";return false;
    }
    const std::size_t index=static_cast<std::size_t>(currentCue_);
    if(index+1>=decks_.size()){
        if(!pendingItems_.empty()){
            manualRequested_=true;manualRequestedFadeMs_=fadeMs;
            return true; // iniciar assim que a pre-carga terminar
        }
        error="O próximo áudio ainda não está preparado.";return false;
    }
    if(decks_[index+1].started){
        error="O próximo áudio já iniciou.";return false;
    }
    const qint64 t=audioTimelineTime();
    std::string why;
    if(!catarina::mix::retimeManualNext(*plan_,index,t,fadeMs,
        snapshot_[index].type==catarina::ItemType::Track,why)){
        error=QString::fromStdString(why);return false;
    }
    manualRequested_=false;
    manualClockActive_=true;
    manualClockAudioMs_=t;
    manualClockWallMs_=wallClock_.elapsed()-pausedAccumulatedMs_;
    manualFadingCue_=static_cast<int>(index);
    if(snapshot_[index].type==catarina::ItemType::Track)
        manualLeavingTrackCue_=static_cast<int>(index);
    lastAudioTimelineMs_=t;
    tick(); // o deck seguinte é acionado já neste ciclo
    return true;
}

bool AirMixSession::manualFadeToBarrier(int fadeMs,QString& error){
    if(seekTargetMs_>=0){seekTargetMs_=-1;if(plan_&&currentCue_>=0)lastAudioTimelineMs_=plan_->cues[static_cast<std::size_t>(currentCue_)].startMs+currentPosition();}
    error.clear();
    if(!playing_ || paused_ || !plan_ || currentCue_<0){
        error="Sem áudio ativo para saída manual.";return false;
    }
    const std::size_t index=static_cast<std::size_t>(currentCue_);
    if(index+1<decks_.size() || !pendingItems_.empty()){
        error="Há próximo áudio preparado; usar a sobreposição manual.";return false;
    }
    const qint64 t=audioTimelineTime();
    std::string why;
    if(!catarina::mix::retimeManualBarrier(*plan_,index,t,fadeMs,
        snapshot_[index].type==catarina::ItemType::Track,why)){
        error=QString::fromStdString(why);return false;
    }
    manualClockActive_=true;
    manualClockAudioMs_=t;
    manualClockWallMs_=wallClock_.elapsed()-pausedAccumulatedMs_;
    manualFadingCue_=static_cast<int>(index);
    if(snapshot_[index].type==catarina::ItemType::Track)
        manualLeavingTrackCue_=static_cast<int>(index);
    lastAudioTimelineMs_=t;
    return true; // ao final, onComplete respeitará a PAUSA/FIXO/TXT
}

void AirMixSession::fail(const QString& why){
    stop();
    if(onFailure)onFailure(why);
}
void AirMixSession::stop(){
    if(inStop_)return;
    inStop_=true;
    tickTimer_.stop();loadTimeout_.stop();
    preparing_=false;playing_=false;paused_=false;sourcesReady_=false;refreshWhenReady_=false;device_={};
    manualRequested_=false;manualAfterLoopQueued_=false;manualLeavingTrackCue_=-1;
    manualFadingCue_=-1;
    manualClockActive_=false;manualClockWallMs_=0;manualClockAudioMs_=0;
    lastAudioTimelineMs_=0;seekTargetMs_=-1;
    initialRecoveryOffset_=0;initialRecoveryDuration_=0;
    plan_.reset();
    for(auto& d:pendingDecks_){
        retireDeck(d.player,d.output,this);
    }
    pendingDecks_.clear();pendingItems_.clear();pendingProfiles_.clear();
    pendingMarkers_.clear();pendingBlockIds_.clear();pendingIntroMs_.clear();lastPrefetchRequested_.clear();
    for(auto& d:decks_){
        retireDeck(d.player,d.output,this);
    }
    decks_.clear();snapshot_.clear();profiles_.clear();markers_.clear();windows_.clear();blockIds_.clear();
    introMs_.clear();introTriggered_.clear();currentCue_=-1;
    inStop_=false;
}
void AirMixSession::pause(){
    if(!playing_||paused_)return;
    paused_=true;pausedAtMs_=wallClock_.elapsed();tickTimer_.stop();
    for(auto& d:decks_)if(d.started&&!d.finished&&d.player)d.player->pause();
}
void AirMixSession::resume(){
    if(!playing_||!paused_)return;
    pausedAccumulatedMs_+=wallClock_.elapsed()-pausedAtMs_;
    paused_=false;
    for(auto& d:decks_)if(d.started&&!d.finished&&d.player)d.player->play();
    tickTimer_.start();
}
void AirMixSession::setMasterVolume(double v){master_=std::clamp(v,0.,1.);}
void AirMixSession::setOutputDevice(const QAudioDevice& d){
    if(d.isNull()){if(active())fail("Placa de saida removida.");return;}
    // Troca de placa durante execucao e proibida: o operador devera reiniciar o PLAY.
    if(active()){fail("Saida de AR alterada durante a mixagem. Parado por seguranca.");return;}
}
bool AirMixSession::seekCurrentMusic(const std::string& id,int permille,QString& error){
    error.clear();
    if(!playing_||!plan_||currentCue_<0||currentCueItemId()!=id||seekTargetMs_>=0||
        manualRequested_||manualClockActive_||manualFadingCue_>=0||preparing_||!pendingDecks_.empty()){error="Avanço/retrocesso indisponível durante a transição.";return false;}
    const auto i=static_cast<std::size_t>(currentCue_);
    if(i>=decks_.size()||i>=windows_.size()||snapshot_[i].type!=catarina::ItemType::Music||
       !decks_[i].player||!decks_[i].player->isSeekable()){error="Áudio não permite avanço/retrocesso.";return false;}
    bool sole=true;for(std::size_t j=0;j<decks_.size();++j)if(j!=i&&decks_[j].started&&!decks_[j].finished)sole=false;
    bool special=i<introMs_.size()&&introMs_[i]>=0;
    qint64 boundary=windows_[i].durationMs;
    if(i+1<plan_->cues.size()){
        boundary=std::min<qint64>(boundary,plan_->cues[i+1].startMs-plan_->cues[i].startMs);
        if(i+1<introMs_.size()&&introMs_[i+1]>=0){boundary-=introMs_[i+1];special=special||introTriggered_[i+1];}
    }
    const auto target=catarina::mix::safeAirSeek(currentPosition(),currentDuration(),boundary,permille,sole,special);
    if(!target){error="Avanço/retrocesso protegido durante a passagem de áudio.";return false;}
    seekTargetMs_=*target;seekClock_.start();
    decks_[i].player->setPosition(windows_[i].beginMs+*target);
    // Paused decks settle on resume; tick is stopped until then.
    return true;
}
qint64 AirMixSession::currentPosition() const{
    if(currentCue_<0||std::size_t(currentCue_)>=decks_.size())return 0;
    if(!decks_[currentCue_].player)return windows_[currentCue_].durationMs;
    return std::clamp<qint64>(decks_[currentCue_].player->position()-windows_[currentCue_].beginMs,
                             0,windows_[currentCue_].durationMs);
}
qint64 AirMixSession::currentDuration() const{
    if(currentCue_<0||std::size_t(currentCue_)>=decks_.size())return 0;
    return windows_[currentCue_].durationMs;
}
qint64 AirMixSession::currentRemaining() const{
    return std::max<qint64>(0,currentDuration()-currentPosition());
}
std::optional<qint64> AirMixSession::millisecondsToNextCue() const{
    if(!playing_||paused_||!plan_||currentCue_<0)return std::nullopt;
    const std::size_t following=std::size_t(currentCue_)+1;
    if(following>=plan_->cues.size())return std::nullopt;
    return std::max<qint64>(0,plan_->cues[following].startMs-audioTimelineTime());
}
