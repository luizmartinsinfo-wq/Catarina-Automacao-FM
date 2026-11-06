'use strict';
const $=id=>document.getElementById(id);
const kinds={music:'Música',jingle:'Vinheta',commercial:'Comercial',news:'Notícia',voice:'Locução',bed:'Trilha',pause:'Comando PAUSA',reading:'Leitura ao vivo'};
const dayNames=['Dom','Seg','Ter','Qua','Qui','Sex','Sáb'];
const CATARINA_REMOTE_VIEW=location.pathname==='/remote'; // Nunca assumir o lease do estúdio no navegador remoto.
// Preserve the lease across an intentional interface refresh. The native
// WASAPI renderer must not lose its operator merely because Chromium reloads.
const owner=(()=>{
 // A janela remota utiliza HTTP na LAN: crypto.randomUUID() pode não existir
 // fora de localhost/HTTPS. Ela não solicita controle da reprodução.
 if(CATARINA_REMOTE_VIEW)return 'catarina-remote-observer';
 try{
  const key='catarina.playout-window-owner';
  let id=sessionStorage.getItem(key);
  if(!id||id.length<16||id.length>100){id=crypto.randomUUID();sessionStorage.setItem(key,id)}
  return id;
 }catch{return crypto.randomUUID()}
})();
let state=null,server=null,leaseReady=false,currentView='studio',toastTimer,voiceList=[],localAvailable=false,blockTracks=[],ttsGenerated=null,libraryFiltered=[];
const esc=s=>String(s??'').replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const duration=v=>Number.isFinite(v)&&v>0?`${String(Math.floor(v/60)).padStart(2,'0')}:${String(Math.floor(v%60)).padStart(2,'0')}`:'--:--';
const track=id=>state?.tracks.find(t=>t.id===id);
const options=(items,empty)=>`<option value="">${esc(empty)}</option>`+items.map(t=>`<option value="${esc(t.id)}">${esc(t.title)} · ${esc(kinds[t.kind])}</option>`).join('');
function toast(message,error=false){clearTimeout(toastTimer);$('toast').textContent=message;$('toast').className=error?'error':'';$('toast').hidden=false;toastTimer=setTimeout(()=>$('toast').hidden=true,error?12000:5000)}
function banner(message,type='system'){$('systemBanner').textContent=message;$('systemBanner').dataset.type=type;$('systemBanner').hidden=false}
async function api(path,body,opts={}){
 const init={method:body===undefined?'GET':'POST',credentials:'same-origin',headers:{'X-Playout-Owner':owner},...opts};
 if(body!==undefined){if(body instanceof FormData)init.body=body;else{init.headers['Content-Type']='application/json';init.body=JSON.stringify(body)}}
 let response;try{response=await fetch('/api/'+path,init)}catch{throw new Error('Sem conexão com o aplicativo local. Verifique se ele continua aberto.')}
 let data;try{data=await response.json()}catch{throw new Error('Resposta inesperada do aplicativo local.')}
 if(!response.ok){const error=new Error(data.error||'Não foi possível concluir.');error.status=response.status;error.hold=!!data.hold;throw error}return data;
}
async function refresh(){server=await api('state');state=server.state;const versionTag=$('appVersionTag');if(versionTag)versionTag.textContent='VERSÃO PILOTO · '+String(server.version||'0.28.1').replace(/-piloto$/,'');if(state.pauseHold&&engine.mode!=='held'){engine.mode='held';engine.pendingHard=false;engine.pendingAdvance=false}renderAll();return state}
async function change(path,body){
 // Every operator edit acts on the SAME order seen on screen. Undo a hidden
 // native reservation before moving, inserting or deleting its first item.
 const work=async()=>{const result=await api(path,body);await refresh();if(['settings','schedule','campaign','audio-folder'].includes(path))await refreshUpcoming(true);return result};
 if(['queue','files/random','program-template'].includes(path)&&typeof engine.nativeWithQueueEdit==='function')return engine.nativeWithQueueEdit(work);
 return work();
}
async function busy(button,fn){
 const iconButton=button.classList.contains('v56-command'),old=iconButton?null:button.textContent;
 button.disabled=true;
 if(iconButton){button.classList.add('is-busy');button.setAttribute('aria-busy','true')}
 else button.textContent='Aguarde…';
 try{return await fn()}catch(e){toast(e.message,true)}finally{
  button.disabled=false;
  if(iconButton){button.classList.remove('is-busy');button.removeAttribute('aria-busy')}
  else button.textContent=old;
 }
}
async function claimLease(){
 try{
  await api('lease',{owner});const recovering=!leaseReady;leaseReady=true;
  if($('systemBanner').dataset.type==='lease')$('systemBanner').hidden=true;
  if(recovering){
   try{
    if(await engine.nativeReattachAfterInterfaceRestart?.())toast('Interface reconectada à programação WASAPI. O áudio não foi reiniciado.');
   }catch(e){banner('Falha ao reconectar a tela ao WASAPI: '+e.message,'audio')}
   engine.updateUI();
  }
  engine.nativeWarmupNext?.();
  return true;
 }
 catch(e){if(leaseReady)engine.stopAll('Controle da sessão interrompido');leaseReady=false;banner(e.message+' A reprodução fica bloqueada nesta janela.','lease');return false}
}

class AudioEngine{
 transportBusy=false;
 constructor(){this.ctx=null;this.decks=[];this.active=null;this.previousMusicalTrack=null;this.busy=false;this.automatic=true;this.mode='stopped';this.fadeTimer=null;this.failureRetryTimer=null;this.overlay=null;this.bed=null;this.preview=null;this.overlayTrack=null;this.overlayCart=null;this.cartAutoGeneration=0;this.cartAutoHops=0;this.bedTrack=null;this.failureCount=0;this.generation=0;this.voiceBed=new VoiceBed(this);this.pendingHard=false;this.pendingAdvance=false;this.eventChain=Promise.resolve();this.gradeFaded=false;this.gradeFadeSeconds=2;this._gradeTarget=undefined;this.nativeOfficial=false;this.nativeDeviceId=''}
 async ensure(){
  if(!leaseReady)throw new Error('Aguarde a liberação do controle de áudio nesta janela.');
  if(!this.ctx){
   this.ctx=new AudioContext({latencyHint:'playback'});this.router=new AudioRoutes(this.ctx,(name,message)=>{if(name==='cue')this.stopPreview('erro');else if(name==='buttons'||name==='aux')this.stopOverlay('erro');else this.stopAll();banner(message+' Confira Saídas de áudio.','routing')});this.master=this.ctx.createGain();this.analyser=this.ctx.createAnalyser();this.analyser.fftSize=256;this.meterData=new Uint8Array(this.analyser.fftSize);
   // O monitor VU soma os sinais L/R que seguem para o MESMO destino OFICIAL.
   // É uma derivação silenciosa: jamais reenvia ou duplica som na transmissão.
   this.vuMix=this.ctx.createGain();this.master.connect(this.router.buses.official.destination);this.master.connect(this.vuMix);this.vuMix.connect(this.analyser);
   this.stereoSplitter=this.ctx.createChannelSplitter(2);this.stereoMeters=[];this.analyser.connect(this.stereoSplitter);
   for(let channel=0;channel<2;channel++){const node=this.ctx.createAnalyser();node.fftSize=1024;const silent=this.ctx.createGain();silent.gain.value=0;this.stereoSplitter.connect(node,channel);node.connect(silent).connect(this.router.buses.official.destination);this.stereoMeters.push({node,data:new Float32Array(node.fftSize)})}
   this.program=this.ctx.createGain();this.gradeGain=this.ctx.createGain();this.program.connect(this.gradeGain).connect(this.master);
   this.gradeMeter=this.ctx.createAnalyser();this.gradeMeter.fftSize=256;this.gradeMeterData=new Uint8Array(this.gradeMeter.fftSize);const gradeMeterSilence=this.ctx.createGain();gradeMeterSilence.gain.value=0;this.gradeGain.connect(this.gradeMeter).connect(gradeMeterSilence).connect(this.router.buses.official.destination);
   const meter=()=>{const node=this.ctx.createAnalyser();node.fftSize=256;return {node,data:new Uint8Array(node.fftSize)}};
   this.mixerMeters={buttons:meter(),cue:meter(),bed:meter()};
   for(const name of ['A','B']){const audio=new Audio();audio.preload='auto';const gain=this.ctx.createGain();const editGain=this.ctx.createGain();const stampDuckGain=this.ctx.createGain();const voiceLevel=this.ctx.createGain();const vm=meter();this.ctx.createMediaElementSource(audio).connect(editGain).connect(stampDuckGain).connect(gain).connect(voiceLevel).connect(vm.node).connect(this.program);const d={name,audio,gain,editGain,stampDuckGain,voiceLevel,voiceMeter:vm.node,voiceMeterData:vm.data,track:null,entry:null,logged:false,started:false,crossfadeTried:false};d.segment=new MediaSegment(audio,editGain,this.ctx,()=>d.segment.loop?this.failed(d):this.ended(d));audio.addEventListener('ended',()=>{if(audio.ended&&!d.segment.loop&&d.started&&!d.logged)this.ended(d)});audio.addEventListener('error',()=>{if(d.started&&!d.logged)this.failed(d)});d.stamp=new DeckStamp(this,d);if(typeof window.catarinaInstallStallWatch==='function')window.catarinaInstallStallWatch(d,message=>banner(message,'audio'),reason=>{if(this.active!==d||this.mode!=='playing'||!this.automatic||state?.pauseHold||this.busy)return;this.event('aviso',d.track,'programa',reason,d.entry,playbackElapsed(d));this.failed(d)},()=>this.active===d&&this.mode==='playing'&&!state?.pauseHold);this.decks.push(d)}
   this.overlay=new Audio();this.overlayGain=this.ctx.createGain();this.overlayMasterGain=this.ctx.createGain();this.overlayEditGain=this.ctx.createGain();this.overlaySegment=new MediaSegment(this.overlay,this.overlayEditGain,this.ctx,()=>this.stopOverlay(this.overlaySegment.loop?'erro':'fim'));this.overlayButtonGate=this.ctx.createGain();this.overlayAuxGate=this.ctx.createGain();this.overlayButtonGate.gain.value=1;this.overlayAuxGate.gain.value=0;this.ctx.createMediaElementSource(this.overlay).connect(this.overlayEditGain).connect(this.overlayGain).connect(this.mixerMeters.buttons.node).connect(this.overlayMasterGain);this.overlayMasterGain.connect(this.overlayButtonGate).connect(this.router.buses.buttons.destination);this.overlayMasterGain.connect(this.overlayAuxGate).connect(this.router.buses.aux.destination);
   this.buttonsVUTap=this.ctx.createGain();this.overlayMasterGain.connect(this.buttonsVUTap).connect(this.vuMix);this.overlay.addEventListener('ended',()=>{if(this.overlay.ended&&!this.overlaySegment.loop)this.stopOverlay('fim')});this.overlay.addEventListener('error',()=>{if(this.overlayTrack){toast('Falha no áudio do disparo.',true);this.stopOverlay('erro')}});
   this.preview=new Audio();this.previewGain=this.ctx.createGain();this.cueMasterGain=this.ctx.createGain();this.previewEditGain=this.ctx.createGain();this.previewSegment=new MediaSegment(this.preview,this.previewEditGain,this.ctx,()=>this.stopPreview('fim'));this.ctx.createMediaElementSource(this.preview).connect(this.previewEditGain).connect(this.previewGain).connect(this.mixerMeters.cue.node).connect(this.cueMasterGain).connect(this.router.buses.cue.destination);
   this.cueVUTap=this.ctx.createGain();this.cueMasterGain.connect(this.cueVUTap).connect(this.vuMix);this.preview.addEventListener('ended',()=>this.stopPreview('fim'));this.preview.addEventListener('error',()=>{if(this.previewTrack)this.stopPreview('erro')});
   this.bed=new Audio();this.bed.loop=true;this.bedGain=this.ctx.createGain();this.bedEditGain=this.ctx.createGain();this.bedSegment=new MediaSegment(this.bed,this.bedEditGain,this.ctx,()=>this.stopBed('erro'),true);this.ctx.createMediaElementSource(this.bed).connect(this.bedEditGain).connect(this.bedGain).connect(this.mixerMeters.bed.node).connect(this.master);this.bed.addEventListener('error',()=>{if(this.bedTrack){toast('Falha na trilha de fundo.',true);this.stopBed('erro')}});
   this.ctx.addEventListener('statechange',()=>{if(this.ctx.state==='suspended'&&this.mode==='playing')banner('O mecanismo de áudio foi suspenso. Clique em Iniciar para retomar.','audio')});
  }
  // Do not ask the browser to resume an already-running WebAudio context on
  // every song change; resume only after an actual suspend/interruption.
  if(this.ctx.state!=='running')await this.ctx.resume();this.applySettings();
 }
 applySettings(){if(!this.ctx||!state)return;const factor=name=>window.catarinaMixer?.gainFactor(name)??1,s=state.settings,now=this.ctx.currentTime;const shared=name=>{const actual=name==='buttons'&&this.overlayTrack?this.router?.buses?.buttons?.id:name==='aux'&&this.overlayTrack?this.router?.buses?.aux?.id:s[name+'Device'];return (actual||'')===(s.officialDevice||'')};const main=s.master*factor('official');
  this.master.gain.setTargetAtTime(main,now,.03);
  // GERAL domina tudo que sai na placa OFICIAL/AR, independentemente do canal.
  // Pre-escuta e botoes em OUTRAS placas permanecem independentes do GERAL.
  // Os VUs individuais estao ANTES deste ganho mestre de saida.
  this.overlayGain.gain.setTargetAtTime((this.overlayOnAux?s.auxVolume:s.buttonsVolume)*factor(this.overlayOnAux?'aux':'buttons'),now,.03);
  this.overlayMasterGain.gain.setTargetAtTime(shared(this.overlayOnAux?'aux':'buttons')?main:1,now,.03);
  this.previewGain.gain.setTargetAtTime(s.cueVolume*factor('cue'),now,.03);
  this.cueMasterGain.gain.setTargetAtTime(shared('cue')?main:1,now,.03);
  this.buttonsVUTap.gain.setTargetAtTime(shared(this.overlayOnAux?'aux':'buttons')?1:0,now,.015);
  this.cueVUTap.gain.setTargetAtTime(shared('cue')?1:0,now,.015);
  const wanted=this.gradeFaded?0:s.gradeVolume*factor('grade');
  if(this._gradeTarget!==wanted){this._gradeTarget=wanted;this.gradeGain.gain.cancelScheduledValues(now);this.gradeGain.gain.setTargetAtTime(wanted,now,.085)}
  for(const d of this.decks)d.voiceLevel.gain.setTargetAtTime(d.track&&(d.track.kind==='voice'||d.track.kind==='news')?s.voiceVolume*factor('voice'):1,now,.03);this.duck()}
 fadeGrade(){if(!this.ctx)return;const now=this.ctx.currentTime,duration=Math.max(.1,Math.min(10,Number(this.gradeFadeSeconds)||2)),to=this.gradeFaded?state.settings.gradeVolume*(window.catarinaMixer?.gainFactor('grade')??1):0;this.gradeFaded=!this.gradeFaded;this._gradeTarget=to;const gain=this.gradeGain.gain;gain.cancelScheduledValues(now);gain.setValueAtTime(gain.value,now);gain.linearRampToValueAtTime(to,now+duration)}
 duck(){if(!this.ctx)return;this.program.gain.setTargetAtTime(this.overlayTrack?state.settings.duck:1,this.ctx.currentTime,.12);const spoken=this.active?.track&&this.active.track.kind!=='music'&&!this.active.audio.paused;this.bedGain.gain.setTargetAtTime(state.settings.bed*(this.overlayTrack||spoken?0.35:1)*(window.catarinaMixer?.gainFactor('bed')??1),this.ctx.currentTime,.16)}
 event(action,t,channel='programa',detail='',entry=null,playedSeconds=0){const payload={action,trackId:t?.id||'',title:t?.title||'',code:t?.code||'',artist:t?.artist||'',kind:t?.kind||'',duration:trackDuration(t),playedSeconds:Number.isFinite(playedSeconds)?playedSeconds:0,entryId:entry?.id||'',source:entry?.source||'',blockId:entry?.blockId||'',blockName:entry?.blockName||'',blockKind:entry?.blockKind||'',channel,detail};this.eventChain=this.eventChain.then(async()=>{try{await api('event',payload);if(channel==='programa'&&['fim','interrompido','transicao','erro'].includes(action))await refresh()}catch(e){banner('O áudio pode continuar tocando, mas o histórico não está sendo salvo: '+e.message,'log')}});return this.eventChain}
 async hold(entry){this.generation++;clearTimeout(this.fadeTimer);this.pendingHard=false;this.pendingAdvance=false;for(const d of this.decks){this.finish(d,playbackDone(d)?'fim':'interrompido');d.track=null;d.started=false}this.active=null;this.mode='held';state.pauseHold=true;state.holdEntry=entry;this.stopBed('interrompido');this.router?.stop('official');await this.event('pausa_grade',COMMANDS['@PAUSA'],'programa','Aguardando PLAY do operador',entry);await refresh();this.updateUI();toast('PAUSA da grade. Pressione PLAY para continuar.')}
 async holdReading(entry,reading){
  this.generation++;clearTimeout(this.fadeTimer);this.pendingHard=false;this.pendingAdvance=false;
  for(const d of this.decks){this.finish(d,playbackDone(d)?'fim':'interrompido');d.track=null;d.started=false}
  this.active=null;this.mode='held';this.readingActive=reading;state.pauseHold=true;state.holdEntry=entry;this.stopBed('interrompido');this.router?.stop('official');
  await this.event('inicio',reading,'programa','Leitura manual ao vivo · aguardando conclusão',entry);
  await refresh();showLiveReading(entry,reading.readingText);this.updateUI();
  this.readingBedId=reading.bedId||'';this.readingBedOwned=false;
  if(this.readingBedId)try{await this.startReadingBed()}catch(error){toast('Leitura aberta, mas a trilha não iniciou: '+error.message,true)}
 }
 async completeReading(skipped=false){
  if(!state.pauseHold||!isOnAirReading(state.holdEntry))return;
  const entry=state.holdEntry,reading=this.readingActive||readingTrack(entry.trackId);
  if(this.readingBedOwned)this.stopBed('fim');this.readingBedOwned=false;this.readingBedId='';
  await api('resume',{});state.pauseHold=false;state.holdEntry=null;this.mode='stopped';this.readingActive=null;
  if(reading)await this.event(skipped?'interrompido':'fim',reading,'programa',skipped?'Leitura pulada pelo operador':'Locutor concluiu a leitura',entry);
  closeLiveReading();await refresh();await this.next(false);
 }
 async playPause(){
  if(this.nativeOfficial)return this.nativePlayPause();
  if(this.busy||this.transportBusy)return;
  // Impede dois PLAYs em paralelo enquanto o Windows prepara a placa/arquivo.
  // STOP pode sempre interromper: a geracao invalida a operacao antiga.
  this.transportBusy=true;
  const generation=this.generation;
  this.updateUI();
  try{
   if(state.pauseHold||this.mode==='held'){
    if(isOnAirReading(state.holdEntry)){showLiveReading(state.holdEntry);return}
    await this.ensure();if(generation!==this.generation)return;
    const entry=state.holdEntry;
    await api('resume',{});if(generation!==this.generation)return;
    state.pauseHold=false;state.holdEntry=null;this.mode='stopped';
    await this.event('play_grade',COMMANDS['@PAUSA'],'programa','PLAY do operador',entry);
    if(generation!==this.generation)return;
    await refresh();if(generation!==this.generation)return;
    await this.next(false);return;
   }
   if(this.active?.track&&this.mode==='playing'&&!playbackDone(this.active)){
    clearTimeout(this.fadeTimer);
    for(const d of this.decks){if(d!==this.active&&d.track)this.finish(d,'transicao')}
    this.voiceBed.pause(this.active);this.active.stamp?.pause();this.active.audio.pause();this.mode='paused';
    this.event('pausa',this.active.track,'programa','',this.active.entry,playbackElapsed(this.active));
    this.duck();this.updateUI();renderQueue();return;
   }
   await this.ensure();if(generation!==this.generation)return;
   await this.router.start('official',state.settings);if(generation!==this.generation)return;
   if(this.active?.track&&!playbackDone(this.active)){
    const resumed=this.active;
    await resumed.audio.play();
    if(generation!==this.generation||this.active!==resumed){resumed.audio.pause();return}
    this.mode='playing';await resumed.stamp?.resume();if(generation!==this.generation)return;
    await this.voiceBed.resume(resumed);if(generation!==this.generation)return;
    this.event('retomada',resumed.track,'programa','',resumed.entry,playbackElapsed(resumed));
    this.duck();this.updateUI();renderQueue();return;
   }
   await this.next(false);
  }finally{this.transportBusy=false;this.updateUI()}
 }

 async next(crossfade=false){
  if(this.nativeOfficial)return this.nativeNext(crossfade);
  if(this.busy||this.mode==='held'||state.pauseHold)return;this.busy=true;const gen=this.generation;const takeRequest=new AbortController();this.takeRequest=takeRequest;let d=null;let shouldRetry=false;
  try{
   await this.ensure();await this.router.start('official',state.settings);
   let result;
   for(let skipped=0;skipped<250;skipped++){
    result=await api('take',{onlyMusic:false,allowOverlap:crossfade,expectedEntryId:crossfade?(state.queue[0]?.id||''):'',skipFailedSpeech:this.automatic&&!crossfade},{signal:takeRequest.signal});
    if(gen!==this.generation)return;
    if(result.skippedSpeech){
     const en=result.entry,ref=en?.trackId||'',spoken=smartCommandTrack(ref)||speechCommandTrack(ref)||{id:ref,title:'Locução TTS',kind:'voice'};
     this.event('erro',spoken,'programa','TTS não gerado; comando pulado automaticamente: '+result.reason,en);
     toast('Falha na locução '+spoken.title+'. Comando pulado; a programação continua.',true);
     continue;
    }
    if(result.track?.kind!=='missing')break;
    // Unknown TXT codes must be skipped without a network round-trip to the
    // history log before the next available MP3 is requested.
    this.event('erro',result.track,'programa','Código TXT não cadastrado; espaço ignorado, sem transmitir áudio.',result.entry);
    toast(result.track.title+' · espaço ignorado na transmissão.',true);
    // Overlap uses the queue's current head as an optimistic concurrency key.
    // Refresh only that path; ordinary sequencing can advance immediately.
    if(crossfade)await refresh();
   }
   if(result.track?.kind==='missing'){await refresh();throw new Error('Muitos itens TXT sem áudio. Revise os códigos.');}
   if(result.track.id==='@PAUSA'){await this.hold(result.entry);return}if(result.track.kind==='reading'){await this.holdReading(result.entry,result.track);return}if(gen!==this.generation){await this.event('interrompido',result.track,'programa','Carga cancelada antes de iniciar',result.entry);return}
   clearTimeout(this.fadeTimer);
   const old=this.active;d=this.decks.find(x=>x!==old)||this.decks[0];
   if(d.track&&!d.logged)this.finish(d,'transicao');
   d.audio.pause();if(d.objectURL){URL.revokeObjectURL(d.objectURL);d.objectURL=null}d.track=result.track;d.entry=result.entry;d.logged=false;d.started=false;d.crossfadeTried=false;if(d.track.id==='@HC'){d.track=await prepareClockTrack(result.clock);if(gen!==this.generation){URL.revokeObjectURL(d.track.mediaURL);return}d.objectURL=d.track.mediaURL}if(d.track.kind==='music'&&!d.track.stamp&&window.resolveAutomaticStamp){d.track.stamp=window.resolveAutomaticStamp(d.track)}d.voiceLevel.gain.setValueAtTime(d.track.kind==='voice'||d.track.kind==='news'?state.settings.voiceVolume*(window.catarinaMixer?.gainFactor('voice')??1):1,this.ctx.currentTime);d.segment.setLoop(programLoop(d.track));await d.segment.prepare(d.track,d.track.mediaURL||('/api/media/'+encodeURIComponent(d.track.id)));if(gen!==this.generation){d.segment.stop();return}
   if(d.track.isChorus&&d.segment.clampedChorus)toast('Refrão ajustado à duração real do arquivo. Confira novamente a marcação dessa música.',true);
   const fade=old&&crossfade?Math.max(0,Math.min(transitionOverlap(old.track,d.track),playbackRemaining(old))):0;
   const attack=transitionAttack(d.track,fade);
   // Zero attack must be audible from the first sample, not only after
   // audio.play() resolves (which may delay the cut-in in some browsers).
   d.gain.gain.cancelScheduledValues(this.ctx.currentTime);d.gain.gain.setValueAtTime(attack>0?0:1,this.ctx.currentTime);
   await d.audio.play();
   if(gen!==this.generation){d.segment.stop();d.audio.pause();return}
   const transitionAt=this.ctx.currentTime;
   d.gain.gain.cancelScheduledValues(transitionAt);d.gain.gain.setValueAtTime(attack>0?0:1,transitionAt);
   if(attack>0)d.gain.gain.linearRampToValueAtTime(1,transitionAt+Math.max(.01,attack));
   if(Number.isFinite(d.audio.duration)&&d.audio.duration>0&&Math.abs(d.track.duration-d.audio.duration)>0.1){d.track.duration=d.audio.duration;this.saveDuration(d.track)}
   // A play() promise resolving does not prove the MP3 is healthy: some
   // decoders report an error immediately afterwards. Clear the consecutive
   // failure counter only after sustained playback or a natural finish.
   d.started=true;d.fadeOutArmed=false;d.failureCleared=false;
   if(d.track.kind==='jingle'&&d.entry?.blockKind==='musical'&&old?.track?.kind==='music'&&old.entry?.blockId===d.entry.blockId)this.previousMusicalTrack=old.track;
   else if(d.track.kind==='music'||d.entry?.blockKind!=='musical')this.previousMusicalTrack=null;
   // History is serialized by eventChain, but starting the next deck must
   // not wait for the log request to reach disk/network. Especially short
   // vinhetas can finish before a slow logging request returns.
   this.active=d;this.mode='playing';d.stamp.begin();this.event('inicio',d.track,'programa',d.entry.source,d.entry);
   if(old?.track){
    if(fade>0&&!playbackDone(old)){const t=this.ctx.currentTime;old.gain.gain.cancelScheduledValues(t);old.gain.gain.setValueAtTime(old.gain.gain.value,t);old.gain.gain.linearRampToValueAtTime(0,t+fade);clearTimeout(this.fadeTimer);this.fadeTimer=setTimeout(()=>this.finish(old,'transicao'),fade*1000)}
    else this.finish(old,playbackDone(old)?'fim':'interrompido');
   }
   await this.voiceBed.start(d);if(gen!==this.generation)return;
   this.duck();await refresh();
  }catch(e){
   if(gen!==this.generation)return;
   if(e.hold){await this.hold(state.holdEntry)}
   else if(crossfade&&e.status===409){/* Aguarda o término da música antes de comandos e locuções. */}
   else if(d?.track&&gen===this.generation){d.segment?.stop();d.audio.pause();d.logged=true;this.event('erro',d.track,'programa','Não foi possível iniciar o arquivo: '+e.message,d.entry,playbackElapsed(d));toast('Falha ao abrir '+d.track.title+'. '+e.message,true);if(!isGeneratedSpeechEntry(d.entry))this.failureCount++;shouldRetry=shouldRetryPlaybackFailure(this.failureCount,this.automatic);
    if(!shouldRetry){this.mode=this.active&&!this.active.audio.paused?'playing':'stopped';banner('Reprodução interrompida após falhas. Confira os arquivos e a fila.','audio')}
   }else if(!crossfade&&this.automatic&&state?.queue?.[0]?.trackId==='@REFRAO'&&e.message?.startsWith('REFRAO:')){
    // An invalid optional teaser must never hold up an automated broadcast.
    // Remove just the broken command, log it and continue the remaining queue.
    const broken=state.queue[0];try{await api('queue',{action:'remove',entryId:broken.id});await this.event('erro',COMMANDS['@REFRAO'],'programa',e.message,broken);await refresh();toast(e.message+' O comando foi pulado; a programação continua.',true);shouldRetry=state.queue.length>0}catch(skipError){banner('Refrão inválido; confira a fila: '+skipError.message,'audio')}
   }else{if(!this.active||playbackDone(this.active)){this.mode='stopped';this.active=null}if(!crossfade)toast(e.message,true)}
  }finally{if(this.takeRequest===takeRequest)this.takeRequest=null;this.busy=false;this.updateUI();if(this.pendingHard){this.pendingHard=false;if(shouldResumePendingSchedule(this.automatic,this.mode,state?.pauseHold))setTimeout(()=>this.hardAdvance(),0)}else if(this.pendingAdvance){this.pendingAdvance=false;if(this.automatic&&this.mode==='playing'&&(this.active&&playbackDone(this.active)))setTimeout(()=>this.next(false),0)}}
  if(shouldRetry)setTimeout(()=>this.next(false),300);
 }
 async hardAdvance(){if(this.nativeOfficial)return this.nativeHardAdvance();if(this.mode==='held'||state.pauseHold)return;if(this.busy){this.pendingHard=true;return}this.generation++;clearTimeout(this.fadeTimer);if(this.active?.segment?.loop&&!state?.queue?.length){this.finish(this.active,'interrompido');this.active=null;this.mode='stopped';this.duck();this.updateUI();return}/* Mantenha o áudio atual até o próximo iniciar de verdade. */await this.next(false)}
 async saveDuration(t){if(t.id?.startsWith('@'))return;try{await api('durations',{items:[{id:t.id,duration:t.duration}]})}catch(e){toast('Duração não salva: '+e.message,true)}}
 finish(d,action){if(!d||!d.track)return;d.stamp?.stop('interrompido');this.voiceBed.finish(d,action);d.segment?.stop();d.audio.pause();if(d.started&&!d.logged){d.logged=true;this.event(action,d.track,'programa','',d.entry,playbackElapsed(d))}d.gain.gain.cancelScheduledValues(this.ctx.currentTime);d.gain.gain.setValueAtTime(0,this.ctx.currentTime);if(d!==this.active){d.track=null;d.started=false}this.updateUI()}
 ended(d){if(!d.track||d.logged)return;if(d===this.active)this.failureCount=0;this.finish(d,'fim');if(d===this.active){if(this.automatic&&this.mode==='playing'){if(this.busy)this.pendingAdvance=true;else this.next(false);}else{this.mode='stopped';this.active=null;this.duck();this.updateUI()}}}
 failed(d){
  if(!d.track||d.logged)return;
  const title=d.track.title,wasActive=d===this.active;
  d.stamp?.stop('interrompido');this.voiceBed.finish(d,'erro');d.segment?.stop();d.logged=true;
  // Logging must never hold the next track hostage if the decoder fails.
  this.event('erro',d.track,'programa','Arquivo ausente, inválido ou codec indisponível',d.entry,playbackElapsed(d));
  d.audio.pause();toast('Erro na reprodução de '+title,true);
  if(wasActive){
   this.mode='stopped';this.active=null;if(!isGeneratedSpeechEntry(d.entry))this.failureCount++;
   if(shouldRetryPlaybackFailure(this.failureCount,this.automatic)){
    clearTimeout(this.failureRetryTimer);
    const generation=this.generation;
    const retry=()=>{
     if(generation!==this.generation||!this.automatic||this.mode!=='stopped'||state?.pauseHold)return;
     if(this.busy){this.failureRetryTimer=setTimeout(retry,150);return}
     this.failureRetryTimer=null;void this.next(false);
    };
    this.failureRetryTimer=setTimeout(retry,150);
   }else banner('Reprodução parada após falhas consecutivas. Confira os arquivos e a saída de áudio.','audio');
  }
  this.updateUI();
 }
 stopAll(reason='Parada manual'){
  if(this.nativeOfficial)this.nativeStop?.(reason);
  this.cartAutoGeneration++;this.cartAutoHops=0;
  this.takeRequest?.abort();this.takeRequest=null;this.pendingHard=false;this.pendingAdvance=false;this.generation++;clearTimeout(this.fadeTimer);clearTimeout(this.failureRetryTimer);this.failureRetryTimer=null;for(const d of this.decks){this.finish(d,'interrompido');d.track=null;d.started=false;d.audio.removeAttribute('src');d.audio.load();if(d.objectURL){URL.revokeObjectURL(d.objectURL);d.objectURL=null}}this.active=null;this.previousMusicalTrack=null;this.mode=state?.pauseHold?'held':'stopped';this.stopOverlay('interrompido');this.stopBed('interrompido');this.stopPreview('interrompido');if(this.router)for(const name of ['official','buttons','cue','aux'])this.router.stop(name);this.failureCount=0;this.gradeFaded=false;this._gradeTarget=undefined;this.applySettings();this.duck();this.updateUI();window.catarinaMixer?.render?.();if(reason!=='Parada manual')toast(reason,true)
 }
 async playOverlay(id,preview=false,cartIndex=null,fromSequence=false){
  if(preview)return this.playPreview(id);
  if(!fromSequence){this.cartAutoGeneration++;this.cartAutoHops=0}
  if(this.overlayTrack?.id===id&&this.overlayCart===cartIndex){this.stopOverlay('interrompido');return}
  await this.ensure();this.stopOverlay('interrompido');
  const configured=cartIndex!==null?cartOption(cartIndex).outputDevice||'':'';
  const useAux=configured==='@aux';this.overlayOnAux=useAux;
  const outputDevice=!configured?state.settings.buttonsDevice:configured==='@windows'?'':configured;
  if(useAux)await this.router.start('aux',state.settings);
  else await this.router.start('buttons',{...state.settings,buttonsDevice:outputDevice});
  if(this.overlayButtonGate)this.overlayButtonGate.gain.value=useAux?0:1;
  if(this.overlayAuxGate)this.overlayAuxGate.gain.value=useAux?1:0;
  const t=track(id);if(!t)throw new Error('Áudio não encontrado.');this.overlayTrack=structuredClone(t);this.overlayCart=cartIndex;this.overlaySegment.setLoop(cartIndex!==null&&cartOption(cartIndex).loop);const current=this.overlayTrack;this.applySettings();this.duck();
  try{await this.overlaySegment.prepare(t,'/api/media/'+encodeURIComponent(id));if(this.overlayTrack!==current)return;await this.overlay.play();if(this.overlayTrack!==current)return;await this.event('inicio',t,'cart','Botão · saída BOTÕES'+(cartIndex!==null?' · botão '+(cartIndex+1):'')+(this.overlaySegment.loop?' · LOOP':''))}catch(e){if(this.overlayTrack!==current)return;this.stopOverlay('erro');throw new Error('Não foi possível reproduzir o botão. Verifique o arquivo e seu formato.')};renderCarts();
 }
 async playPreview(id,override=null,position=null){await this.ensure();if(this.previewTrack?.id===id&&!override){this.stopPreview('interrompido');return}this.stopPreview('interrompido');const original=track(id);if(!original)throw new Error('Áudio não encontrado.');const t={...structuredClone(original),...(override||{})};this.previewTrack=t;try{await Promise.all([this.router.start('cue',state.settings),this.previewSegment.prepare(t,'/api/media/'+encodeURIComponent(id),position)]);if(this.previewTrack!==t)return;await this.preview.play();if(this.previewTrack!==t)return;await this.event('inicio',t,'pre-escuta','Saída de pré-escuta configurada')}catch(e){if(this.previewTrack!==t)return;this.stopPreview('erro');throw new Error('Falha na pré-escuta: '+e.message)}this.updateUI()}

 stopPreview(action='interrompido'){this.cueRequestToken=(this.cueRequestToken||0)+1;if(!this.preview)return;const t=this.previewTrack;this.previewSegment?.stop();this.preview.pause();this.previewTrack=null;if(t?.objectURL)URL.revokeObjectURL(t.mediaURL);if(t)this.event(action,t,'pre-escuta');this.updateUI()}
 stopOverlay(action){if(!this.overlay)return;const t=this.overlayTrack,index=this.overlayCart,serial=this.cartAutoGeneration;this.overlaySegment?.stop();this.overlay.pause();this.overlayTrack=null;this.overlayCart=null;this.overlayOnAux=false;if(this.overlayButtonGate)this.overlayButtonGate.gain.value=1;if(this.overlayAuxGate)this.overlayAuxGate.gain.value=0;if(t)this.event(action,t,'cart');if(state)this.applySettings();this.duck();if(state)renderCarts();if(t&&action==='fim'&&index!==null&&index!==undefined&&!cartOption(index).loop&&cartOption(index).next)setTimeout(()=>this.advanceCart(index,serial),0)}
 async advanceCart(index,serial){
  if(serial!==this.cartAutoGeneration||this.overlayTrack||!state)return;
  const next=cartOption(index).next;
  if(next==='program'){
   if(this.mode==='playing')return; // Do not restart the program if it is already on air.
   try{
    const first=state.queue?.[0],skipping=state.pauseHold||this.mode==='held'||first?.trackId==='@PAUSA'||entryTrack(first)?.kind==='jingle';
    if(skipping){await api('resume-cart',{});await refresh();if(this.mode==='held')this.mode='stopped'}
    if(this.mode==='paused'&&this.active?.track?.kind==='jingle'){await this.hardAdvance();return}
    await this.playPause();
   }catch(error){toast('Não foi possível iniciar a programação: '+error.message,true)}
   return;
  }
  if(!['up','down','left','right'].includes(next))return;
  if(++this.cartAutoHops>12){toast('Sequência de botões interrompida após 12 disparos para evitar ciclo sem fim.',true);return}
  const neighbor=cartNeighbor(index,next);
  if(neighbor<0||!cartTrackId(neighbor)){toast('Sequência encerrada: não há áudio no botão indicado pela seta.',true);return}
  try{await this.playOverlay(cartTrackId(neighbor),false,neighbor,true)}catch(error){toast('Falha ao avançar para o botão '+(cartLocalIndex(neighbor)+1)+': '+error.message,true)}
 }
 async toggleBed(){await this.ensure();if(this.bedTrack){this.stopBed('interrompido');return}await this.router.start('official',state.settings);const t=track($('bedSelect').value);if(!t)throw new Error('Selecione uma trilha de fundo.');this.bedTrack=structuredClone(t);const current=this.bedTrack;this.duck();try{await this.bedSegment.prepare(t,'/api/media/'+encodeURIComponent(t.id));if(this.bedTrack!==current)return;await this.bed.play();if(this.bedTrack!==current)return;await this.event('inicio',t,'trilha','Repetição contínua · saída OFICIAL')}catch{if(this.bedTrack!==current)return;this.stopBed('erro');throw new Error('Não foi possível abrir a trilha.')};setBedTogglePlaying(true)}
 async startReadingBed(){
  const id=this.readingBedId,t=track(id);if(!t||t.kind!=='bed')throw new Error('Trilha cadastrada não disponível.');
  await this.ensure();await this.router.start('official',state.settings);
  if(this.bedTrack)this.stopBed('interrompido');
  this.bedTrack=structuredClone(t);const current=this.bedTrack;this.readingBedOwned=true;this.duck();
  try{await this.bedSegment.prepare(t,'/api/media/'+encodeURIComponent(t.id));if(this.bedTrack!==current)return;await this.bed.play();if(this.bedTrack!==current)return;await this.event('inicio',t,'trilha','Trilha da leitura ao vivo · saída OFICIAL')}
  catch(error){if(this.bedTrack===current)this.stopBed('erro');this.readingBedOwned=false;throw error}
  setBedTogglePlaying(true);
 }
 async toggleReadingBed(){if(!state.pauseHold||!state.holdEntry?.trackId?.startsWith('@LEITURA:'))return;if(this.readingBedOwned){this.stopBed('interrompido');this.readingBedOwned=false;return}if(!this.readingBedId)throw new Error('Configure uma trilha no cadastro deste TXT.');await this.startReadingBed()}
 stopBed(action){if(!this.bed)return;this.voiceBed.cancel();const t=this.bedTrack;this.bedSegment?.stop();this.bed.pause();this.bedTrack=null;this.readingBedOwned=false;if(t)this.event(action,t,'trilha');setBedTogglePlaying(false);this.duck()}
 updateUI(){
  if(!state)return;updateTopTimers(this);const d=this.active;const held=this.mode==='held'||state.pauseHold,playing=this.mode==='playing'&&d&&!d.audio.paused;
  const playCaption=playing?'Ⅱ Pausar fila':held?'▶ PLAY — continuar':this.mode==='paused'?'▶ Retomar':'▶ Iniciar';
  if(typeof window.catarinaUpdatePlayButton==='function')window.catarinaUpdatePlayButton({playing,held,paused:this.mode==='paused',caption:playCaption});
  else $('play').textContent=playCaption;
  $('play').disabled=!leaseReady||this.busy;
  $('next').disabled=!leaseReady||this.busy||held;$('disc').classList.toggle('spinning',!!playing);$('playStatus').textContent=this.busy?'CARREGANDO':held?'PAUSA DA GRADE':playing?'EM REPRODUÇÃO':this.mode==='paused'?'PAUSADO':'PARADO';$('playStatus').className='status '+(playing?'playing':held||this.mode==='paused'?'paused':'');
  const bedLoop=loopingBedOnAir(d);
  document.querySelector('.playout-panel')?.classList.toggle('playout-bed-loop',bedLoop);
  const discSymbol=$('disc')?.querySelector?.('span');if(discSymbol)discSymbol.textContent=bedLoop?'↻':'♫';
  if(d?.track){$('nowTitle').textContent=musicDisplayName(d.track);$('nowArtist').textContent=d.track.kind==='music'?'Música · '+(d.entry?.source||'Arquivo local'):d.track.artist||d.entry?.source||'Arquivo local';$('nowKind').textContent=bedLoop?'↻ TRILHA EM LOOP · '+(this.mode==='paused'?'PAUSADA':'REPETINDO'):kinds[d.track.kind].toUpperCase()}else{$('nowTitle').textContent=held?'PAUSA — aguardando PLAY':'A próxima música começa aqui.';$('nowArtist').textContent=held?'A programação continua quando você apertar PLAY.':state.tracks.length?'Monte sua fila e clique em Iniciar.':'Importe seus áudios e organize a fila.';$('nowKind').textContent=held?'COMANDO DA GRADE':'PRONTO PARA COMEÇAR'}
  renderThreeDecks(this);
  if($('cueTitle'))$('cueTitle').textContent=this.previewTrack?.title||'Pré-escuta parada';
  if($('queueCueTitle'))$('queueCueTitle').textContent=this.previewTrack?.title||'Selecione ◖ Ouvir em um áudio da fila';
  renderStampIndicators(this);
  if(this.transportBusy){$('play').disabled=true;$('next').disabled=true}
 }
 // O VU precisa de 100 ms; os calculos da agenda inteira nao. Evita
 // percorrer a fila completa dez vezes por segundo em notebooks de estudio.
 frameTopTimers(){const now=performance.now();if(this._lastTopTimersFrame&&now-this._lastTopTimersFrame<500)return;this._lastTopTimersFrame=now;updateTopTimers(this)}
 frame(){
  if(this.nativeOfficial){this.nativeFrame?.();audioEditor?.frame();window.catarinaMixer?.updateMeters();window.catarinaAnalogVU?.update(this);this.frameTopTimers();followProgramPosition(this);return;}
  if(state){for(const d of this.decks)d.stamp?.tick();this.frameTopTimers();followApproachingChange(this);audioEditor?.frame();if(typeof primeChorusAhead==='function')primeChorusAhead(this);if(typeof primeNextAudioAhead==='function')primeNextAudioAhead(this)}
  window.catarinaMixer?.updateMeters();window.catarinaAnalogVU?.update(this);followProgramPosition(this);
  const d=this.active;if(d?.track){const len=playbackLength(d),pos=playbackElapsed(d),remaining=playbackRemaining(d);$('elapsed').textContent=duration(pos||0)==='--:--'?'00:00':duration(pos);$('remaining').textContent=d.segment.loop?'↻ LOOP':'−'+duration(remaining);$('seekFill').style.width=(Number.isFinite(len)&&len>0?Math.min(100,Math.max(0,d.audio.currentTime-playbackStart(d))/len*100):0)+'%';
   if(this.mode==='playing'&&!d.audio.paused&&!d.segment.loop){
    if(!d.failureCleared&&pos>=2){this.failureCount=0;d.failureCleared=true}
    const fadeOut=trackFade(d.track,'fadeOut');if(!d.fadeOutArmed&&fadeOut>0&&Number.isFinite(remaining)&&remaining<=fadeOut){d.fadeOutArmed=true;const at=this.ctx.currentTime;d.gain.gain.cancelScheduledValues(at);d.gain.gain.setValueAtTime(d.gain.gain.value,at);d.gain.gain.linearRampToValueAtTime(0,at+remaining)}
    const nextEntry=state.queue[0],next=entryTrack(nextEntry),safe=nextEntry&&next&&next.kind!=='pause'&&next.kind!=='reading'&&next.kind!=='missing'&&nextEntry.trackId!=='@HC'&&next.kind!=='bed'&&(!nextEntry.trackId.startsWith('@TTS:')&&!nextEntry.trackId.startsWith('@SMART:')||nextEntry.speech?.trackId);
    const overlap=safe?transitionOverlap(d.track,next):0;
    // The UI clock runs every 100 ms. A 60 ms anticipation window can be
    // missed altogether by one frame, causing the next deck to start loading
    // after SEGUE. Allow 160 ms so the request is dispatched before the cue;
    // the explicit SEGUE timestamp itself remains unchanged.
    const marker=transitionCue(d.track,playbackEnd(d),next),manualSegue=Number(d.track.edit?.segue)>0,autoSegue=automaticSegueLead(d.track,next),lead=.16;
    if(this.automatic&&safe&&!d.crossfadeTried&&(overlap>0||autoSegue>0||manualSegue)&&d.audio.currentTime>=marker-lead&&remaining>0&&!this.busy){d.crossfadeTried=true;this.next(true)}
   }
  }else{$('elapsed').textContent='00:00';$('remaining').textContent='−00:00';$('seekFill').style.width='0%'}
 }
}
const engine=new AudioEngine();

function renderAll(){studioLayout.sync(state.studioLayout);renderClockSettings();renderSpeechCommands();renderSmartDJ();renderStudioPromptShelf();if(typeof renderLiveReadingCards==='function')renderLiveReadingCards();renderProgramTemplates();renderAudioFolders();renderCampaigns();renderTTSInstructionList();renderQueue();renderLibrary();renderCarts();renderBed();renderSchedules();renderRouteSummary();renderExplorerRoots();$('master').value=Math.round(state.settings.master*100);$('masterLabel').textContent=Math.round(state.settings.master*100)+'%';engine.applySettings();engine.updateUI();if(typeof syncLiveReadingDialog==='function')syncLiveReadingDialog()}
function renderQueue(){
 // Replacing queue DOM nodes while the DJ drags a song cancels the browser's
 // drop gesture or changes its target. Keep audio/state updates running, but
 // postpone the visible rebuild until the mouse is released.
 if(window.catarinaQueueDragging){window.catarinaQueueNeedsRender=true;return}
 window.catarinaQueueNeedsRender=false;renderProgramQueue();
}
function renderLibrary(){
 const term=$('search').value.toLocaleLowerCase('pt-BR'),kind=$('filterKind').value;libraryFiltered=state.tracks.filter(t=>(!kind||t.kind===kind)&&(!term||((t.code||'')+' '+t.title+' '+t.artist).toLocaleLowerCase('pt-BR').includes(term)));const rows=libraryFiltered.slice(0,200);
 $('libraryCount').textContent=state.tracks.length;$('libraryRows').innerHTML=rows.length?rows.map(t=>`<tr draggable="true" data-drag-track="${esc(t.id)}"><td><code class="file-code">${esc(t.code)}</code></td><td><strong>${esc(musicDisplayName(t))}</strong><small>${esc(t.kind==='music'?'Música':t.artist||'Sem artista / origem')}</small></td><td><span class="pill">${esc(kinds[t.kind])}</span>${t.edit?'<small>✂ Trecho · '+Math.round(trackGain(t)*100)+'%</small>':''}${t.stamp?'<small>⌖ Carimbo · '+esc(String(t.stamp.at).replace('.',','))+' s</small>':''}</td><td>${duration(trackDuration(t))}</td><td><button class="mini" data-add="${esc(t.id)}" aria-label="Adicionar à fila">＋ Fila</button> <button class="mini" data-preview="${esc(t.id)}">Pré-escuta</button> <button class="mini" data-edit="${esc(t.id)}">Editar</button></td></tr>`).join(''):`<tr><td colspan="5"><div class="empty-state"><span class="empty-icon">♫</span><strong>${state.tracks.length?'Nenhum resultado.':'Vamos montar o seu acervo?'}</strong>${state.tracks.length?'Tente outro título, artista ou categoria.':'Importe uma pasta do computador ou experimente os áudios de teste.'}<br><button data-open-import>＋ Importar áudios</button></div></td></tr>`;
 $('libraryNote').textContent=libraryFiltered.length>200?`Mostrando 200 de ${libraryFiltered.length} resultados. Use a busca para refinar.`:`${libraryFiltered.length} áudio(s). A pré-escuta usa a saída exclusiva configurada e funciona durante a programação.`;
}
function renderBed(){const selected=$('bedSelect').value;$('bedSelect').innerHTML=options(state.tracks.filter(t=>t.kind==='bed'),'Selecione uma trilha');if(track(selected))$('bedSelect').value=selected}
function renderSchedules(){
 $('scheduleCards').innerHTML=state.schedules.length?state.schedules.map(s=>{const legacy=s.trackIds?.some(commercialScheduleReference);return `<article class="panel schedule-card block-kind-${blockKindForRefs(s.trackIds)}"><div class="schedule-clock">${esc(s.at)}</div><h3>${esc(s.name)}</h3><small class="schedule-kind-label">${legacy?'COMERCIAL ANTIGO · GERENCIAR NO CATARINA MAPA':esc(blockKindLabel(blockKindForRefs(s.trackIds)))}</small><p>${s.days.map(d=>dayNames[d]).join(' · ')}<br>${s.trackIds.length} áudio(s) · ${s.enabled?'Ativo':'Pausado'}<br>${s.from?'De '+esc(s.from.split('-').reverse().join('/')):'Sem data inicial'}${s.until?' até '+esc(s.until.split('-').reverse().join('/')):''}</p><div class="actions">${legacy?'':`<button data-edit-schedule="${esc(s.id)}">Editar</button>`}<button data-toggle-schedule="${esc(s.id)}">${s.enabled?'Pausar':'Ativar'}</button><button class="danger" data-remove-schedule="${esc(s.id)}">Excluir</button></div></article>`}).join(''):`<article class="panel empty-state"><span class="empty-icon">🎙</span><strong>Nenhuma locução agendada.</strong>Cadastre TTS ou comandos para executar por horário. Os comerciais são programados no Catarina MAPA.<br><button id="emptyNewSchedule">＋ Agendar locução/TTS</button></article>`;
}
function renderSettings(){const s=state.settings;renderClockSettings(true);renderAutomationSettings();renderOutputSelectors();if(typeof renderGradeRules==='function')renderGradeRules();$('setCrossfade').value=s.crossfade;$('setFadeIn').value=s.fadeIn;$('setFadeOut').value=s.fadeOut;$('setDuck').value=Math.round(s.duck*100);$('setBed').value=Math.round(s.bed*100);$('setRepeat').value=s.repeatMinutes;$('setAutoFill').checked=false;$('setAutoFill').disabled=true;$('dataDir').textContent=server.dataDir;$('buildInfo').textContent='Catarina Automação '+server.version+' · '+server.platform}
async function showView(name){if(!$('view-'+name))name='studio';currentView=name;document.body.dataset.view=name;document.querySelectorAll('.view').forEach(v=>v.hidden=v.id!=='view-'+name);document.querySelectorAll('.nav').forEach(b=>b.classList.toggle('active',b.dataset.view===name));const labels={studio:['CENTRAL DE OPERAÇÃO','Estúdio'],library:['BIBLIOTECA LOCAL','Acervo de áudios'],schedules:['PROGRAMAÇÃO POR HORÁRIO','Roteiros e grade'],voices:['VOZES SINTÉTICAS','Locutores TTS'],smart:['ROTEIROS E DROPS','Locutor Inteligente'],history:['ACOMPANHAMENTO','Histórico'],settings:['SEU JEITO DE OPERAR','Ajustes']};$('pageKicker').textContent=labels[name][0];$('pageTitle').textContent=labels[name][1];history.replaceState(null,'','#name'.replace('name',name));if((name==='studio'||name==='library')&&!CATARINA_REMOTE_VIEW){explorerMount(name);if(!explorer.loaded)await browseFolder('');renderExplorerRoots()}if(name==='settings'){renderSettings();try{await detectOutputs()}catch(e){$('outputDeviceHint').textContent=e.message}}if(name==='schedules'){renderAutomationSettings();await refreshTextPlan()}studioLayout.viewChanged(name);if(name==='studio')requestAnimationFrame(scrollToProgram);if(name==='history')await loadHistory();if(name==='smart')renderSmartDJ();if(name==='voices'){renderVoices();await loadCredentialState();if($('ttsProvider').value==='windows'&&!voiceList.length)await loadVoices()}}
async function loadHistory(){const events=await api('history');const actionNames={inicio:'Início',fim:'Fim natural',transicao:'Fim por transição',interrompido:'Interrompido',erro:'Falha',pausa:'Pausa',retomada:'Retomada',silencio:'Sem áudio',pausa_grade:'PAUSA da grade',play_grade:'PLAY do operador'};$('historyRows').innerHTML=events.length?events.reverse().map(e=>`<tr><td>${esc(new Date(e.time).toLocaleString('pt-BR'))}</td><td>${esc(actionNames[e.action]||e.action)}</td><td>${esc(e.title||'—')}</td><td>${esc(e.channel)}</td><td>${esc(e.detail||'—')}</td></tr>`).join(''):'<tr><td colspan="5" class="empty-state">Os eventos aparecem quando você começa a operar.</td></tr>'}
async function loadVoices(){try{const data=await api('voices');voiceList=data.voices;localAvailable=data.localAvailable;$('localVoiceHint').textContent=localAvailable?'As vozes locais funcionam sem internet e são as instaladas no Windows.':'Nenhuma voz local disponível neste ambiente. No Windows, instale um pacote de fala compatível com System.Speech ou escolha OpenAI.'}catch(e){$('localVoiceHint').textContent=e.message}renderVoices()}
const googleVoiceNames=['Charon','Zephyr','Puck','Kore','Fenrir','Leda','Orus','Aoede','Callirrhoe','Autonoe','Enceladus','Iapetus','Umbriel','Algieba','Despina','Erinome','Algenib','Rasalgethi','Laomedeia','Achernar','Alnilam','Schedar','Gacrux','Pulcherrima','Achird','Zubenelgenubi','Vindemiatrix','Sadachbia','Sadaltager','Sulafat'];
function renderVoices(){const provider=$('ttsProvider').value,cloud=provider!=='windows',voiceSelect=$('ttsVoice');if(voiceSelect.dataset.provider)ttsVoiceMemory[voiceSelect.dataset.provider]=voiceSelect.value;renderCredentialState();$('cloudFields').hidden=!cloud;$('googleFields').hidden=provider!=='google';$('localVoiceHint').hidden=provider!=='windows';$('cloudHint').textContent=provider==='google'?'O texto e as instruções são enviados ao Google. A chave fica salva e protegida neste computador quando você a salva ou gera uma locução. Limites e cobrança dependem da sua conta Gemini API.':'O texto é enviado à OpenAI. A API tem cobrança própria, separada do ChatGPT. A chave fica salva e protegida neste computador quando você a salva ou gera uma locução.';
 if(provider==='google'){$('ttsVoice').innerHTML=googleVoiceNames.map(n=>`<option value="${n}">${n}</option>`).join('')}
 else if(provider==='openai'){$('ttsVoice').innerHTML=['onyx','coral','marin','cedar','alloy','ash','ballad','echo','fable','nova','sage','shimmer','verse'].map(n=>`<option value="${n}">${n}</option>`).join('')}
 else{$('ttsVoice').innerHTML=voiceList.length?voiceList.map(v=>`<option value="${esc(v.name)}">${esc(v.name)} · ${esc(v.culture)}</option>`).join(''):'<option value="">Voz padrão do Windows</option>';const pt=voiceList.find(v=>v.culture==='pt-BR');if(pt)$('ttsVoice').value=pt.name}if(Array.from(voiceSelect.options).some(o=>o.value===ttsVoiceMemory[provider]))voiceSelect.value=ttsVoiceMemory[provider];voiceSelect.dataset.provider=provider;syncTTSVoiceContext()}

function openEdit(id){const t=track(id);if(!t)return;$('editId').value=id;$('editTitle').value=t.title;$('editCode').value=t.code||'';$('editBed').innerHTML=bedOptions(true);$('editBed').value=t.bedId||'';$('editArtist').value=t.artist;$('editKind').innerHTML=Object.entries(kinds).filter(([k])=>k!=='pause').map(([k,v])=>`<option value="${k}">${v}</option>`).join('');$('editKind').value=t.kind;$('editPath').textContent=t.path;if(!$('editDialog').open)$('editDialog').show();audioEditor.open(t);openStampEditor(t)}
function commercialScheduleReference(id){return id?.startsWith('@COMGRUPO:')||entryTrack({trackId:id})?.kind==='commercial'}
function openSchedule(id){const s=state.schedules.find(s=>s.id===id);if(s?.trackIds?.some(commercialScheduleReference)){toast('O Catarina MAPA administra os horários comerciais. Você ainda pode desativar ou excluir este agendamento antigo.',true);return}$('scheduleDialogTitle').textContent=s?'Editar locução/agendamento':'Agendar locução/TTS';$('scheduleId').value=s?.id||'';$('scheduleName').value=s?.name||'';$('scheduleTime').value=s?.at||'08:00';$('scheduleFrom').value=s?.from||'';$('scheduleUntil').value=s?.until||'';$('scheduleEnabled').checked=s?.enabled??true;$('scheduleHard').checked=s?.hardStart??false;$('scheduleDays').innerHTML=dayNames.map((n,d)=>`<label><input type="checkbox" value="${d}" ${(s?s.days.includes(d):true)?'checked':''}>${n}</label>`).join('');$('scheduleTrack').innerHTML=options([...Object.values(COMMANDS),...speechCommandTracks(),...smartCommandTracks(),...(state.readings||[]).map(p=>readingTrack('@LEITURA:'+p.code)),...(state.audioFolders||[]).map(p=>folderTrack("@PASTA:"+p.id)),...state.tracks].filter(t=>t.kind!=='commercial'&&!String(t.id||'').startsWith('@COMGRUPO:')),'Escolha uma locução, TTS ou comando…');blockTracks=[...(s?.trackIds||[])];renderBlock();$('scheduleDialog').showModal()}
function renderBlock(){$('scheduleTracks').innerHTML=blockTracks.map((id,i)=>`<li><div><strong>${esc(codedTitle(entryTrack({trackId:id})))}</strong><button type="button" class="mini" data-block-up="${i}" aria-label="Subir">↑</button><button type="button" class="mini" data-block-remove="${i}" aria-label="Remover">×</button></div></li>`).join('')}

document.addEventListener('click',async e=>{
 const b=e.target.closest('button,a[data-view]');if(!b)return;
 try{
  if(b.dataset.view){await showView(b.dataset.view);return}
  if(b.dataset.close){$(b.dataset.close).close();return}
  if('openImport' in b.dataset){$('importDialog').showModal();return}
  if(b.dataset.add){if(e.detail>1)return;await insertQueueReferences([b.dataset.add]);toast('Áudio adicionado à fila.');return}
  if(b.dataset.preview){await engine.playOverlay(b.dataset.preview,true);return}
  if(b.dataset.edit){openEdit(b.dataset.edit);return}
  if(b.dataset.queue){if(b.dataset.queue==='up'){await moveQueueUp(b.dataset.id)}else await change('queue',{action:b.dataset.queue==='remove'?'remove':'move',entryId:b.dataset.id,direction:1});return}
  if(b.dataset.cart!==undefined){if(Date.now()-(window.lastAudioDropAt||0)<400)return;const i=Number(b.dataset.cart);await triggerCart(i);return}
  if(b.dataset.editSchedule){openSchedule(b.dataset.editSchedule);return}
  if(b.dataset.toggleSchedule){const s=state.schedules.find(s=>s.id===b.dataset.toggleSchedule);await change('schedule',{schedule:{...s,enabled:!s.enabled}});return}
  if(b.dataset.removeSchedule){const s=state.schedules.find(s=>s.id===b.dataset.removeSchedule);if(await appConfirm('Excluir o bloco “'+s.name+'”?',{title:'Excluir agendamento',danger:true,confirmLabel:'Excluir bloco'}))await change('schedule',{schedule:s,remove:true});return}
  if(b.dataset.blockRemove!==undefined){blockTracks.splice(Number(b.dataset.blockRemove),1);renderBlock();return}
  if(b.dataset.blockUp!==undefined){const i=Number(b.dataset.blockUp);if(i>0)[blockTracks[i-1],blockTracks[i]]=[blockTracks[i],blockTracks[i-1]];renderBlock();return}
  switch(b.id){
   case 'play':await engine.playPause();break;
   case 'next':if(!engine.transportBusy)await engine.hardAdvance();break;
   case 'stop':if(!await appConfirm('Deseja realmente PARAR TODAS AS REPRODUÇÕES?\n\nA programação, os disparos rápidos, a pré-escuta e os demais áudios serão interrompidos. Os arquivos e a grade serão preservados.',{title:'Parar todas as reproduções',danger:true,confirmLabel:'Parar tudo'}))break;engine.stopAll();await engine.eventChain;await change('queue',{action:'align-clock'});engine.mode='stopped';engine.updateUI();selectedQueueID='';scrollToProgram(true);break;
   case 'clearQueue':if(visibleQueueEntries().length&&await appConfirm('Limpar os próximos áudios? O áudio atual continua tocando.',{title:'Limpar próximos áudios',danger:true,confirmLabel:'Limpar fila'}))await change('queue',{action:'clear'});break;
   case 'clearPlayed':if(state.played?.length&&await appConfirm('Limpar os itens JÁ TOCOU da grade? O histórico de operações será preservado.',{title:'Limpar já tocou',danger:true,confirmLabel:'Limpar histórico visual'}))await busy(b,async()=>{await api('played/clear',{});await refresh();toast('Lista JÁ TOCOU limpa. Histórico preservado.');});break;
   case 'configureCarts':openCarts();break;
   case 'bedToggle':await engine.toggleBed();break;
   case 'detectOutputs':await busy(b,async()=>{await detectOutputs(true);toast('Placas identificadas. Escolha os destinos e salve.');});break;
   case 'importButton':$('importDialog').showModal();break;
   case 'browseFolder':await busy(b,async()=>{const r=await api('pick-folder',{});if(r.path)$('folderPath').value=r.path});break;
   case 'importM3U':{const path=await appPrompt('Cole o caminho completo de uma lista M3U/M3U8 no computador da rádio. Os arquivos existentes serão adicionados à fila em ordem.','D:\\Radio\\programacao.m3u8',{title:'Importar playlist',inputLabel:'Caminho do arquivo M3U/M3U8'});if(path)await busy(b,async()=>{const r=await change('import/m3u',{path});toast(`${r.queued} áudios na fila. ${r.missing} caminhos ignorados ou ausentes.`,r.missing>0)});break}
   case 'queueFiltered':if(!libraryFiltered.length){toast('Nenhum áudio na seleção.');break}if(libraryFiltered.length>30&&!await appConfirm('Adicionar os '+libraryFiltered.length+' resultados filtrados à fila?',{title:'Adicionar áudios à fila',confirmLabel:'Adicionar'}))break;await busy(b,()=>insertQueueReferences(libraryFiltered.map(t=>t.id)));break;
   case 'demo':await busy(b,async()=>{await change('demo',{});toast('Áudios sintéticos criados. Vá ao Estúdio e clique em Iniciar.');await showView('studio')});break;
   case 'newSchedule':case 'emptyNewSchedule':openSchedule();break;
   case 'addScheduleTrack':if($('scheduleTrack').value){blockTracks.push($('scheduleTrack').value);renderBlock()}break;
   case 'scheduleFromQueue':blockTracks=state.queue.map(q=>q.trackId).filter(id=>!commercialScheduleReference(id));renderBlock();break;
   case 'refreshHistory':await busy(b,loadHistory);break;
   case 'ttsPreview':if(ttsGenerated)await engine.playOverlay(ttsGenerated.id,true);break;
   case 'ttsQueue':if(e.detail>1)return;if(ttsGenerated){await insertQueueReferences([ttsGenerated.id]);toast('Locução adicionada à fila.')}break;
   case 'removeTrack':{const id=$('editId').value;if(engine.active?.track?.id===id||engine.overlayTrack?.id===id||engine.bedTrack?.id===id||engine.previewTrack?.id===id||globalThis.catarinaCartPoly?.hasTrack(id))throw new Error('Pare este áudio antes de removê-lo do cadastro.');if(await appConfirm('Remover este áudio do cadastro? O arquivo original será preservado.',{title:'Remover áudio',danger:true,confirmLabel:'Remover cadastro'})){await change('track',{id,remove:true});$('editDialog').close()}break}
   case 'quit':if(await appConfirm('Deseja realmente encerrar o Catarina Automação FM?\n\nTodos os áudios serão interrompidos. A programação e os cadastros salvos serão preservados.',{title:'Encerrar Catarina Automação',danger:true,confirmLabel:'Encerrar aplicativo'})){engine.stopAll();await api('shutdown',{});exitConfirmed=true;banner('Aplicativo encerrado. Se a janela continuar aberta, feche-a pelo X.','closed');leaseReady=false;clearInterval(heartbeatTimer);clearInterval(scheduleTimer);setTimeout(()=>window.close(),150)}break;
   case 'restartInterface':{
    if(!leaseReady)throw new Error('Aguarde a reconexão ao controle de áudio para reiniciar a interface.');
    if(!engine.nativeOfficial&&['playing','paused'].includes(engine.mode))throw new Error('A programação está no motor de áudio do navegador. Ative o WASAPI com a programação parada antes de usar o reinício sem interrupção.');
    const playing=engine.nativeOfficial?await api('native-program?status=1'):null;
    if(playing?.playing&&!playing.active?.entry?.id)throw new Error('O motor está tocando, mas o áudio atual não pode ser recuperado. Aguarde um momento e tente novamente.');
    if(playing?.playing&&!playing.paused&&!playing.nextEntry&&Number(playing.remainingSec)<30)throw new Error('Faltam menos de 30 segundos para a troca e não há próximo áudio preparado. Reinicie após a transição para evitar silêncio.');
    if(!await appConfirm('REINICIAR SOMENTE A INTERFACE?\n\nA música principal no WASAPI continuará tocando. A janela será recarregada e conectada à posição atual.\n\nPré-escutas e áudios que dependam do navegador poderão ser interrompidos.\n\nIsto NÃO reinicia o motor de áudio nem instala uma nova versão.',{title:'Reiniciar interface',confirmLabel:'Reiniciar interface'}))break;
    try{
     sessionStorage.setItem('catarina.interface-restart-state',JSON.stringify({automatic:engine.automatic,gradeFaded:engine.gradeFaded,gradeFadeSeconds:engine.gradeFadeSeconds}));
    }catch{if(playing?.playing)throw new Error('O navegador não permitiu preservar a sessão de controle. Reinício bloqueado para proteger o áudio.');}
    interfaceRestarting=true;
    // A reconexao sempre abre a central de operacao, mesmo que o operador
    // tenha escolhido Reiniciar enquanto estava em Ajustes.
    window.history.replaceState(null,'',window.location.pathname+window.location.search+'#studio');
    window.location.reload();
    break;
   }
  }
 }catch(err){toast(err.message,true)}
});
$('search').addEventListener('input',renderLibrary);$('filterKind').addEventListener('change',renderLibrary);
$('automatic').addEventListener('change',()=>engine.automatic=$('automatic').checked);
$('ttsProvider').addEventListener('change',async()=>{renderVoices();if($('ttsProvider').value==='windows'&&!voiceList.length)await loadVoices()});
$('ttsText').addEventListener('input',()=>$('ttsCounter').textContent=Array.from($('ttsText').value).length+' / 4.000 caracteres');
$('cartAssignments').addEventListener('change',async e=>{if(e.target.dataset.cartAssignment===undefined)return;try{await cartChange(Number(e.target.dataset.cartAssignment),{trackId:e.target.value});toast('Botão configurado.')}catch(e){toast(e.message,true)}});
$('importForm').addEventListener('submit',async e=>{e.preventDefault();const path=$('folderPath').value.trim();if(!path){toast('Escolha ou informe uma pasta.',true);return}await busy($('scanFolder'),async()=>{const r=await change('import/folder',{path,kind:$('importKind').value});$('importDialog').close();toast(`${r.added} áudios novos de ${r.found} arquivos encontrados.`)})});
$('audioFiles').addEventListener('change',async()=>{const files=$('audioFiles').files;if(!files.length)return;const data=new FormData();data.append('kind',$('importKind').value);for(const f of files)data.append('files',f);await busy($('scanFolder'),async()=>{const r=await change('upload',data);$('importDialog').close();toast(`${r.added} áudios copiados para o acervo.`)});$('audioFiles').value=''});
$('editForm').addEventListener('submit',async e=>{e.preventDefault();try{const t=track($('editId').value);await change('track',{id:t.id,title:$('editTitle').value,artist:$('editArtist').value,kind:$('editKind').value,duration:audioEditor.sourceDuration||t.duration,code:$('editCode').value,bedId:$('editBed').value,edit:audioEditor.draft(),stamp:stampDraft(),clearStamp:!$('editStampTrack').value});$('editDialog').close();toast('Cadastro e edição salvos. Os ajustes valem nas próximas reproduções.')}catch(e){toast(e.message,true)}});
$('settingsForm').addEventListener('submit',async e=>{e.preventDefault();await busy(e.submitter,async()=>{await change('settings',{...state.settings,crossfade:Number($('setCrossfade').value),fadeIn:Number($('setFadeIn').value),fadeOut:Number($('setFadeOut').value),transitions:collectTransitionSettings(),duck:Number($('setDuck').value)/100,bed:Number($('setBed').value)/100,repeatMinutes:Number($('setRepeat').value),autoFill:false,autoInterleave:$('setInterleave').checked,musicJingles:$('setMusicJingles').checked,voiceBedEnabled:$('setVoiceBed').checked,voiceBedId:$('setVoiceBedID').value,voiceBedNews:$('setVoiceBedNews').checked});toast('Ajustes de reprodução e transições salvos.')})});
$('scheduleForm').addEventListener('submit',async e=>{e.preventDefault();await busy(e.submitter,async()=>{if(blockTracks.some(commercialScheduleReference))throw Error('A programação comercial deve ser criada no Catarina MAPA. Aqui você agenda apenas locuções/TTS e comandos.');await change('schedule',{schedule:{id:$('scheduleId').value,name:$('scheduleName').value,at:$('scheduleTime').value,days:[...$('scheduleDays').querySelectorAll('input:checked')].map(el=>Number(el.value)),from:$('scheduleFrom').value,until:$('scheduleUntil').value,trackIds:blockTracks,enabled:$('scheduleEnabled').checked,hardStart:$('scheduleHard').checked}});$('scheduleDialog').close();toast('Locução/agendamento salvo na grade.')})});
$('routingForm').addEventListener('submit',async e=>{e.preventDefault();await busy(e.submitter,async()=>{
 if((engine.mode!=='stopped'&&engine.mode!=='held')||engine.overlayTrack||engine.bedTrack||engine.previewTrack)throw new Error('Pare os áudios antes de alterar as saídas.');
 const before={...state.settings},config={...before,officialDevice:$('routeOfficial').value,buttonsDevice:$('routeButtons').value,cueDevice:$('routeCue').value,auxDevice:$('routeAux').value,buttonsVolume:Number($('setButtonsVolume').value)/100,cueVolume:Number($('setCueVolume').value)/100,auxVolume:Number($('setAuxVolume').value)/100};
 await engine.ensure();try{await engine.router.apply(config);await api('settings',config)}catch(error){try{await engine.router.apply(before)}catch{engine.stopAll()}throw error}
 for(const id of ['routeOfficial','routeButtons','routeCue','routeAux'])$(id).dataset.dirty='0';await refresh();renderOutputSelectors();toast('4 saídas de áudio salvas.');
})});
$('textPlanForm').addEventListener('submit',async e=>{e.preventDefault();await busy(e.submitter,async()=>{const enabled=$('textPlanEnabled').checked,path=$('textPlanPath').value.trim(),mapEnabled=$('mapPlanEnabled').checked,mapPath=$('mapPlanPath').value.trim();await change('settings',{...state.settings,textPlanEnabled:enabled,textPlanPath:path,mapPlanEnabled:mapEnabled,mapPlanPath:mapPath,gradeBlockMinutes:Number($('gradeBlockMinutes').value),mapBlockMinutes:Number($('mapBlockMinutes').value),blockOverrunSeconds:Number($('blockOverrunSeconds').value),planHours:Number($('textPlanHours').value),autoFill:false,clockVoice:$('clockVoice').value});await refreshTextPlan();await refreshPlanWindow();toast('GRADE, MAPA e limites salvos. A programação futura foi relida.');})});
$('studioPlanHours').addEventListener('change',async()=>{try{await change('settings',{...state.settings,planHours:Number($('studioPlanHours').value)});await refreshPlanWindow();toast('TXT carregado para as próximas '+(state.settings.planHours||24)+' horas.')}catch(error){toast(error.message,true)}});
$('ttsForm').addEventListener('submit',async e=>{e.preventDefault();await busy($('ttsGenerate'),async()=>{
 const provider=$('ttsProvider').value,value=$('ttsKey').value.trim();
 if(provider!=='windows'&&value&&value!==SAVED_KEY_MASK)await saveTTSKey();
 ttsGenerated=await api('tts',{provider,title:$('ttsTitle').value,text:$('ttsText').value,voice:(provider==='google'&&$('ttsCustomVoice').value.trim())||$('ttsVoice').value,instruction:$('ttsInstruction').value,presetId:$('ttsPreset').value,speed:Number($('ttsSpeed').value),key:''});
 await refresh();renderCredentialState();$('ttsResult').hidden=false;$('ttsResult').innerHTML=`<strong>✓ ${esc(ttsGenerated.title)} · salvo no acervo</strong><small class="tts-file-name">Arquivo: ${esc(ttsGenerated.path.split(/[\\/]/).pop())}</small><a class="button" href="/api/media/${encodeURIComponent(ttsGenerated.id)}?download=1" download>↓ Baixar áudio</a><button id="ttsPreview" type="button">▶ Ouvir prévia</button><button id="ttsQueue" type="button">＋ Adicionar à fila</button><p class="muted">A prévia usa somente a saída de PRÉ-ESCUTA configurada.</p>`;toast('Locução gerada e salva.');
})});

function updateClock(){const now=new Date();$('clock').textContent=now.toLocaleTimeString('pt-BR');$('date').textContent=now.toLocaleDateString('pt-BR',{weekday:'long',day:'2-digit',month:'short'})}
let heartbeatTimer,scheduleTimer,ticking=false;
let exitConfirmed=false,interfaceRestarting=false;
// A virada marcada no relógio deve ter prioridade sobre consultas e desenhos
// da interface. Uma lista grande pode tornar refresh() lento, mas não deve
// atrasar a entrada de um bloco comercial/programado.
async function applyScheduleTick(result){
 handlePlanTick(result);
 handleTXTWatch(result.txtWatch);
 if(result.interrupt&&engine.mode==='playing'&&engine.automatic){
  await engine.hardAdvance();
 }
 if(result.inserted||result.txtWatch?.replaced||result.readingsChanged){
  await refresh();
  await refreshUpcoming(true);
 }
 // Se o ultimo PCM terminou durante um carregamento TXT, tente recuperar a
 // transicao no proximo tick. O WASAPI so permite isto apos fim NATURAL da fila;
 // STOP manual e PAUSA nunca armam a retomada.
 if(engine.nativeOfficial)await engine.nativeResumeAfterRefill?.();
 if(result.inserted||result.txtWatch?.checked||result.readingsChanged){
  await refreshPlanWindow();
 }
 if(result.clockBlocks)toast(result.clockBlocks+' bloco(s) entraram no horário.');
}
async function init(){try{
 if(CATARINA_REMOTE_VIEW){
  document.body.classList.add('catarina-remote-view');
  // R4P39: o computador remoto apenas observa, sem reconstruir toda a interface
  // a cada consulta. O relógio e o status de áudio são atualizados separadamente.
  let remoteBusy=false,remotePlanBusy=false,remoteQueueKey='',remoteFullKey='';
  const remoteQueueSignature=s=>JSON.stringify([s.queue,s.played,s.planOverrides,s.disabledBlockAnchors]);
  const remoteFullSignature=s=>JSON.stringify([s.tracks,s.settings,s.studioLayout,s.audioFolders,s.carts,s.carts2]);
  const remoteUpdate=async(force=false)=>{
   if(remoteBusy||(!force&&document.hidden))return;
   remoteBusy=true;
   try{
    const data=await api('state'),next=data.state;
    const queueKey=remoteQueueSignature(next),fullKey=remoteFullSignature(next);
    const fullChanged=fullKey!==remoteFullKey,queueChanged=queueKey!==remoteQueueKey;
    server=data;state=next;
    remoteFullKey=fullKey;remoteQueueKey=queueKey;
    const versionTag=$('appVersionTag');
    if(versionTag)versionTag.textContent='VERSÃO PILOTO · '+String(data.version||'R4P39').replace(/-piloto$/,'');
    if(fullChanged)renderAll();
    else if(queueChanged)renderQueue();
   }catch(error){banner('Conexão remota: '+error.message,'remote')}
   finally{remoteBusy=false}
  };
  const remotePlanUpdate=async()=>{
   if(remotePlanBusy||document.hidden)return;
   remotePlanBusy=true;
   try{await refreshPlanWindow()}catch{}finally{remotePlanBusy=false}
  };
  await remoteUpdate(true);
  await refreshUpcoming(true);
  await refreshPlanWindow();
  await showView('studio');
  window.catarinaRemotePaint?.();
  setInterval(()=>remoteUpdate(),8000);
  setInterval(remotePlanUpdate,45000);
  setInterval(()=>{if(!document.hidden)window.catarinaRemotePaint?.()},1800);
  document.addEventListener('visibilitychange',()=>{if(!document.hidden){remoteUpdate(true);remotePlanUpdate();window.catarinaRemotePaint?.()}});
  updateClock();setInterval(()=>{if(!document.hidden)updateClock()},1000);
  return; // Nenhum lease, tick, player, pré-escuta, TTS ou motor WASAPI remoto.
 }
 metadataProbe=new DurationProbe();await refresh();if(typeof engine.nativeConfigureAfterState==='function')await engine.nativeConfigureAfterState();await refreshUpcoming(true);renderSettings();await refreshPlanWindow();await claimLease();await showView(location.hash.slice(1)||'studio');heartbeatTimer=setInterval(claimLease,3000);scheduleTimer=setInterval(async()=>{if(!leaseReady||ticking)return;ticking=true;try{const result=await api('tick',{});await applyScheduleTick(result)}catch(e){banner('A grade não foi atualizada: '+e.message,'schedule')}finally{ticking=false}},1000);setInterval(()=>engine.frame(),100);setInterval(()=>window.catarinaMixer?.updateMeters(),50);setInterval(()=>speechQueue.pump(),1500);setInterval(()=>smartAutoPump(),5000);setInterval(()=>refreshUpcoming(),10000);setInterval(()=>refreshPlanWindow(),15000);updateClock();setInterval(()=>{updateClock();txtCountdown()},1000);weatherPanel.start()}catch(e){banner(e.message)}}
// Chromium controla o X da janela; beforeunload impede fechamentos sem
// confirmação mesmo quando a programação está parada. O navegador exibe
// sua própria mensagem (o texto não é personalizável pela aplicação).
window.addEventListener('beforeunload',e=>{if(!CATARINA_REMOTE_VIEW&&!exitConfirmed&&!interfaceRestarting){e.preventDefault();e.returnValue=''}});
// The mixer controls are installed by the final script tag. Wait until the
// entire document is parsed before the first API response can render the UI.
if(document.readyState==='loading')window.addEventListener('DOMContentLoaded',init,{once:true});else init();
