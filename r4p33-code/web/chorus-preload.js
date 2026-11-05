'use strict';
// Prime the NEXT chorus in a muted, never-playing media element while the
// previous record is still on air. This primes the MP3 byte-range near the
// saved cue point; the official decks and their audio routing are untouched.
const chorusWarmup={key:'',media:null,status:'',inFlight:false};
function releaseChorusWarmup(){
 if(chorusWarmup.media){chorusWarmup.media.pause();chorusWarmup.media.removeAttribute('src');chorusWarmup.media.load();chorusWarmup.media=null}
 chorusWarmup.key='';chorusWarmup.status='';chorusWarmup.inFlight=false;
}
function showChorusWarmupStatus(){
 const item=state?.queue?.[0];if(item?.trackId!=='@REFRAO')return;
 const row=[...($('queue')?.querySelectorAll('[data-entry]')||[])].find(row=>row.dataset.entry===item.id);if(!row)return;
 let label=row.querySelector('.chorus-preload-status');if(!label){label=document.createElement('small');label.className='chorus-preload-status';row.querySelector('.queue-info')?.append(label)}
 if(label){label.textContent=chorusWarmup.status;label.hidden=!chorusWarmup.status;label.classList.toggle('chorus-preload-error',chorusWarmup.status.startsWith('⚠'))}
}
function primeChorusAhead(engine){
 const head=state?.queue?.[0];
 if(head?.trackId!=='@REFRAO'||!leaseReady||engine.mode!=='playing'||engine.busy){if(chorusWarmup.key)releaseChorusWarmup();return}
 const key=head.id+'|'+state.queue.slice(1,26).map(item=>item.id+':'+item.trackId).join('|');
 if(chorusWarmup.key===key){showChorusWarmupStatus();return}
 releaseChorusWarmup();chorusWarmup.key=key;chorusWarmup.inFlight=true;chorusWarmup.status='◷ Preparando o refrão antecipadamente…';showChorusWarmupStatus();
 (async()=>{
  try{
   const preview=await api('chorus/prepare',{entryId:head.id});if(chorusWarmup.key!==key)return;
   // The chosen song (also the next full song) is persisted by the server.
   // Refresh once so the queue shows its exact source instead of a placeholder.
   await refresh();if(chorusWarmup.key!==key)return;
   const media=new Audio();chorusWarmup.media=media;media.preload='auto';media.muted=true;
   media.addEventListener('loadedmetadata',()=>{
    if(chorusWarmup.key!==key||!Number.isFinite(media.duration)||media.duration<3)return;
    const start=Math.max(0,Math.min(preview.start,media.duration-Math.min(preview.length,media.duration)));
    try{media.currentTime=start;chorusWarmup.status='◷ Carregando trecho do refrão…';showChorusWarmupStatus()}catch{}
   },{once:true});
   media.addEventListener('canplay',()=>{if(chorusWarmup.key===key){chorusWarmup.status='✓ Refrão pré-carregado';showChorusWarmupStatus()}},{once:true});
   media.addEventListener('error',()=>{if(chorusWarmup.key===key){chorusWarmup.status='⚠ Pré-carga falhou; o comando tentará abrir a música na hora';showChorusWarmupStatus()}},{once:true});
   media.src='/api/media/'+encodeURIComponent(preview.trackId);media.load();
  }catch(error){if(chorusWarmup.key===key){chorusWarmup.status='⚠ '+error.message;showChorusWarmupStatus()}}
  finally{if(chorusWarmup.key===key)chorusWarmup.inFlight=false}
 })();
}
