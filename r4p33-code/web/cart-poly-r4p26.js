'use strict';
// Isolated players for each of the 24 quick carts. On Windows, separate
// WASAPI shared-mode streams are mixed by Windows. The official program,
// the old cart diagnostic and the CUE player retain their own transports.
(()=>{
 if(typeof engine==='undefined'||typeof cartTrackId!=='function')return;
 const originalPlay=engine.playOverlay.bind(engine);
 const originalStopAll=engine.stopAll.bind(engine);
 const originalDuck=engine.duck.bind(engine);
 const sessions=new Map();
 const time=()=>performance.now();
 const volumeFor=s=>{
  const cfg=state?.settings||{};
  const level=s.aux?(cfg.auxVolume??.8):(cfg.buttonsVolume??.8);
  const samePhysical=!!s.device&&s.device===cfg.wasapiOfficialDevice&&cfg.officialEngine==='wasapi';
  const master=samePhysical?(cfg.master??1)*(window.catarinaMixer?.gainFactor('official')??1):1;
  return Math.max(0,Math.min(100,Math.round(level*master*(window.catarinaMixer?.gainFactor(s.aux?'aux':'buttons')??1)*100)));
 };
 function routeFor(index){
  const cfg=state?.settings||{},out=cartOption(index).outputDevice||'';
  if(out==='@aux')return {native:cfg.auxEngine==='wasapi',device:cfg.wasapiAuxDevice||'',aux:true,sink:cfg.auxDevice||''};
  if(out==='@windows')return {native:false,device:'',aux:false,sink:''};
  if(out)return {native:false,device:'',aux:false,sink:out};
  return {native:(cfg.buttonsEngine||'wasapi')==='wasapi',device:cfg.wasapiButtonsDevice||'',aux:false,sink:cfg.buttonsDevice||''};
 }
 function nativeRoute(s){return (s.aux?'native-aux':'native-cart')+'?slot='+s.index}
 function isCurrent(s){return sessions.get(s.index)===s}
 function emitMeters(){
  const buses={buttons:{left:0,right:0,sourceLeft:0,sourceRight:0,active:false,device:''},aux:{left:0,right:0,sourceLeft:0,sourceRight:0,active:false,device:''}};
  for(const s of sessions.values()){
   if(!s.native||!s.confirmed)continue;
   const levels=buses[s.aux?'aux':'buttons'];levels.active=true;levels.device=s.device;
   const m=s.levels||{};
   levels.left+=Math.pow(Number(m.rmsLeft)||0,2);levels.right+=Math.pow(Number(m.rmsRight)||0,2);
   levels.sourceLeft+=Math.pow(Number(m.sourceRmsLeft)||0,2);levels.sourceRight+=Math.pow(Number(m.sourceRmsRight)||0,2);
  }
  for(const [bus,levels] of Object.entries(buses)){
   const prefix=bus==='aux'?'catarinaNativeAux':'catarinaNativeButtons';
   globalThis[prefix+'Active']=levels.active;
   globalThis[prefix+'Device']=levels.device;
   globalThis[prefix+'Levels']={left:Math.sqrt(levels.left),right:Math.sqrt(levels.right),at:time()};
   globalThis[prefix+'SourceLevels']={left:Math.sqrt(levels.sourceLeft),right:Math.sqrt(levels.sourceRight),at:time()};
  }
  window.catarinaMixer?.updateMeters?.();
 }
 function announce(s,action){engine.event?.(action,s.track,'cart','Botão '+(s.index%12+1)+' · '+(s.aux?'AUXILIAR':'BOTÕES')+(s.loop?' · LOOP':''));}
 function end(s,reason='interrompido'){
  if(!isCurrent(s))return;
  sessions.delete(s.index);
  if(s.native){api(nativeRoute(s),{action:'stop'}).catch(error=>{console.warn('Falha no STOP WASAPI do botão',s.index,error.message)});}
  else if(s.audio){s.audio.pause();s.audio.removeAttribute('src');s.audio.load();}
  announce(s,reason);emitMeters();engine.duck();renderCarts();
  if(reason==='fim'&&!s.loop&&cartOption(s.index).next&&s.chain===engine.cartAutoGeneration)
   queueMicrotask(()=>engine.advanceCart(s.index,s.chain).catch(error=>toast(error.message,true)));
 }
 function stop(index){const s=sessions.get(index);if(s)end(s,'interrompido')}
 function stopAll(){for(const s of [...sessions.values()])end(s,'interrompido')}
 function progress(index){
  const s=sessions.get(index);if(!s||!s.confirmed)return null;
  const total=Math.max(.01,Number(s.duration)||trackDuration(s.track)||.01);
  const elapsed=s.native?(Number(s.elapsed)||0)+Math.min(.20,(time()-(s.at||time()))/1000):Math.max(0,(s.audio?.currentTime||0)-(s.start||0));
  return {playing:true,elapsed:Math.max(0,Math.min(total,elapsed)),duration:total,at:time(),trackId:s.track.id,index};
 }
 globalThis.catarinaCartPoly={
  isPlaying:(index,id)=>{const s=sessions.get(index);return !!(s&&s.confirmed&&s.track.id===id)},
  isStarting:index=>{const s=sessions.get(index);return !!(s&&!s.confirmed)},
  anyPlaying:()=>sessions.size>0,
  hasTrack:id=>[...sessions.values()].some(s=>s.track.id===id),
  progress,stop,stopAll,
  async setLoop(index,loop){
   const s=sessions.get(index);if(!s)return;
   s.loop=!!loop;
   if(s.native)await api(nativeRoute(s),{action:'loop',loop:s.loop});
   else if(s.audio)s.audio.loop=s.loop&&!s.cropped;
  }
 };
 async function playBrowser(s){
  const audio=new Audio();s.audio=audio;
  audio.preload='auto';
  if(s.sink){
   if(typeof audio.setSinkId!=='function')throw new Error('O navegador não permite selecionar esta saída de áudio.');
   await audio.setSinkId(s.sink);
  }
  if(!isCurrent(s))return;
  const start=Math.max(0,Number(s.track.edit?.in)||0);
  const out=Number(s.track.edit?.out)||0;
  s.start=start;s.cropped=start>0||out>0;
  const check=()=>{
   if(!isCurrent(s)||!s.confirmed)return;
   const endAt=out>0?out:(Number.isFinite(audio.duration)?audio.duration:Infinity);
   if(audio.currentTime<endAt-.025)return;
   if(s.loop){if(s.cropped)audio.currentTime=start;return}
   end(s,'fim');
  };
  audio.addEventListener('timeupdate',check);
  audio.addEventListener('ended',()=>{if(!isCurrent(s))return;if(s.loop&&s.cropped){audio.currentTime=start;audio.play().catch(()=>end(s,'erro'))}else if(!s.loop)end(s,'fim')});
  audio.addEventListener('error',()=>{if(isCurrent(s))end(s,'erro')});
  audio.src='/api/media/'+encodeURIComponent(s.track.id);
  audio.loop=s.loop&&!s.cropped;
  // The selected playback device is explicitly honored; an unavailable
  // custom device is an error, never a silent reroute to the station output.
  audio.volume=Math.min(1,volumeFor(s)/100*Math.max(0,Number(s.track.edit?.gain??1)));
  audio.load();
  await new Promise((resolve,reject)=>{
   const timer=setTimeout(()=>reject(new Error('Tempo esgotado ao abrir o arquivo.')),10000);
   audio.addEventListener('loadedmetadata',()=>{clearTimeout(timer);resolve()},{once:true});
   audio.addEventListener('error',()=>{clearTimeout(timer);reject(new Error('Falha ao abrir o áudio.'))},{once:true});
  });
  if(!isCurrent(s))return;
  if(start>0)audio.currentTime=start;
  s.duration=Math.max(.01,(out>0?out:audio.duration)-start);
  await audio.play();
  if(!isCurrent(s)){audio.pause();return}
  s.confirmed=true;
 }
 engine.playOverlay=async function(id,preview=false,index=null,fromSequence=false){
  if(preview||index===null||index===undefined)return originalPlay(id,preview,index,fromSequence);
  if(!Number.isInteger(index)||index<0||index>=24)throw Error('Botão inválido.');
  if(sessions.has(index)){stop(index);return}
  const t=track(id);if(!t)throw Error('Áudio não encontrado no cadastro.');
  if(!fromSequence){engine.cartAutoGeneration++;engine.cartAutoHops=0}
  const route=routeFor(index),s={index,track:structuredClone(t),loop:!!cartOption(index).loop,chain:engine.cartAutoGeneration,aux:route.aux,native:route.native,device:route.device,sink:route.sink,confirmed:false,duration:trackDuration(t),elapsed:0,at:time(),levels:null,lastVolume:-1};
  if(s.native&&!s.device)throw Error('Configure a placa WASAPI dos BOTÕES / AUXILIAR em Ajustes.');
  sessions.set(index,s);engine.duck();renderCarts();
  const startRequestedAt=time();
  try{
   if(s.native){
    const volume=volumeFor(s);
    const response=await api(nativeRoute(s),{action:'play',trackId:id,deviceId:s.device,volume,loop:s.loop});
    if(!isCurrent(s)){await api(nativeRoute(s),{action:'stop'}).catch(()=>{});return}
    s.confirmed=true;s.lastVolume=volume;s.at=time();s.duration=Number(response.durationSec)||s.duration;
   }else await playBrowser(s);
   if(!isCurrent(s))return;
   const latencyMs=Math.round(time()-startRequestedAt);
   window.catarinaLastCartStart={index,latencyMs,native:s.native,at:Date.now()};
   if(latencyMs>350)console.info(`Disparo do botão ${index+1}: ${latencyMs} ms entre o clique e o início (${s.native?'WASAPI':'navegador'}).`);
   announce(s,'inicio');engine.duck();renderCarts();
  }catch(error){
   if(isCurrent(s))end(s,'erro');
   throw new Error('Disparo não iniciado: '+error.message);
  }
 };
 engine.stopAll=function(...args){stopAll();return originalStopAll(...args)};
 engine.duck=function(){
  originalDuck();
  if(!sessions.size||!this.ctx||!state)return;
  // Keep the existing duck and bed behavior while several buttons are heard.
  if(this.program?.gain)this.program.gain.setTargetAtTime(state.settings.duck,this.ctx.currentTime,.12);
  if(this.bedGain?.gain)this.bedGain.gain.setTargetAtTime(state.settings.bed*.35*(window.catarinaMixer?.gainFactor('bed')??1),this.ctx.currentTime,.16);
 };
 let polling=false;
 setInterval(async()=>{
  if(polling||!sessions.size)return;
  polling=true;
  try{
   await Promise.all([...sessions.values()].map(async s=>{
    if(!isCurrent(s)||!s.confirmed)return;
    const desired=volumeFor(s);
    if(!s.native){if(s.audio)s.audio.volume=Math.min(1,desired/100*Math.max(0,Number(s.track.edit?.gain??1)));return}
    try{
     const data=await api(nativeRoute(s)+'&levels=1');
     if(!isCurrent(s))return;
     s.levels=data;s.at=time();s.elapsed=Math.max(0,Number(data.elapsedSec)||0);
     if(data.durationSec>0)s.duration=Number(data.durationSec);
     if(!data.playing){end(s,'fim');return}
     if(desired!==s.lastVolume){await api(nativeRoute(s),{action:'volume',volume:desired});if(isCurrent(s))s.lastVolume=desired}
    }catch(error){if(isCurrent(s))console.warn('Monitoramento WASAPI do botão',s.index,error.message)}
   }));
   emitMeters();
  }finally{polling=false}
 },130);
})();
