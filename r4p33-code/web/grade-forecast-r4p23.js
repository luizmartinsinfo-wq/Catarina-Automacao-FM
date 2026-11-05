/* Visual-only, rolling timeline for future GRADE and MAPA blocks.
 * This module never changes the on-air queue or the hard-start scheduler. */
((root)=>{
 'use strict';
 const DAY=24*60*60*1000;
 // Only used while the real duration is being read. Never used by the player.
 const defaults={music:210,commercial:30,jingle:8,voice:20,news:90,spot:30,folder:210};
 function durationEstimate(ref,track,durationOf){
  if(ref==='@PAUSA'||track?.kind==='reading'||track?.kind==='pause'||track?.kind==='bed'){
   return {seconds:0,manual:true,provisional:false};
  }
  if(track?.kind==='missing'||String(ref).startsWith('@VAZIO:'))return {seconds:0,manual:true,provisional:true};
  const measured=Number(track&&durationOf(track));
  if(Number.isFinite(measured)&&measured>0)return {seconds:measured,manual:false,provisional:false};
  const kind=track?.kind||'';
  const fallback=defaults[kind]||(String(ref).includes('VINHETA')?8:kind==='commercial'?30:210);
  return {seconds:fallback,manual:false,provisional:true};
 }
 function calculate(blocks,resolveTrack,durationOf,nowMs=Date.now(),pendingEndMs=NaN){
  let cursor=Number.isFinite(pendingEndMs)?Math.max(nowMs,pendingEndMs):nowMs;
  let dependent=false,uncertain=false;
  return (blocks||[]).map(block=>{
   const scheduled=Date.parse(block.at);
   const anchor=Number.isFinite(scheduled)?scheduled:cursor;
   const hard=!!(block.hardStart||block.hard);
   const disabled=!!(block.disabled||block.removed);
   // Disabled blocks remain visible at their original timestamp but must not
   // change the clock of any playable item after them.
   if(disabled)return {startMs:anchor,endMs:anchor,scheduledMs:anchor,hard,
    disabled:true,provisional:false,manual:false,dependent:false,
    rows:(block.trackIds||[]).map(()=>({startMs:anchor,discarded:true,disabled:true}))};
   if(hard){cursor=anchor;dependent=false;uncertain=false}
   else cursor=Math.max(cursor,anchor);
   const start=cursor;
   const accepted=Array.isArray(block.playIndices)?new Set(block.playIndices):null;
   let provisional=false,manual=false;
   const rows=(block.trackIds||[]).map((ref,index)=>{
    const discarded=!!(accepted&&!accepted.has(index));
    const selected=block.chosenTrackIds?.[index]||ref;
    const tr=resolveTrack(selected,ref,index,block);
    const result=durationEstimate(ref,tr,durationOf);
    const row={startMs:cursor,discarded,provisional:result.provisional||uncertain,dependent,manual:result.manual};
    if(!discarded){
     provisional ||= result.provisional;
     manual ||= result.manual;
     if(result.manual)dependent=true;
     else cursor+=result.seconds*1000;
     if(result.provisional)uncertain=true;
    }
    return row;
   });
   return {startMs:start,endMs:cursor,provisional:provisional||uncertain,manual,dependent,hard,rows,scheduledMs:anchor};
  });
 }
 function clock(ms){return new Date(ms).toLocaleTimeString('pt-BR',{hour:'2-digit',minute:'2-digit',second:'2-digit'})}
 const api={calculate,clock,DAY,durationEstimate};
 root.catarinaGradeForecast=api;
 if(typeof module==='object'&&module.exports)module.exports=api;
})(globalThis);
