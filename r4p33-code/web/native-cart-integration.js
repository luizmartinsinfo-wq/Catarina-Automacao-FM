/* Independent WASAPI streams for CART and AUX outputs. Normal audio can run
 * while the program is on air; loops and button chains preserve WebAudio. */
(()=>{
 'use strict';
 const panel=document.querySelector('.native-cart-test-panel');
 if(!panel)return;
 const $=id=>document.getElementById(id);
 const originalPlay=engine.playOverlay.bind(engine);
 const originalStop=engine.stopOverlay.bind(engine);
 let activeNative=null,startBusy=false,pendingStop=false;
 let nativeVolumeTimer=null,nativeVolumeBusy=false,lastNativeVolume=-1;
 let previousStop=Promise.resolve();
 const saved=()=>state?.settings;
 const levelPrefix=aux=>aux?'catarinaNativeAux':'catarinaNativeButtons';
 const silenceLevels=aux=>{const prefix=levelPrefix(aux),at=performance.now();globalThis[prefix+'Levels']={left:0,right:0,at};globalThis[prefix+'SourceLevels']={left:0,right:0,at};globalThis[prefix+'Active']=false;globalThis[prefix+'Device']=''};
 const publishLevels=(data,aux)=>{const prefix=levelPrefix(aux),at=performance.now();globalThis[prefix+'Levels']={left:data.playing?Number(data.rmsLeft)||0:0,right:data.playing?Number(data.rmsRight)||0:0,at};globalThis[prefix+'SourceLevels']={left:data.playing?Number(data.sourceRmsLeft)||0:0,right:data.playing?Number(data.sourceRmsRight)||0:0,at};globalThis[prefix+'Active']=!!data.playing};
 // Fonte independente para a posicao do grafico dos botoes WASAPI.
 const clearProgress=()=>{globalThis.catarinaNativeCartProgress=null};
 const publishProgress=(current,data)=>{
  const previous=globalThis.catarinaNativeCartProgress;
  const fallback=Number(current.duration)||(typeof trackDuration==='function'?Number(trackDuration(current)):0)||0;
  globalThis.catarinaNativeCartProgress={
   trackId:current.id,index:engine.overlayCart,
   duration:Number(data.durationSec)>0?Number(data.durationSec):Math.max(.01,Number(previous?.duration)||fallback),
   elapsed:Math.max(0,Number(data.elapsedSec)||0),
   playing:!!data.playing&&!data.paused,at:performance.now()
  };
 };
 const effectiveVolume=target=>{
  const settings=saved()||{};
  const fader=target.aux?(settings.auxVolume??0.8):(settings.buttonsVolume??0.8);
  // GERAL applies to the physical AR endpoint, not independent button plates.
  const onAir=(settings.officialEngine||'wasapi')==='wasapi'&&target.device&&target.device===settings.wasapiOfficialDevice;
  const master=onAir?(settings.master??1)*(globalThis.catarinaMixer?.gainFactor('official')??1):1;
  return Math.max(0,Math.min(100,Math.round(100*fader*master*(globalThis.catarinaMixer?.gainFactor(target.aux?'aux':'buttons')??1))));
 };
 function scheduleNativeVolume(){
  if(!activeNative||nativeVolumeTimer)return;
  nativeVolumeTimer=setTimeout(async()=>{
   nativeVolumeTimer=null;
   if(!activeNative||nativeVolumeBusy)return;
   const current=activeNative,desired=effectiveVolume(current.nativeTarget);
   if(desired===lastNativeVolume)return;
   nativeVolumeBusy=true;
   let failed=false;
   try{await api(current.nativeRoute,{action:'volume',volume:desired});if(activeNative===current)lastNativeVolume=desired}
   catch(error){failed=true;if(activeNative===current)$('nativeCartStatus').textContent='Falha no volume dos botões: '+error.message}
   finally{nativeVolumeBusy=false;if(activeNative&&effectiveVolume(activeNative.nativeTarget)!==(failed?desired:lastNativeVolume))scheduleNativeVolume()}
  },90);
 }
 globalThis.catarinaNativeCartSyncVolume=scheduleNativeVolume;
 const routeFor=index=>{
  const config=index!==null&&index!==undefined?cartOption(index).outputDevice||'':'';
  if(config&&config!=='@aux'&&config!=='@windows')return null;
  if(config==='@aux')return {api:'native-aux',device:saved()?.wasapiAuxDevice,mode:saved()?.auxEngine,volume:saved()?.auxVolume??0.8,aux:true};
  return {api:'native-cart',device:saved()?.wasapiButtonsDevice,mode:saved()?.buttonsEngine,volume:saved()?.buttonsVolume??0.8,aux:false};
 };
 const nativeTarget=(t,index)=>{
  if(!t?.path||!/\.(mp3|wav)$/i.test(t.path))return null;
  if(index!==null&&index!==undefined){const option=cartOption(index);if(option?.loop||option?.next)return null}
  const target=routeFor(index);
  if(!target||!target.device||(target.mode||'wasapi')!=='wasapi')return null;
  return target;
 };
 engine.playOverlay=async function(id,preview=false,index=null,fromSequence=false){
  if(preview)return originalPlay(id,preview,index,fromSequence);
  const t=track(id),target=nativeTarget(t,index);
  if(!target){
   if(activeNative)engine.stopOverlay('interrompido');
   await previousStop;
   clearProgress();
   return originalPlay(id,preview,index,fromSequence);
  }
  if(startBusy)throw Error('Aguarde o disparo anterior iniciar.');
  if(activeNative?.id===id&&engine.overlayCart===index){engine.stopOverlay('interrompido');return}
  if(activeNative)engine.stopOverlay('interrompido');else originalStop('interrompido');
  await previousStop;
  engine.cartAutoGeneration++;
  engine.cartAutoHops=0;
  startBusy=true;pendingStop=false;
  try{
   const startingVolume=effectiveVolume(target);
   const response=await api(target.api,{action:'play',trackId:id,deviceId:target.device,volume:startingVolume});
   if(pendingStop){await api(target.api,{action:'stop'});return}
   activeNative={...structuredClone(t),nativeRoute:target.api,nativeTarget:target};
   globalThis[levelPrefix(target.aux)+'Device']=target.device||'';
   lastNativeVolume=startingVolume;
   globalThis[levelPrefix(target.aux)+'Active']=true;
   engine.overlayTrack=activeNative;
   engine.overlayCart=index;
   engine.overlayOnAux=target.aux;
   publishProgress(activeNative,{elapsedSec:Number(response.elapsedSec)||0,durationSec:response.durationSec,playing:true});
   // O ducking da programacao acompanha o disparo, inclusive se o player
   // nativo e o da grade estiverem em motores de audio diferentes.
   engine.duck?.();
   renderCarts();
   await engine.event('inicio',t,'cart','WASAPI '+(target.aux?'AUXILIAR':'BOTÕES')+' · '+response.device);
   $('nativeCartStatus').textContent='Disparo WASAPI: '+response.device;
  }catch(error){
   if(activeNative)engine.stopOverlay('erro');
   clearProgress();
   $('nativeCartStatus').textContent='WASAPI indisponível, usando motor anterior: '+error.message;
   await previousStop;
   return originalPlay(id,preview,index,fromSequence);
  }finally{startBusy=false;pendingStop=false}
 };
 engine.stopOverlay=function(action='interrompido'){
  if(startBusy){pendingStop=true;return}
  if(!activeNative)return originalStop(action);
  const last=activeNative;
  activeNative=null;
  clearProgress();
  silenceLevels(last.nativeTarget.aux);lastNativeVolume=-1;
  engine.overlayTrack=null;
  engine.overlayCart=null;
  engine.overlayOnAux=false;
  // Antes o ganho da grade ficava abaixado para sempre: o wrapper WASAPI
  // limpava overlayTrack mas nao restabelecia o ganho apos o ultimo botao.
  engine.duck?.();
  previousStop=api(last.nativeRoute,{action:'stop'}).catch(e=>{$('nativeCartStatus').textContent='Falha ao parar WASAPI: '+e.message});
  engine.event(action,last,'cart');
  renderCarts();
 };
 let cartLevelBusy=false;
 setInterval(async()=>{
  if(!activeNative||cartLevelBusy)return;
  const current=activeNative;
  cartLevelBusy=true;
  try{const data=await api(current.nativeRoute+'?levels=1');if(activeNative!==current)return;publishLevels(data,current.nativeTarget.aux);publishProgress(current,data);globalThis.catarinaMixer?.updateMeters?.();if(!data.playing)engine.stopOverlay('fim')}catch{if(activeNative===current)silenceLevels(current.nativeTarget.aux)}
  finally{cartLevelBusy=false}
 },55);
})();
