'use strict';
// The queue's on-air timeline follows the real audio clock. Scrubbing is
// opt-in because seeking a live FM feed can cause an abrupt on-air jump.
(() => {
 const key='catarina.queue.allowLiveSeek.v1';
 let seekUnlocked=false;
 try{seekUnlocked=localStorage.getItem(key)==='true'}catch{}
 let bar=null,fill=null,lastSecond=-1,lastRatio=-1,drag=null,animationFrame=0,seekPending=null;
 const format=seconds=>{
  const whole=Math.max(0,Math.floor(seconds));
  return String(Math.floor(whole/60)).padStart(2,'0')+':'+String(whole%60).padStart(2,'0');
 };
 const clamp=(value,min,max)=>Math.max(min,Math.min(max,value));
 function activeInfo(e){
  const d=e.active;
  if(!d?.track||!d.entry||d.entry.id!==bar?.parentElement?.dataset.playingEntry)return null;
  const start=playbackStart(d),length=playbackLength(d);
  const fallback=Number(d.audio?.duration)-start;
  const total=Number.isFinite(length)&&length>0?length:fallback;
  return {d,start,total,valid:Number.isFinite(total)&&total>0};
 }
 function canSeek(e){
  const info=activeInfo(e);
  return (!e.nativeOfficial||typeof e.nativeSeek==='function')&&seekUnlocked&&typeof leaseReady!=='undefined'&&leaseReady&&!e.busy&&!e.transportBusy&&!seekPending&&
   ['playing','paused'].includes(e.mode)&&!!info?.valid&&!info.d.segment?.done;
 }
 function setAccess(){
  document.body.classList.toggle('catarina-seek-unlocked',seekUnlocked);
  if(!bar)return;
  bar.setAttribute('role',seekUnlocked?'slider':'progressbar');
  bar.setAttribute('aria-label',seekUnlocked?'Arraste para avançar ou retroceder o áudio no ar':'Progresso do áudio tocando agora · controle bloqueado');
  bar.tabIndex=seekUnlocked?0:-1;
 }
 function seekTo(ratio,e=engine){
  if(!canSeek(e))return false;
  const {d,start,total}=activeInfo(e);
  // Leave a short tail at 100%; seeking directly to the media endpoint can
  // fire an unexpected 'ended' and trigger the next item immediately.
  const tail=Math.min(.25,total*.1),target=start+Math.min(Math.max(0,total-tail),clamp(ratio,0,1)*total);
  if(e.nativeOfficial){
   // WASAPI uses its own real-time clock: writing virtual audio.currentTime
   // would only move the interface, not the sound actually going to air.
   seekPending={entryId:d.entry.id};
   void Promise.resolve().then(()=>e.nativeSeek(target-start,d.entry.id)).catch(error=>{
    toast('Não foi possível avançar o áudio WASAPI: '+error.message,true);
   }).finally(()=>{
    seekPending=null;lastRatio=-1;lastSecond=-1;update(e);
    if(typeof decorateQueueTimes==='function')decorateQueueTimes(false);
   });
   return true;
  }
  try{
   d.audio.currentTime=target;
   // An already running station stamp belongs to the old playback position.
   // Stop it instead of letting its voice play at the wrong song timestamp.
   if(d.stamp?.started)d.stamp.stop('interrompido');
   if(d.fadeOutArmed&&e.ctx&&d.gain?.gain){
    const gain=d.gain.gain,now=e.ctx.currentTime;
    gain.cancelScheduledValues(now);gain.setValueAtTime(1,now);d.fadeOutArmed=false;
   }
   d.crossfadeTried=false;
   lastRatio=-1;lastSecond=-1;update(e);
   if(typeof decorateQueueTimes==='function')decorateQueueTimes(false);
   return true;
  }catch(error){toast('Não foi possível mudar a posição do áudio: '+error.message,true);return false}
 }
 function update(e){
  if(!bar?.isConnected||!fill)return;
  if(drag||seekPending)return;
  const info=activeInfo(e);if(!info)return;
  const {d,start,total,valid}=info;
  const smooth=e.nativeOfficial?e.nativeDisplayElapsed?.(d):null;
  const position=Math.max(0,(Number(smooth??d.audio?.currentTime)||0)-start);
  const ratio=valid?Math.max(0,Math.min(100,position/total*100)):0;
  // A long song moves less than .08% between the engine's 100 ms ticks.
  // That old threshold caused visible jumps; paint every meaningful change.
  if(Math.abs(ratio-lastRatio)>.001){fill.style.width=ratio.toFixed(3)+'%';lastRatio=ratio}
  const whole=Math.floor(position);
  if(whole!==lastSecond){
   bar.title=(valid?`${format(position)} de ${format(total)}`:'Duração do áudio ainda não disponível')+(seekUnlocked?' · clique ou arraste para mudar a posição':' · bloqueado em Ferramentas');
   bar.setAttribute('aria-valuenow',String(Math.round(ratio)));
   bar.setAttribute('aria-valuetext',valid?`${format(position)} de ${format(total)}`:'Duração desconhecida');
   lastSecond=whole;
  }
  bar.parentElement.classList.toggle('catarina-current-paused',e.mode==='paused');
 }
 function animate(){
  animationFrame=0;
  if(!bar?.isConnected||engine.mode!=='playing'||!activeInfo(engine))return;
  update(engine);
  animationFrame=requestAnimationFrame(animate);
 }
 function startAnimation(){
  if(!animationFrame&&bar?.isConnected&&engine.mode==='playing'&&activeInfo(engine))
   animationFrame=requestAnimationFrame(animate);
 }
 function ratioFromPointer(event){
  const rect=bar.getBoundingClientRect();
  return rect.width>0?clamp((event.clientX-rect.left)/rect.width,0,1):0;
 }
 function preview(ratio){
  if(fill)fill.style.width=(ratio*100).toFixed(3)+'%';
  bar?.classList.add('is-scrubbing');
 }
 function endDrag(commit,event){
  if(!drag)return;
  const previous=drag;drag=null;
  bar?.classList.remove('is-scrubbing');
  if(bar?.hasPointerCapture?.(previous.pointerId))bar.releasePointerCapture(previous.pointerId);
  if(commit&&previous.entryId===engine.active?.entry?.id&&bar?.isConnected){
   seekTo(event?ratioFromPointer(event):previous.ratio);
  }
  lastRatio=-1;lastSecond=-1;update(engine);
 }
 function bindScrubbing(){
  bar.addEventListener('pointerdown',event=>{
   if(event.button!==0||event.isPrimary===false||!canSeek(engine))return;
   event.preventDefault();event.stopPropagation();
   drag={pointerId:event.pointerId,entryId:engine.active.entry.id,ratio:ratioFromPointer(event)};
   try{bar.setPointerCapture(event.pointerId)}catch{}
   preview(drag.ratio);
  });
  bar.addEventListener('pointermove',event=>{
   if(!drag||event.pointerId!==drag.pointerId)return;
   event.preventDefault();event.stopPropagation();
   drag.ratio=ratioFromPointer(event);preview(drag.ratio);
  });
  bar.addEventListener('pointerup',event=>{
   if(!drag||event.pointerId!==drag.pointerId)return;
   event.preventDefault();event.stopPropagation();endDrag(true,event);
  });
  bar.addEventListener('pointercancel',()=>endDrag(false));
  bar.addEventListener('lostpointercapture',()=>endDrag(false));
  bar.addEventListener('keydown',event=>{
   if(!canSeek(engine))return;
   const info=activeInfo(engine);if(!info)return;
   const smooth=engine.nativeOfficial?engine.nativeDisplayElapsed?.(info.d):null;
   const current=clamp((Number(smooth??info.d.audio?.currentTime)-info.start)/info.total,0,1);
   let next;
   if(event.key==='ArrowLeft')next=current-5/info.total;
   else if(event.key==='ArrowRight')next=current+5/info.total;
   else if(event.key==='Home')next=0;
   else if(event.key==='End')next=1;
   else return;
   event.preventDefault();event.stopPropagation();seekTo(clamp(next,0,1));
  });
 }
 function attach(){
  drag=null;
  const card=document.querySelector('#queue .current-program-item[data-playing-entry]');
  if(!card){bar=null;fill=null;return}
  bar=document.createElement('div');bar.className='catarina-current-progress';
  bar.setAttribute('role','progressbar');bar.setAttribute('aria-label','Progresso do áudio tocando agora');
  bar.setAttribute('aria-valuemin','0');bar.setAttribute('aria-valuemax','100');
  fill=document.createElement('span');fill.className='catarina-current-progress-fill';
  bar.append(fill);card.append(bar);lastRatio=-1;lastSecond=-1;
  setAccess();bindScrubbing();update(engine);startAnimation();
 }
 const menu=document.querySelector('.queue-panel .queue-tools-menu');
 if(menu){
  const setting=document.createElement('label');setting.className='v58-live-seek-option';
  const checkbox=document.createElement('input');checkbox.type='checkbox';checkbox.id='queueLiveSeekEnabled';checkbox.checked=seekUnlocked;
  const name=document.createElement('span');name.textContent='Liberar clique e arraste na barra TOCANDO AGORA';
  setting.append(name,checkbox);menu.append(setting);
  checkbox.addEventListener('change',()=>{
   seekUnlocked=checkbox.checked;
   try{localStorage.setItem(key,String(seekUnlocked))}catch{}
   if(!seekUnlocked)endDrag(false);
   setAccess();lastSecond=-1;update(engine);
   toast(seekUnlocked?'Barra liberada. Avançar/retroceder altera o áudio OFICIAL.':'Barra bloqueada. Agora serve somente para acompanhar o áudio.');
  });
 }
 document.addEventListener('click',event=>{
  if(event.target.closest?.('.catarina-current-progress'))event.stopImmediatePropagation();
 },true);
 const previousRender=renderProgramQueue;
 renderProgramQueue=function(...args){const result=previousRender.apply(this,args);attach();return result};
 const previousFrame=AudioEngine.prototype.frame;
 AudioEngine.prototype.frame=function(...args){const result=previousFrame.apply(this,args);update(this);startAnimation();return result};
 window.catarinaQueueSeekTo=seekTo;
 attach();
})();
