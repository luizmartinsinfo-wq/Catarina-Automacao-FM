'use strict';
// Best-effort, silent browser-cache warmup. Never plays or takes a queue item.
// Keeps a single short-lived media element, so loading cannot create another
// on-air source or bypass manual commands such as @PAUSA and TXT reading.
const nextAudioWarmup={key:'',audio:null};
function releaseNextAudioWarmup(){
 const audio=nextAudioWarmup.audio;
 nextAudioWarmup.key='';nextAudioWarmup.audio=null;
 if(audio){audio.removeAttribute('src');audio.load()}
}
function nextWarmupCandidate(engine){
 if(!leaseReady||!state?.queue?.length||engine.mode!=='playing')return null;
 const active=engine.active;
 if(!active?.track||!active?.audio||active.audio.paused||active.segment?.loop)return null;
 const remaining=playbackRemaining(active);
 if(!Number.isFinite(remaining)||remaining>15||remaining<=0)return null;
 // A failed Drop/TTS can be skipped at playout time. Warm the next real MP3
 // through those optional commands (and its @REFRAO) so failure recovery does
 // not create a cold-file gap. NEVER look past PAUSA, manual reading, clock,
 // or any other command: preloading must not imply that it can be bypassed.
 let entry=null,id='';
 for(const candidate of state.queue.slice(0,6)){
  const ref=String(candidate?.trackId||'');
  if(ref.startsWith('@SMART:')||ref.startsWith('@TTS:')||ref==='@REFRAO')continue;
  if(!ref||ref.startsWith('@'))return null;
  entry=candidate;id=ref;break;
 }
 // The candidate must be a concrete, locally served MP3.
 if(!entry||id===active.track.id)return null;
 const media=entryTrack(entry);
 if(!media||!['music','jingle','commercial','voice','news'].includes(media.kind))return null;
 if(!media.id||media.mediaURL||media.kind==='missing')return null;
 return {key:entry.id+'|'+id,src:'/api/media/'+encodeURIComponent(media.id)};
}
function primeNextAudioAhead(engine){
 // During deck preparation, keep the existing warmup alive. Disposing it at
 // this exact point can abort the shared browser request and undo the benefit
 // of preparing the MP3 ahead of SEGUE.
 if(engine.busy)return;
 const candidate=nextWarmupCandidate(engine);
 if(!candidate){if(nextAudioWarmup.key)releaseNextAudioWarmup();return}
 if(nextAudioWarmup.key===candidate.key)return;
 releaseNextAudioWarmup();
 const media=new Audio();media.preload='auto';media.muted=true;
 nextAudioWarmup.key=candidate.key;nextAudioWarmup.audio=media;
 media.src=candidate.src;media.load();
}
