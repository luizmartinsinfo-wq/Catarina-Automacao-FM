/* Official native Windows transport. WASAPI is the default for the real
 * program; WebAudio remains a manual fallback. Never reroute physical output
 * to an arbitrary device when a previously selected endpoint disappears. */
(()=>{
 'use strict';
 const studio=engine;
 const runtime={session:'',pending:null,busyPoll:false,lastPoll:0,lastVolume:-1,volumeBusy:false,volumeQueued:null,gradeFade:null,blockPrefetch:'',emptyAutoAttempted:'',autoAwaitingQueue:false,resumeBusy:false,stopPromise:Promise.resolve(),failures:0,advancing:false,manualAdvanceBusy:false,warmupTimes:new Map(),warmupBusy:false,prefetchPromise:null,releasing:null,editing:0,editChain:Promise.resolve(),progressEntry:'',progressSec:0,progressAt:0,progressPaused:false,seekBusy:false,lastSeekAt:0};
 const $=id=>document.getElementById(id);
 const esc=s=>String(s??'').replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
 const gradeFactor=()=>{
  const fade=runtime.gradeFade;
  if(!fade)return studio.gradeFaded?0:1;
  const progress=Math.min(1,Math.max(0,(performance.now()-fade.at)/fade.ms));
  if(progress>=1){runtime.gradeFade=null;return fade.to}
  return fade.from+(fade.to-fade.from)*progress;
 };
 // O medidor da GRADE precisa enxergar o fade em andamento, antes do
 // mestre AR. O sinal bruto PCM continua independente do volume AR.
 studio.nativeGradeFactor=gradeFactor;
 studio.nativeGradeFade=function(){
  const current=gradeFactor();this.gradeFaded=!this.gradeFaded;
  runtime.gradeFade={from:current,to:this.gradeFaded?0:1,at:performance.now(),ms:Math.max(100,Math.min(10000,(Number(this.gradeFadeSeconds)||2)*1000))};
  runtime.lastVolume=-1;this.nativeSyncVolume?.();
 };
 const vol=()=>{
  const s=state?.settings||{};
  const voice=['voice','news'].includes(studio.active?.track?.kind)?(s.voiceVolume??1)*(window.catarinaMixer?.gainFactor('voice')??1):1;
  return Math.max(0,Math.min(100,Math.round(100*(s.master??1)*(s.gradeVolume??1)*gradeFactor()*voice*(window.catarinaMixer?.gainFactor('official')??1)*(window.catarinaMixer?.gainFactor('grade')??1))));
 };
 // O ganho responde independentemente do polling de progresso/VU. Envie um
 // comando por vez: requisicoes paralelas podem chegar invertidas e causar
 // saltos audiveis durante um fade de 2 segundos.
 function syncVolume(){
  if(!studio.nativeOfficial||!leaseReady||!runtime.session||!['playing','paused'].includes(studio.mode))return;
  const desired=vol();
  if(runtime.volumeBusy){runtime.volumeQueued=desired;return}
  if(desired===runtime.lastVolume)return;
  const session=runtime.session;
  runtime.volumeBusy=true;runtime.volumeQueued=null;
  void api('native-program',{action:'volume',session,volume:desired}).then(()=>{
   if(runtime.session===session)runtime.lastVolume=desired;
  }).catch(()=>{
   if(runtime.session===session)runtime.lastVolume=-1;
  }).finally(()=>{
   runtime.volumeBusy=false;
   const queued=runtime.volumeQueued;
   runtime.volumeQueued=null;
   // O relogio de 60 ms governa o fade; nao faca um loop de HTTP sem pausa.
   if(queued!==null)syncVolume();
  });
 }
 studio.nativeSyncVolume=syncVolume;
 const show=s=>{if($('nativeOfficialMessage'))$('nativeOfficialMessage').textContent=s};
 const displayPending=()=>{window.catarinaNativeOfficialPending=studio.nativeOfficial?runtime.pending:null};
 function warmupNext(){
  if(!studio.nativeOfficial||runtime.warmupBusy||!leaseReady||!state?.queue?.length)return;
  // Antes do primeiro PLAY, a fila pode comecar por uma vinheta de 7s.
  // Aquecer so essa vinheta deixava a musica seguinte para ser decodificada
  // em pleno ar. Prepare as duas primeiras faixas diretas sem retira-las
  // da grade, sem sortear e sem reservar a saida fisica antecipadamente.
  const now=performance.now();let en=null,t=null,key='';
  // Entradas sem arquivo não devem impedir o aquecimento da música válida
  // que vem depois delas (inclusive depois de duas vinhetas/códigos ausentes).
  let validAhead=0;
  for(const candidate of state.queue.slice(0,102)){
   const track=entryTrack(candidate);
   if(!track?.id||track.kind==='missing'||track.kind==='reading'||track.id.startsWith('@')||!['music','jingle','commercial','news','voice','bed'].includes(track.kind))continue;
   // Aquecer no máximo 2 arquivos úteis; os ausentes não contam no limite.
   if(++validAhead>2)break;
   const candidateKey=candidate.id+'|'+track.id;
   const last=runtime.warmupTimes.get(candidateKey);
   if(last!==undefined&&now-last<30000)continue;
   en=candidate;t=track;key=candidateKey;break;
  }
  if(!en)return;
  runtime.warmupBusy=true;
  if(runtime.warmupTimes.size>64)runtime.warmupTimes.clear();
  runtime.warmupTimes.set(key,now);
  void api('native-program',{action:'warmup',entryId:en.id,trackId:t.id}).catch(e=>{
   // A changed queue is normal; an unreadable file is important to report.
   if(e.status!==409)show('Pré-carga de '+(t.title||'áudio')+': '+e.message);
  }).finally(()=>{runtime.warmupBusy=false;warmupNext()});
 }
 // Usado apos adquirir o controle da janela para aquecer o primeiro audio
 // sem esperar pelo temporizador de manutencao da fila.
 studio.nativeWarmupNext=warmupNext;
 function prefetchAfterJingle(){
  // A vinheta curta pode terminar antes do proximo ciclo de monitoramento.
  // Reserve a faixa seguinte assim que ela entra no deck, especialmente
  // apos um NEXT manual. PAUSA/TTS/leitura e sorteios nao resolvidos nunca
  // sao consumidos por essa antecipacao.
  if(!studio.nativeOfficial||!leaseReady||!runtime.session||studio.active?.track?.kind!=='jingle'||studio.mode!=='playing'||!studio.automatic||studio.busy||runtime.pending||runtime.editing||runtime.prefetchPromise)return;
  const en=state?.queue?.[0],id=en?.trackId||'';
  if(!en||en.id===runtime.blockPrefetch||id==='@PAUSA'||id.startsWith('@HC')||id.startsWith('@TTS:')||id.startsWith('@SMART:'))return;
  if((id==='@MUSICA'||id==='@VINHETA'||id.startsWith('@PASTA:')||id.startsWith('@FOLDER:'))&&!en.selectedTrackId)return;
  const nextTrack=entryTrack(en);
  // O TAKE ignora arquivos ausentes e procura a próxima faixa verdadeira.
  if(!nextTrack||nextTrack.kind==='reading')return;
  const task=studio.nativeNext(true);
  runtime.prefetchPromise=task;
  void task.finally(()=>{if(runtime.prefetchPromise===task)runtime.prefetchPromise=null});
 }
 const info=t=>Math.max(.1,Number(t?.edit?.out)>Number(t?.edit?.in)?Number(t.edit.out)-Number(t.edit.in):Number(t?.duration)-(Number(t?.edit?.in)||0)||Number(t?.duration)||3);
 function virtualDeck(t,en){const len=info(t);return {track:t,entry:en,started:true,logged:false,segment:{start:0,end:len,done:false,loop:t?.kind==='bed',completed:0},audio:{currentTime:0,duration:len,paused:false,ended:false,readyState:4,pause(){this.paused=true}},stamp:null}}
 function nativeProgramAutoPrefetchAllowed(deck){return !!deck?.track&&!deck.segment?.loop}
 // This extrapolates only the *visual* cursor between the 250 ms hardware
 // snapshots. Actual audio timing always belongs to the WASAPI callback.
 function smoothPosition(d){
  if(!d?.entry||runtime.progressEntry!==d.entry.id||!runtime.progressAt)return null;
  const advance=!runtime.progressPaused&&studio.mode==='playing'?Math.max(0,(performance.now()-runtime.progressAt)/1000):0;
  return Math.max(0,Math.min(Number(d.audio?.duration)||0,runtime.progressSec+advance));
 }
 function recordPosition(d,seconds,paused,force=false){
  const now=performance.now(),reported=Math.max(0,Number(seconds)||0);
  const predicted=force?null:smoothPosition(d);
  // Small network jitter is blended so the playhead never visibly snaps
  // backwards every time the status endpoint answers.
  const corrected=predicted!==null&&Math.abs(reported-predicted)<.4?predicted+(reported-predicted)*.3:reported;
  runtime.progressEntry=d.entry.id;runtime.progressSec=corrected;runtime.progressAt=now;runtime.progressPaused=!!paused;
 }
 function displayTime(){
  const d=studio.active;if(!d?.track)return;
  const elapsed=smoothPosition(d)??d.audio.currentTime;
  const length=Number(d.audio.duration)||0;
  $('elapsed').textContent=duration(elapsed)||'00:00';
  $('remaining').textContent=d.segment?.loop?'↻ LOOP':'−'+duration(Math.max(0,length-elapsed));
  $('seekFill').style.width=(length>0?Math.min(100,100*elapsed/length):0)+'%';
 }
 studio.nativeDisplayElapsed=function(d){return this.nativeOfficial?smoothPosition(d):null};
 // The WASAPI mixer lives in the local Go process. A refreshed operator
 // window must attach to its real PCM position, never issue a second PLAY.
 studio.nativeReattachAfterInterfaceRestart=async function(){
  if(!this.nativeOfficial||!leaseReady||this.active)return false;
  const p=await api('native-program?status=1');
  if(!p.playing)return false;
  if(!p.session||!p.active?.entry?.id||!p.active?.track?.id){
   banner('A saída WASAPI continua ativa, mas a tela não conseguiu identificar o áudio atual. Não pressione PLAY novamente; confira a saída e a grade.','audio');
   return false;
  }
  let saved=null;
  try{
   const raw=sessionStorage.getItem('catarina.interface-restart-state');
   if(raw)saved=JSON.parse(raw);
   sessionStorage.removeItem('catarina.interface-restart-state');
  }catch{}
  if(typeof saved?.automatic==='boolean')this.automatic=saved.automatic;
  if(typeof saved?.gradeFaded==='boolean')this.gradeFaded=saved.gradeFaded;
  if(Number.isFinite(saved?.gradeFadeSeconds))this.gradeFadeSeconds=saved.gradeFadeSeconds;
  const active=virtualDeck(p.active.track,p.active.entry);
  active.audio.currentTime=Math.max(0,Number(p.elapsedSec)||0);
  active.audio.duration=Math.max(.05,Number(p.durationSec)||active.audio.duration);
  active.segment.end=active.audio.duration;
  active.audio.paused=!!p.paused;
  this.active=active;
  this.mode=p.paused?'paused':'playing';
  runtime.session=p.session;
  runtime.pending=p.pending?.entry?.id&&p.nextEntry===p.pending.entry.id?{entry:p.pending.entry,track:p.pending.track}:null;
  displayPending();
  runtime.lastVolume=-1;
  runtime.progressEntry='';
  recordPosition(active,active.audio.currentTime,!!p.paused,true);
  window.catarinaNativeOfficialLevels={left:Number(p.rmsLeft)||0,right:Number(p.rmsRight)||0,at:performance.now()};
  window.catarinaNativeOfficialSourceLevels={left:Number(p.sourceRmsLeft)||0,right:Number(p.sourceRmsRight)||0,at:performance.now()};
  window.catarinaNativeSegue={entryId:active.entry.id,leadSec:Number(p.segueLeadSec)||0};
  if($('automatic'))$('automatic').checked=this.automatic;
  this.updateUI();
  renderQueue();
  displayTime();
  warmupNext();
  setTimeout(prefetchAfterJingle,0);
  return true;
 };
 studio.nativeSeek=async function(seconds,entryID){
  if(!this.nativeOfficial||!leaseReady||runtime.seekBusy||this.busy||this.transportBusy||!['playing','paused'].includes(this.mode)||this.active?.entry?.id!==entryID||!runtime.session)
   throw Error('A música mudou ou a saída WASAPI está ocupada.');
  runtime.seekBusy=true;
  const session=runtime.session;
  try{
   const result=await api('native-program',{action:'seek',session,entryId:entryID,positionSec:seconds});
   if(this.active?.entry?.id!==entryID||runtime.session!==session)return;
   runtime.lastSeekAt=performance.now();
   this.active.audio.currentTime=Number(result.elapsedSec)||0;
   recordPosition(this.active,this.active.audio.currentTime,this.mode==='paused',true);
   displayTime();
  }finally{runtime.seekBusy=false}
 };
 function finishCurrent(action){const old=studio.active;if(!old?.track||old.logged)return;old.logged=true;old.segment.done=true;old.audio.ended=action==='fim';studio.event(action,old.track,'programa','WASAPI OFICIAL',old.entry,playbackElapsed(old));}
 async function stopChannel(){runtime.stopPromise=api('native-program',{action:'stop'}).catch(e=>{show('Falha ao parar WASAPI: '+e.message)});await runtime.stopPromise;runtime.session='';runtime.pending=null;displayPending();runtime.blockPrefetch='';runtime.lastVolume=-1;runtime.gradeFade=null;runtime.progressEntry='';runtime.progressAt=0;window.catarinaNativeSegue=null;window.catarinaNativeOfficialLevels={left:0,right:0,at:performance.now()};window.catarinaNativeOfficialSourceLevels={left:0,right:0,at:performance.now()};}
 // Manual edits to the position immediately after TOCANDO AGORA take priority
 // over a jingle already queued inside the native engine. Restore that jingle
 // to the real queue *before* performing the operator's insertion.
 studio.nativeReleasePrepared=async function(refreshQueue=true){
  if(!this.nativeOfficial)return false;
  if(runtime.releasing)return runtime.releasing;
  if(!runtime.pending)return false;
  const reserved=runtime.pending;
  runtime.releasing=(async()=>{
   await api('native-program',{action:'unqueue',entryId:reserved.entry.id,session:runtime.session});
   if(runtime.pending===reserved){runtime.pending=null;displayPending();runtime.blockPrefetch=reserved.entry.id}
   // The enclosing queue mutation will refresh after its edit. Rebuilding
   // the entire studio twice makes manual changes visibly sluggish.
   if(refreshQueue)await refresh();
   return true;
  })();
  try{return await runtime.releasing}finally{runtime.releasing=null}
 };
 // A detached Qt worker can reserve the next song independently of the UI.
 // Read the physical WASAPI slot before any manual queue change, even if the
 // browser has not yet received the reservation in its status poll.
 async function reconcilePreparedBeforeEdit(){
  if(!runtime.session||!leaseReady||!['playing','paused'].includes(studio.mode))return;
  const p=await api('native-program?status=1');
  if(p.session!==runtime.session)throw Error('A sessão de áudio mudou. Aguarde a grade atualizar antes de editar.');
  const physical=p.nextEntry&&p.pending?.entry?.id===p.nextEntry?{entry:p.pending.entry,track:p.pending.track}:null;
  if(p.nextEntry&&!physical)throw Error('O motor está preparando a próxima faixa; aguarde a grade sincronizar.');
  if(!physical&&runtime.pending?.entry?.id===p.currentEntry){
   runtime.pending=null;displayPending();
   throw Error('O próximo áudio já entrou no ar. Escolha outro item que ainda esteja pendente.');
  }
  if((runtime.pending?.entry?.id||'')!==(physical?.entry?.id||'')){
   runtime.pending=physical;displayPending();
  }
 }
 // Every manual edit temporarily blocks new prefetches, waits for an already
 // running preparation, and puts the native first item back in the queue.
 // Thus the server receives exactly the visible order the DJ just edited.
 studio.nativeWithQueueEdit=function(work){
  if(!this.nativeOfficial)return work();
  runtime.editing++;
  const run=async()=>{
   try{
    if(runtime.prefetchPromise)await runtime.prefetchPromise;
    await reconcilePreparedBeforeEdit();
    await this.nativeReleasePrepared(false);
    return await work();
   }catch(error){
    // A reservation may have been restored before the queue mutation failed.
    // Keep the visible order synchronized instead of leaving stale rows.
    try{await refresh()}catch{}
    throw error;
   }finally{runtime.editing--;if(!runtime.editing)runtime.blockPrefetch=''}
  };
  const job=runtime.editChain.then(run);
  runtime.editChain=job.catch(()=>{});
  return job;
 };
 studio.nativeStop=function(){runtime.autoAwaitingQueue=false;this.generation++;finishCurrent('interrompido');this.active=null;this.mode=state?.pauseHold?'held':'stopped';void stopChannel()};
 studio.nativeHardAdvance=async function(){
  if(this.mode==='held'||state?.pauseHold)return;
  if(runtime.manualAdvanceBusy)return;
  if(this.busy){this.pendingHard=true;return}
  runtime.manualAdvanceBusy=true;
  try{
  // Se o operador apertar PROXIMO no ultimo item e nao existir audio
  // seguinte, desligue o LOOP. Nunca deixe uma trilha presa tocando sem
  // resposta ao comando manual.
  if(this.active?.segment?.loop&&!runtime.pending&&!state?.queue?.length){
   finishCurrent('interrompido');this.active=null;this.mode='stopped';
   await stopChannel();this.updateUI();return;
  }
  // PAUSA e um comando de controle, nao um arquivo PCM. O backend recusa
  // sua antecipacao (allowOverlap), por isso NEXT manual deve usa-la no
  // fluxo normal de TAKE e entrar em espera sem tocar o item seguinte.
  if(state?.queue?.[0]?.trackId==='@PAUSA'){
   await this.nativeNext(false);
   return;
  }
  // Manual NEXT must keep the current PCM playing while the next track is
  // decoded and reserved. Short jingles made the old STOP -> TAKE -> PLAY
  // path noticeably silent, especially when the next MP3 was not cached.
  if(!runtime.pending&&runtime.session&&this.active&&['playing','paused'].includes(this.mode)&&state?.queue?.length){
   await this.nativeNext(true);
   if(this.mode==='held'||state?.pauseHold||!this.active)return;
   // O primeiro item podia ser um MP3 ausente; após ignorá-lo, uma PAUSA
   // pode passar a ocupar a cabeça da fila e exige TAKE sem sobreposição.
   if(state?.queue?.[0]?.trackId==='@PAUSA'){
    await this.nativeNext(false);
    return;
   }
  }
  if(!runtime.pending&&runtime.session&&this.active){
   // A continuidade de fundo pode ter ocupado o slot físico antes de a
   // interface receber a atualização. Não declare falha sem consultá-lo.
   try{
    const physical=await api('native-program?status=1');
    if(physical.session===runtime.session&&physical.nextEntry&&physical.pending?.entry?.id===physical.nextEntry){
     runtime.pending={entry:physical.pending.entry,track:physical.pending.track};displayPending();
    }
   }catch(e){show('Consulta da próxima faixa: '+e.message)}
  }
  if(runtime.pending&&runtime.session){
   try{await api('native-program',{action:'skip',session:runtime.session});finishCurrent('interrompido');this.active=virtualDeck(runtime.pending.track,runtime.pending.entry);runtime.pending=null;displayPending();this.mode='playing';this.event('inicio',this.active.track,'programa','WASAPI · próximo imediato',this.active.entry);this.updateUI();renderQueue();warmupNext();prefetchAfterJingle();return}
   catch(e){show('Avanço nativo indisponível: '+e.message)}
  }
  if(runtime.session&&this.active&&['playing','paused'].includes(this.mode)){
   show('O próximo áudio ainda não ficou pronto. O áudio atual foi mantido para evitar silêncio no ar.');
   return;
  }
  this.generation++;finishCurrent('interrompido');this.active=null;this.mode='stopped';await stopChannel();await this.nativeNext(false);
  }finally{runtime.manualAdvanceBusy=false}
 };
 studio.nativePlayPause=async function(){
  if(this.busy||this.transportBusy)return;
  this.transportBusy=true;this.updateUI();
  try{
   if(state.pauseHold||this.mode==='held'){
    if(isOnAirReading(state.holdEntry)){showLiveReading(state.holdEntry);return}
    const held=state.holdEntry;await api('resume',{});state.pauseHold=false;state.holdEntry=null;this.mode='stopped';
    await this.event('play_grade',COMMANDS['@PAUSA'],'programa','PLAY manual · WASAPI',held);await refresh();await this.nativeNext(false);return;
   }
   if(this.mode==='playing'&&this.active){await api('native-program',{action:'pause',session:runtime.session});recordPosition(this.active,smoothPosition(this.active)??this.active.audio.currentTime,true,true);this.mode='paused';this.active.audio.paused=true;this.event('pausa',this.active.track,'programa','WASAPI',this.active.entry,playbackElapsed(this.active));this.updateUI();return}
   if(this.mode==='paused'&&this.active){await api('native-program',{action:'resume',session:runtime.session});recordPosition(this.active,smoothPosition(this.active)??this.active.audio.currentTime,false,true);this.mode='playing';this.active.audio.paused=false;this.event('retomada',this.active.track,'programa','WASAPI',this.active.entry,playbackElapsed(this.active));this.updateUI();return}
   if(!this.nativeDeviceId)throw Error('Selecione a placa de transmissão WASAPI em Ajustes → Saídas de áudio.');
   // Um PLAY manual cancela qualquer retomada automatica pendente.
   runtime.autoAwaitingQueue=false;
   show('Preparando a saída WASAPI e iniciando o áudio…');
   // Status sem enumerar placas: enumerar o Windows duas vezes antes do PLAY
   // atrasava a primeira musica, especialmente em interfaces USB/BT. O
   // servidor ainda valida a placa fisica no proprio comando de reproducao.
   const [deviceState,gradeLab]=await Promise.all([api('native-program?status=1'),api('native-grade-test?levels=1')]);
   if(deviceState.playing)throw Error('Já existe uma programação WASAPI ativa. Reconecte a interface antes de pressionar PLAY novamente.');
   if(gradeLab.playing)throw Error('Pare o ensaio WASAPI da grade antes de iniciar o PLAY oficial, para evitar 2 programas simultâneos.');
   await this.nativeNext(false);
  }catch(e){toast('PLAY WASAPI: '+e.message,true)}finally{this.transportBusy=false;this.updateUI()}
 };
 studio.nativeNext=async function(crossfade=false){
  if(this.busy||this.mode==='held'||state?.pauseHold||crossfade&&runtime.pending)return;
  this.busy=true;this.updateUI();const gen=this.generation;
  const ctrl=new AbortController();this.takeRequest=ctrl;
  let retry=false,taken=null,delivered=false,restoreSafe=true,recoverDrained=false,startedJingle=false;
  try{
   await runtime.stopPromise;
   if(!crossfade){finishCurrent('interrompido');this.active=null;this.mode='stopped';if(runtime.session)await stopChannel()}
   let result;
   // Every missing queue entry is consumed and audited. Do not stop at a
   // fixed count (e.g. 100) when the MAPA contains a long missing block.
   const scanLimit=Math.max(100,(state?.queue?.length||0)+5);
   for(let skipped=0;skipped<scanLimit;skipped++){
    result=await api('take',{onlyMusic:false,allowOverlap:crossfade,expectedEntryId:crossfade?state.queue[0]?.id||'':'',autoEmpty:false,skipFailedSpeech:this.automatic&&!crossfade,nativeOfficial:true},{signal:ctrl.signal});
    if(gen!==this.generation)return;
    if(result.skippedSpeech){this.event('erro',smartCommandTrack(result.entry?.trackId)||speechCommandTrack(result.entry?.trackId)||{id:result.entry?.trackId,title:'Locução TTS',kind:'voice'},'programa','TTS não gerado; comando pulado automaticamente: '+result.reason,result.entry);toast('TTS falhou. O comando foi pulado e a grade continua.',true);continue}
    if(result.track?.kind!=='missing')break;
    this.event('erro',result.track,'programa','Código TXT sem áudio · ignorado',result.entry);
    // TAKE retirou esse item da fila do servidor. Na antecipação WASAPI,
    // expectedEntryId precisa apontar para a NOVA cabeça; sem atualizar,
    // o próximo TAKE recebe 409 e o botão PRÓXIMO parece travado.
    if(crossfade)await refresh();
   }
   if(!result?.track||result.track.kind==='missing')throw Error('Fila sem áudio disponível para o WASAPI.');
   taken=result;
   if(result.track.id==='@PAUSA'){runtime.autoAwaitingQueue=false;await stopChannel();await this.hold(result.entry);return}
   if(result.track.kind==='reading'){runtime.autoAwaitingQueue=false;await stopChannel();await this.holdReading(result.entry,result.track);return}
   const body={action:crossfade?'enqueue':'play',entryId:result.entry.id,trackId:result.track.id,session:crossfade?runtime.session:'',deviceId:this.nativeDeviceId,volume:vol(),fadeSec:crossfade?transitionOverlap(this.active.track,result.track):0};
   const reply=await api('native-program',body);
   if(gen!==this.generation)return;
   delivered=true;
   runtime.blockPrefetch='';runtime.failures=0;
   if(crossfade){runtime.pending={track:result.track,entry:result.entry};displayPending();}
   else {runtime.autoAwaitingQueue=false;runtime.session=reply.session;this.active=virtualDeck(result.track,result.entry);this.mode='playing';startedJingle=result.track.kind==='jingle';this.event('inicio',result.track,'programa',result.entry.source+' · WASAPI',result.entry)}
   await refresh();this.updateUI();warmupNext();
  }catch(e){
   if(gen!==this.generation)return;
   if(e.hold){await this.hold(state.holdEntry);return}
   if(crossfade&&e.status===409&&!taken){runtime.blockPrefetch=state.queue[0]?.id||'blocked';return}
   if(ctrl.signal.aborted)return;
   // A vinheta pode terminar enquanto o MP3 seguinte ainda esta sendo
   // decodificado. Nesse instante o WASAPI recusa ENQUEUE porque o canal
   // fisico ja drenou; e uma corrida de transicao, nao um arquivo quebrado.
   const drainedWhilePreparing=crossfade&&taken&&!delivered&&e.status===409&&/canal não tem música em reprodução/i.test(e.message||'');
   if(!crossfade&&!taken&&/fila vazia/i.test(e.message)){
    this.mode='stopped';this.active=null;show('Fim da fila. WASAPI disponível, aguardando programação.');return;
   }
   if(taken&&!delivered){
    try{await api('native-program',{action:'restore',entryId:taken.entry.id,trackId:taken.track.id});await refresh();show('Áudio devolvido à grade após falha de reprodução: '+e.message)}
    catch(restoreError){restoreSafe=false;show('Falha WASAPI: '+e.message+' · recuperação da fila: '+restoreError.message)}
   }
   if(drainedWhilePreparing&&restoreSafe&&(this.automatic||runtime.manualAdvanceBusy)&&!state.pauseHold){
    // Preserva a entrada devolvida e inicia PLAY imediatamente, sem esperar
    // mais um ciclo de status. Nao registre erro vermelho por um fim natural.
    finishCurrent('fim');this.active=null;this.mode='stopped';runtime.blockPrefetch='';runtime.failures=0;
    show('Vinheta concluída durante a preparação; retomando a próxima faixa.');
    recoverDrained=true;
   }else{
    if(!crossfade)runtime.autoAwaitingQueue=false;
    if(taken?.track?.id&&taken.track.kind!=='reading'&&taken.track.id!=='@PAUSA')this.event('erro',taken.track,'programa','Não iniciou no WASAPI: '+e.message,taken.entry);
    toast('WASAPI oficial: '+e.message,true);runtime.failures++;
    if(!crossfade&&this.automatic&&restoreSafe&&runtime.failures<3&&!state.pauseHold)retry=true;
    else if(!crossfade){this.mode='stopped';banner('WASAPI parado: '+e.message+(restoreSafe?'':' · confira a recuperação da fila em Ajustes.'),'audio')}
   }
  }finally{if(this.takeRequest===ctrl)this.takeRequest=null;this.busy=false;this.updateUI();if(startedJingle)setTimeout(prefetchAfterJingle,0);if(this.pendingHard){this.pendingHard=false;if(!recoverDrained)setTimeout(()=>this.nativeHardAdvance(),0)}}
  if(recoverDrained){void this.nativeNext(false);return}
  if(retry)setTimeout(()=>this.nativeNext(false),350);
 };
 // Retoma apenas quando a reproduçao automatica esgotou uma fila. STOP,
 // PAUSA e falhas da placa nao podem acionar esta rotina.
 studio.nativeResumeAfterRefill=async function(){
  if(!runtime.autoAwaitingQueue||runtime.resumeBusy||this.busy||!this.nativeOfficial||!this.automatic||!leaseReady||state?.pauseHold||!state?.queue?.length||this.mode!=='stopped')return false;
  runtime.resumeBusy=true;
  try{await this.nativeNext(false);return this.mode==='playing'}
  finally{runtime.resumeBusy=false}
 };
 studio.nativeFrame=function(){
  displayTime();
  const now=performance.now();syncVolume();if(runtime.busyPoll||now-runtime.lastPoll<100||!leaseReady)return;
  runtime.lastPoll=now;runtime.busyPoll=true;
  void(async()=>{
   try{
    const pollStarted=now;
    const p=await api('native-program?status=1');
    if(!studio.nativeOfficial||!leaseReady)return;
    if(runtime.seekBusy||pollStarted<runtime.lastSeekAt)return;
    if(p.lastError){if(studio.mode!=='stopped'){show('Falha na placa WASAPI: '+p.lastError);banner('WASAPI OFICIAL interrompido: '+p.lastError,'audio');studio.mode='stopped';studio.automatic=false;studio.updateUI()}return}
    if(studio.mode==='stopped'||studio.mode==='held')return;
    // O VU tem um monitor dedicado mais leve, independente do progresso.
    if(p.session&&runtime.session&&p.session!==runtime.session){show('Sessão WASAPI mudou; pare e inicie novamente.');studio.mode='stopped';return}
    // Qt continuity can reserve a track while the window remains open.
    // Surface its real next slot before a manual drag targets the wrong item.
    if(!runtime.editing&&!studio.busy&&p.nextEntry&&p.pending?.entry?.id===p.nextEntry&&runtime.pending?.entry?.id!==p.nextEntry){
     runtime.pending={entry:p.pending.entry,track:p.pending.track};displayPending();
     renderQueue();
     // The detached motor consumed this entry from the server-side queue.
     // Refresh once in the background; WASAPI audio keeps playing.
     void refresh().catch(e=>show('Sincronização da próxima música: '+e.message));
    }
    if(runtime.pending&&p.currentEntry===runtime.pending.entry.id){
     finishCurrent('transicao');studio.active=virtualDeck(runtime.pending.track,runtime.pending.entry);runtime.pending=null;displayPending();runtime.blockPrefetch='';studio.mode=p.paused?'paused':'playing';studio.event('inicio',studio.active.track,'programa','WASAPI · transição automática',studio.active.entry);studio.updateUI();renderQueue();warmupNext();setTimeout(prefetchAfterJingle,0);
    }
    const d=studio.active;
    if(!d)return;
    if(p.currentEntry===d.entry.id){
     // Physical PCM analysis is authoritative; the purple marker tracks the
     // exact cue calculated for the current file by the WASAPI engine.
     window.catarinaNativeSegue={entryId:d.entry.id,leadSec:Number(p.segueLeadSec)||0};
     d.audio.currentTime=Math.min(d.audio.duration,Math.max(0,Number(p.elapsedSec)||0));d.audio.duration=Math.max(.05,Number(p.durationSec)||d.audio.duration);d.segment.end=d.audio.duration;d.audio.paused=!!p.paused;runtime.session=p.session||runtime.session;
     recordPosition(d,d.audio.currentTime,p.paused);
     const remaining=Math.max(0,Number(p.remainingSec)||0);
     displayTime();
     const head=state?.queue?.[0],headKind=entryTrack(head)?.kind;
     warmupNext();
     // Only a track chosen AND identified in the queue is eligible for
     // seamless physical prefetch. No emergency draw after the queue ends.
     const needsChoice=head&&(['@MUSICA','@VINHETA'].includes(head.trackId)||head.trackId.startsWith('@PASTA:'));
     const queuedAhead=head&&(!needsChoice||head.selectedTrackId)&&head.id!==runtime.blockPrefetch&&remaining<110&&remaining>0&&!head.trackId.startsWith('@HC')&&head.trackId!=='@PAUSA'&&headKind!=='reading'&&!head.trackId.startsWith('@TTS:')&&!head.trackId.startsWith('@SMART:');
     // Trilhas em LOOP ficam no ar ate o operador apertar PROXIMO. Preparar
     // automaticamente a musica seguinte ocupava o slot do ciclo e o cortava.
     const canPrefetch=queuedAhead&&nativeProgramAutoPrefetchAllowed(d)&&!runtime.pending&&!runtime.editing&&studio.mode==='playing'&&studio.automatic&&!studio.busy&&!studio.transportBusy;
     if(canPrefetch){const task=studio.nativeNext(true);runtime.prefetchPromise=task;void task.finally(()=>{if(runtime.prefetchPromise===task)runtime.prefetchPromise=null})}
    }else if(!p.currentEntry&&runtime.pending&&!p.playing&&!studio.busy){
     const lost=runtime.pending;runtime.pending=null;displayPending();studio.event('erro',lost.track,'programa','WASAPI encerrou antes da transição; verificar a faixa',lost.entry);show('Falha na transição nativa; próximo áudio reservado: '+(lost.track.title||lost.track.id));runtime.session='';finishCurrent('fim');studio.active=null;studio.mode='stopped';if(studio.automatic)void studio.nativeNext(false);
    }else if(!p.currentEntry&&!runtime.pending&&!studio.busy&&studio.mode==='playing'){
     // Callback drained the last samples. Advance without losing the server
     // clock or letting a missing TTS hold the PLAY.
     finishCurrent('fim');studio.active=null;studio.mode='stopped';runtime.session='';runtime.failures=0;
     if(studio.automatic){runtime.autoAwaitingQueue=true;void studio.nativeNext(false)}
    }
   }catch(e){show('Monitor WASAPI: '+e.message)}finally{runtime.busyPoll=false}
  })();
 };
 let levelBusy=false;
 function pollNativeLevels(){
  if(!studio.nativeOfficial||!leaseReady||!runtime.session||levelBusy||!['playing','paused'].includes(studio.mode))return;
  levelBusy=true;
  void api('native-program?levels=1').then(levels=>{
   if(!studio.nativeOfficial||!runtime.session||!['playing','paused'].includes(studio.mode))return;
   window.catarinaNativeOfficialLevels={left:levels.playing?Number(levels.rmsLeft)||0:0,right:levels.playing?Number(levels.rmsRight)||0:0,at:performance.now()};
   window.catarinaNativeOfficialSourceLevels={left:levels.playing?Number(levels.sourceRmsLeft)||0:0,right:levels.playing?Number(levels.sourceRmsRight)||0:0,at:performance.now()};
   window.catarinaMixer?.updateMeters?.();
  }).catch(()=>{}).finally(()=>{levelBusy=false});
 }
 const settings=$('view-settings');if(!settings)return;
 const panel=document.createElement('details');panel.className='panel';panel.open=true;panel.style.cssText='padding:14px;margin:12px 0;border:2px solid #d19b47;border-radius:8px';
 const outputNames={official:'AR',buttons:'BOTÕES',cue:'PRÉ-ESCUTA',aux:'AUXILIAR'};
 const outputName=key=>state?.settings?.outputLabels?.[key]?.trim()||outputNames[key];
 const extraRoutes=[
  {name:'BOTÕES',nameKey:'buttons',device:'wasapiButtonsDevice',mode:'buttonsEngine',select:'nativeButtonsOutput',toggle:'nativeButtonsEngine'},
  {name:'PRÉ-ESCUTA',nameKey:'cue',device:'wasapiCueDevice',mode:'cueEngine',select:'nativeCueOutput',toggle:'nativeCueEngine'},
  {name:'AUXILIAR',nameKey:'aux',device:'wasapiAuxDevice',mode:'auxEngine',select:'nativeAuxOutput',toggle:'nativeAuxEngine'}
 ];
 panel.innerHTML=`<summary style="font-weight:bold;cursor:pointer">4 saídas · Motores WASAPI (padrão)</summary><p>O WASAPI é o padrão nas 4 saídas. Escolha a placa física de cada canal; até ela ser escolhida, aquele canal continua usando sua rota anterior. A pré-escuta nunca será enviada automaticamente à saída oficial.</p><label><input type="checkbox" id="nativeOfficialEnable"> Programação principal pelo WASAPI</label><label>01 · Saída <span id="nativeOfficialLabel">AR</span><select id="nativeOfficialDevice"></select></label>
 ${extraRoutes.map(route=>`<label><input type="checkbox" id="${route.toggle}"> ${route.name} pelo WASAPI</label><label>Saída <span id="${route.select}Label">${route.name}</span><select id="${route.select}"></select></label>`).join('')}
 <div class="inline"><button type="button" id="nativeOfficialRefresh">↻ Atualizar placas</button></div><small id="nativeOfficialMessage" class="muted">Selecione as placas do Windows para habilitar cada canal.</small>
 <details class="native-output-labels"><summary>✎ Renomear saídas</summary><div class="native-output-label-grid">${Object.entries(outputNames).map(([key,name],index)=>`<label>${String(index+1).padStart(2,'0')} · ${name}<input type="text" id="nativeOutputLabel-${key}" maxlength="24" autocomplete="off" aria-label="Nome da saída ${name}" value="${name}"></label>`).join('')}</div><small>Os nomes são apenas identificação visual. Não alteram a placa selecionada, o volume ou o áudio no ar.</small></details>
 <p class="muted">Loops, sequências e algumas prévias de edição usam automaticamente o mecanismo anterior para preservar essas funções. É possível desligar o WASAPI individualmente com os áudios parados.</p>`;
 const routing=settings.querySelector('.routing-panel');if(routing)routing.after(panel);else settings.append(panel);
 const updateOutputNames=()=>{
  $('nativeOfficialLabel').textContent=outputName('official');
  for(const route of extraRoutes)$(route.select+'Label').textContent=outputName(route.nameKey);
  for(const key of Object.keys(outputNames)){
   const field=$('nativeOutputLabel-'+key);
   if(document.activeElement!==field)field.value=outputName(key);
  }
  window.catarinaMixer?.render?.();
 };
 for(const key of Object.keys(outputNames)){
  $('nativeOutputLabel-'+key).addEventListener('change',async event=>{
   if(!state)return;
   const field=event.target,previous=state.settings.outputLabels?.[key]||outputNames[key];
   const name=field.value.trim().slice(0,24)||outputNames[key];
   const labels={...state.settings.outputLabels,[key]:name};
   try{
    await api('settings',{...state.settings,outputLabels:labels});
    state.settings.outputLabels=labels;
    updateOutputNames();
   }catch(error){field.value=previous;toast('Não foi possível salvar o nome da saída: '+error.message,true)}
  });
 }
 const refreshDevices=async()=>{
  try{
   const p=await api('native-program');if(!p.supported)throw Error('WASAPI não suportado neste Windows.');
   const available=p.devices||[],previous=$('nativeOfficialDevice').value,saved=state?.settings?.wasapiOfficialDevice||'';
   // Chromium device IDs are not WASAPI endpoint IDs. If the operator had
   // selected a particular WebAudio output, require explicit WASAPI routing
   // once instead of silently switching the broadcast to the Windows default.
   const manualRouteNeeded=!saved&&!!state?.settings?.officialDevice;
   const chosen=available.find(d=>d.id===previous)?.id||available.find(d=>d.id===saved)?.id||
    (!saved&&!manualRouteNeeded?(available.find(d=>d.default)?.id||(available.length===1?available[0].id:'')):'');
   $('nativeOfficialDevice').innerHTML='<option value="">Selecione a saída</option>'+available.map(d=>`<option value="${esc(d.id)}">${esc(d.name)}${d.default?' · padrão do Windows':''}</option>`).join('');
   if(saved&&!available.some(d=>d.id===saved)){
    $('nativeOfficialDevice').insertAdjacentHTML('beforeend',`<option value="${esc(saved)}">Placa salva indisponível · selecione outra</option>`);
    $('nativeOfficialDevice').value=saved;
   }else $('nativeOfficialDevice').value=chosen;
   studio.nativeDeviceId=$('nativeOfficialDevice').value;
   for(const route of extraRoutes){
    const stored=state?.settings?.[route.device]||'',node=$(route.select),selected=available.find(d=>d.id===node.value)?.id||stored;
    node.innerHTML='<option value="">Configurar placa WASAPI</option>'+available.map(d=>`<option value="${esc(d.id)}">${esc(d.name)}${d.default?' · padrão do Windows':''}</option>`).join('');
    if(selected&&!available.some(d=>d.id===selected))node.insertAdjacentHTML('beforeend',`<option value="${esc(selected)}">Placa salva desconectada</option>`);
    node.value=selected;
   }
   $('nativeOfficialEnable').disabled=false;
   show(p.playing?'WASAPI ativo: '+p.device:saved&&!available.some(d=>d.id===saved)?'Placa salva desconectada. A programação não mudará de saída automaticamente.':manualRouteNeeded?'Selecione uma vez a mesma saída física da rádio para habilitar o WASAPI.':'Motor '+(studio.nativeOfficial?'WASAPI':'anterior')+' selecionado. '+(studio.nativeDeviceId?'Saída pronta.':'Selecione uma placa antes do PLAY.'));
  }catch(e){studio.nativeOfficial=false;$('nativeOfficialEnable').checked=false;$('nativeOfficialEnable').disabled=true;show('WASAPI indisponível; motor anterior disponível. '+e.message)}
 };
 studio.nativeConfigureAfterState=async function(){
  this.nativeOfficial=(state?.settings?.officialEngine||'wasapi')!=='web';
  updateOutputNames();
  $('nativeOfficialEnable').checked=this.nativeOfficial;
  for(const route of extraRoutes)$(route.toggle).checked=(state?.settings?.[route.mode]||'wasapi')==='wasapi';
  await refreshDevices();
  if(this.nativeOfficial&&!this.nativeDeviceId){
   this.nativeOfficial=false;$('nativeOfficialEnable').checked=false;
   show('WASAPI configurado como padrão. Escolha a saída física para ativá-lo; enquanto isso, o motor anterior permanece disponível.');
  }
  this.updateUI();
 };
 $('nativeOfficialRefresh').addEventListener('click',refreshDevices);
 for(const route of extraRoutes){
  $(route.select).addEventListener('change',async event=>{
   if(studio.overlayTrack||studio.previewTrack||studio.busy||studio.transportBusy){event.target.value=state.settings[route.device]||'';toast('Pare os áudios auxiliares antes de alterar suas placas.',true);return}
   const chosen=event.target.value;
   try{await api('settings',{...state.settings,[route.device]:chosen});state.settings[route.device]=chosen;show(chosen?'Saída '+route.name+' salva.':'Saída '+route.name+' pelo motor anterior até configurar uma placa.');}
   catch(e){event.target.value=state.settings[route.device]||'';toast('Não foi possível salvar: '+e.message,true)}
  });
  $(route.toggle).addEventListener('change',async event=>{
   if(studio.overlayTrack||studio.previewTrack||studio.busy||studio.transportBusy){event.target.checked=(state.settings[route.mode]||'wasapi')==='wasapi';toast('Pare os áudios auxiliares antes de trocar de motor.',true);return}
   const mode=event.target.checked?'wasapi':'web';
   try{await api('settings',{...state.settings,[route.mode]:mode});state.settings[route.mode]=mode;show(route.name+': '+(mode==='wasapi'?'WASAPI padrão salvo.':'motor anterior salvo.'))}
   catch(e){event.target.checked=(state.settings[route.mode]||'wasapi')==='wasapi';toast('Não foi possível salvar: '+e.message,true)}
  });
 }
 $('nativeOfficialDevice').addEventListener('change',async event=>{
  if(studio.mode!=='stopped'||studio.busy||studio.transportBusy){event.target.value=studio.nativeDeviceId;toast('Pare o PLAY antes de alterar a placa WASAPI.',true);return}
  const previous=studio.nativeDeviceId,chosen=event.target.value;
  try{
   await api('settings',{...state.settings,wasapiOfficialDevice:chosen});state.settings.wasapiOfficialDevice=chosen;studio.nativeDeviceId=chosen;
   if(chosen&&state.settings.officialEngine==='wasapi'&&!studio.nativeOfficial){studio.nativeOfficial=true;$('nativeOfficialEnable').checked=true;studio.updateUI();warmupNext()}
   show(chosen?'Saída WASAPI salva.':'Selecione uma saída WASAPI.');
  }
  catch(e){event.target.value=previous;toast('A placa não foi salva: '+e.message,true)}
 });
 $('nativeOfficialEnable').addEventListener('change',async event=>{
  if(studio.mode!=='stopped'||state?.pauseHold||studio.busy||studio.transportBusy){event.target.checked=studio.nativeOfficial;toast('Pare completamente a programação antes de trocar de motor.',true);return}
  const selected=event.target.checked;
  try{
   await api('settings',{...state.settings,officialEngine:selected?'wasapi':'web',wasapiOfficialDevice:$('nativeOfficialDevice').value});
   state.settings.officialEngine=selected?'wasapi':'web';state.settings.wasapiOfficialDevice=$('nativeOfficialDevice').value;
   if(!selected)await stopChannel();
   studio.nativeOfficial=selected;studio.nativeDeviceId=$('nativeOfficialDevice').value;runtime.session='';runtime.pending=null;displayPending();runtime.blockPrefetch='';runtime.failures=0;runtime.warmupTimes.clear();
   if(selected)warmupNext();
   show(selected?'WASAPI principal ativado e salvo.':'Motor anterior ativado e salvo.');studio.updateUI();
  }catch(e){event.target.checked=studio.nativeOfficial;toast('Não foi possível mudar o motor: '+e.message,true)}
 });
 // Idle preparation also covers a playlist assembled after the operator has
 // activated WASAPI but before pressing PLAY for the first time.
 if(typeof setInterval==='function'){
  setInterval(warmupNext,650);
  setInterval(pollNativeLevels,55);
  setInterval(()=>{if(runtime.gradeFade)syncVolume()},60);
 }
})();
