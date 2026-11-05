'use strict';
function trackGain(t){return t?.edit?Number(t.edit.gain):1}
function transitionCategory(t){
 if(!t)return '';
 if(t.speech||t.id?.startsWith('@TTS:')||t.id?.startsWith('@SMART:'))return 'tts';
 return t.kind||'';
}
function trackTransition(t){
 const category=transitionCategory(t),specific=state?.settings?.transitions?.[category];
 return specific||{crossfade:state?.settings?.crossfade||0,fadeIn:state?.settings?.fadeIn||0,fadeOut:state?.settings?.fadeOut||0};
}
// Without a per-file override, category profiles prevent unintended overlap
// (especially around commercials). An explicit per-file transition is an
// intentional override and must work with jingles and commercials as well.
function transitionOverlap(outgoing,incoming){
 if(!outgoing||!incoming||['pause','reading','missing','bed'].includes(outgoing.kind)||['pause','reading','missing','bed'].includes(incoming.kind))return 0;
 const individual=outgoing.edit?.transitionSeconds;
 const outgoingSeconds=individual==null?Number(trackTransition(outgoing).crossfade)||0:Number(individual);
 const incomingCap=individual!=null||outgoing.kind==='music'&&incoming.kind==='music'?15:Number(trackTransition(incoming).crossfade)||0;
 // Music into a station ID can overlap by 2s without adding any fade-in
 // to the ID. Explicit per-song 0 still means a precise cut, not a fade.
 if(individual==null&&outgoing.kind==='music'&&incoming.kind==='jingle'&&incomingCap===0)
  return Math.max(2,outgoingSeconds);
 if(individual==null&&outgoing.kind==='music'&&incoming.kind==='music')
  return Math.max(2,outgoingSeconds);
 return Math.max(0,Math.min(outgoingSeconds,incomingCap));
}
// A manually saved SEGUE is a timing instruction, even when the transition
// has zero overlap (a precise cut). It is not the same as OUT or a refrain.
function transitionCue(outgoing,end,next){
 const manual=Number(outgoing?.edit?.segue)||0;
 return manual>0?manual:trackSegue(outgoing,end,next);
}
function trackFade(t,edge){const saved=t?.edit?.[edge];return Math.max(0,Number(saved??trackTransition(t)[edge]??0)||0)}
// Overlap is not an automatic Fade In for station IDs. A jingle must sound
// immediately at its intended level while the preceding music fades out.
// Explicit jingle fade settings (category or individual) still take effect.
function transitionAttack(incoming,overlap){
 // A station ID must start at full level, including when it overlaps music.
 // Only an explicit per-file fade-in is permitted to soften its attack.
 // This also prevents a saved category profile from silently fading jingles.
 if(incoming?.kind==='jingle')return incoming.edit?.fadeIn==null?0:Math.max(0,Number(incoming.edit.fadeIn)||0);
 const fadeIn=trackFade(incoming,'fadeIn');
 return Math.max(0,Number(overlap)||0,fadeIn);
}
function automaticSegueLead(t,next){
 const overlap=transitionOverlap(t,next);
 if(t?.kind!=='music')return overlap;
 if(t?.edit?.transitionSeconds===0)return 0;
 const analysed=typeof window!=='undefined'?Number(window.catarinaLiveWave?.trailingQuietLead?.(t.id,Number(t.edit?.out)||Number(t.duration)||0,Number(t.edit?.in)||0))||0:0;
 return Math.max(2,overlap,analysed);
}
function trackSegue(t,end,next){const point=Number(t?.edit?.segue)||0;return point>0?point:Math.max(0,end-automaticSegueLead(t,next))}
function trackDuration(t){if(!t)return 0;const start=Number(t.edit?.in)||0,raw=Number(t.duration)||0,end=Number(t.edit?.out)||raw;return Math.max(0,(raw&&end?Math.min(raw,end):end)-start)}
function playbackDone(d){return !d||!!d.segment?.done||(!d.segment?.loop&&!!d.audio?.ended)}
function shouldRetryPlaybackFailure(count,automatic){return !!automatic&&Number.isFinite(count)&&count<8}
// A scheduled commercial/program block can arrive while the next MP3/TTS is
// loading. Even if that load fails and the engine becomes 'stopped', the
// pending hard start must still be honored. Explicit PAUSA never is bypassed.
function shouldResumePendingSchedule(automatic,mode,pauseHold){return !!automatic&&!pauseHold&&(mode==='playing'||mode==='stopped')}
// A damaged generated voice file is not a failure of the music player.
function isGeneratedSpeechEntry(entry){
 const ref=entry?.trackId;
 return typeof ref==='string'&&(ref.startsWith('@TTS:')||ref.startsWith('@SMART:'));
}
function programLoop(t){return t?.kind==='bed'}
function loopingBedOnAir(deck){return deck?.track?.kind==='bed'&&!!deck?.segment?.loop&&!deck?.segment?.done}
function playbackStart(d){return d?.segment?.start??(Number(d?.track?.edit?.in)||0)}
function playbackEnd(d){return d?.segment?.end??d?.audio?.duration??0}
function playbackElapsed(d){const pos=Math.max(0,(d?.audio?.currentTime||0)-playbackStart(d)),len=playbackLength(d);return (d?.segment?.completed||0)+(Number.isFinite(len)&&len>0?Math.min(pos,len):pos)}
function playbackLength(d){return Math.max(0,playbackEnd(d)-playbackStart(d))}
function playbackRemaining(d){return Math.max(0,playbackEnd(d)-(d?.audio?.currentTime||0))}
class MediaSegment{
 constructor(audio,gain,ctx,onEnd=()=>{},loop=false){
  this.audio=audio;this.gain=gain;this.ctx=ctx;this.onEnd=onEnd;this.loop=loop;this.active=false;this.done=true;this.token=0;this.start=0;this.end=0;this.volume=1;this.timer=null;this.cancelLoad=null;this.looping=false;this.completed=0;this.lastPosition=0;
  for(const event of ['playing','seeked','ratechange'])audio.addEventListener(event,()=>{if(this.active&&!audio.paused){this.arm();this.beginTick()}});
  audio.addEventListener('pause',()=>{if(this.active&&audio.paused){this.silence();this.pauseTick()}});audio.addEventListener('waiting',()=>{if(this.active&&audio.readyState<3){this.silence();this.pauseTick()}});audio.addEventListener('seeking',()=>{if(this.active&&audio.seeking){this.silence();this.pauseTick()}});
  audio.addEventListener('timeupdate',()=>this.tick());
  audio.addEventListener('ended',()=>{if(this.active&&this.customLoop)this.tick(true)});
 }
 silence(){const now=this.ctx.currentTime;this.gain.gain.cancelScheduledValues(now);this.gain.gain.setValueAtTime(0,now)}
 pauseTick(){clearInterval(this.timer);this.timer=null}
 beginTick(){if(!this.active||this.done||this.timer||this.audio.paused)return;this.timer=setInterval(()=>this.tick(),80)}
 stop(){this.token++;this.active=false;this.done=true;this.looping=false;if(this.cancelLoad)this.cancelLoad();this.pauseTick();this.silence()}
 async waitEvent(event,ready){if(ready())return;await new Promise((resolve,reject)=>{let closed=false;const close=error=>{if(closed)return;closed=true;clearTimeout(timer);this.audio.removeEventListener(event,success);this.audio.removeEventListener('error',failure);this.cancelLoad=null;error?reject(error):resolve()};const success=()=>close(),failure=()=>close(new Error('Não foi possível abrir o arquivo de áudio.'));const timer=setTimeout(()=>close(new Error('Tempo esgotado ao carregar o áudio.')),15000);this.audio.addEventListener(event,success,{once:true});this.audio.addEventListener('error',failure,{once:true});this.cancelLoad=()=>close(new Error('Carregamento cancelado.'))})}
 async prepare(track,src,position=null){
  this.stop();const token=this.token;this.done=false;this.active=true;this.track=structuredClone(track);this.volume=trackGain(track);this.completed=0;this.lastPosition=0;this.audio.pause();this.audio.src=src;this.audio.load();
  await this.waitEvent('loadedmetadata',()=>this.audio.readyState>=1);if(token!==this.token)throw new Error('Carregamento cancelado.');
  const raw=this.audio.duration;this.start=Number(track.edit?.in)||0;this.end=Math.min(Number(track.edit?.out)||raw,raw);this.clampedChorus=false;
  // VBR metadata can differ from the duration reported when a chorus was
  // batch-tagged. Preserve the LENGTH and relocate the clip inside the real
  // audio instead of failing the whole playout when the mark overruns EOF.
  if(track.isChorus&&Number.isFinite(raw)&&raw>=3){
   const wanted=Math.min(90,Math.max(3,(Number(track.edit?.out)||raw)-this.start));
   if(this.start>=raw-.01||this.end-this.start<3-1e-3){this.start=Math.max(0,raw-wanted);this.end=raw;this.clampedChorus=true}
  }
  if(!Number.isFinite(this.end)||this.start<0||this.end-this.start<(track.isChorus?Math.min(3,raw):.01)||!Number.isFinite(this.volume)||this.volume<0||this.volume>2)throw new Error('Confira os pontos de início/fim e a duração atual deste arquivo.');
  this.croppedEnd=Number(track.edit?.out)>0&&this.end<raw-.005;this.configureLoop();
  const target=position===null?this.start:Math.max(this.start,Math.min(this.end-.01,position));if(Math.abs(this.audio.currentTime-target)>.001){this.audio.currentTime=target;await this.waitEvent('seeked',()=>!this.audio.seeking)}
  // Start the lightweight polling clock only when playback actually starts;
  // paused, buffering and prepared-but-idle decks consume no polling cycles.
  // WebAudio timing and media timeupdate/ended remain independent safeguards.
  if(token!==this.token)throw new Error('Carregamento cancelado.');this.lastPosition=target;this.beginTick();
 }
 configureLoop(){this.customLoop=this.loop&&(this.start>0||Number(this.track?.edit?.out)>0);this.audio.loop=this.loop&&!this.customLoop}
 setLoop(value){this.loop=!!value;this.configureLoop();if(this.active&&!this.audio.paused){this.arm();this.tick()}}
 arm(){
  if(!this.active||this.done)return;const now=this.ctx.currentTime;this.gain.gain.cancelScheduledValues(now);this.gain.gain.setValueAtTime(this.volume,now);
  if(this.loop&&!this.customLoop)return;const remaining=Math.max(0,this.end-this.audio.currentTime)/Math.max(.1,this.audio.playbackRate);this.gain.gain.setValueAtTime(0,now+remaining);
 }
 setGain(value){this.volume=value;if(this.active&&!this.audio.paused)this.arm()}
 tick(natural=false){
  if(!this.active||this.done||this.looping||(!natural&&this.audio.paused))return;if(this.loop&&!this.customLoop){const pos=this.audio.currentTime;if(this.lastPosition-pos>(this.end-this.start)/2)this.completed+=this.end-this.start;this.lastPosition=pos;return}if(!this.loop&&!this.croppedEnd)return;
  if(!natural&&this.audio.currentTime<this.end-.001)return;
  if(this.customLoop){this.completed+=this.end-this.start;this.looping=true;const token=this.token;this.silence();this.audio.pause();this.audio.currentTime=this.start;this.audio.play().then(()=>{if(this.token===token){this.looping=false;this.arm()}}).catch(()=>{if(this.token===token){this.looping=false;this.stop();this.onEnd()}});return}
  // A WebAudio gain deadline silences the tail even if a UI timer is delayed.
  this.done=true;this.pauseTick();this.silence();this.audio.pause();this.onEnd();
 }
}
