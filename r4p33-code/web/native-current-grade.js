/* v0.85: read-only replay with an operator-held programmed PAUSA.
   This deliberately does not call /api/take, /api/queue, or /api/event. */
(()=>{
 'use strict';
 let timer=null,session='',serial=0,hold=null;
 const stop=()=>{serial++;session='';hold=null;if(timer){clearInterval(timer);timer=null}};
 const resolve=e=>{
  if(!e)return null;
  const id=e.selectedTrackId||e.trackId;
  const t=(state?.tracks||[]).find(x=>x.id===id);
  // Commands without a selected MP3 do not have a known air selection.
  if(!t||!/\.(mp3|wav)$/i.test(String(t.path||''))||t.edit||['reading','pause','missing'].includes(t.kind))return null;
  return t;
 };
 const entries=()=>((state?.queue)||[]).map((entry,index)=>({entry,index,track:resolve(entry)}));
 const blockKey=(entry,i)=>entry.blockId||`avulso-${i}`;
 const stopMarker=entry=>{
  const ref=String(entry.trackId||'').toUpperCase();
  return ref==='@PAUSA'||ref.startsWith('@LEITURA:')||ref.includes('TXT_MANUAL');
 };
 const fade=(a,b)=>{
  if(!a||!b||a.track.kind!=='music'||b.track.kind!=='music')return 0;
  if(a.entry.blockKind!=='musical'||b.entry.blockKind!=='musical'||!a.entry.blockId||a.entry.blockId!==b.entry.blockId)return 0;
  const configured=Number(state?.settings?.transitions?.music?.crossfade);
  return Number.isFinite(configured)?Math.max(0,Math.min(15,configured)):0;
 };
 const start=async({selected,device,onStatus})=>{
  stop();
  const generation=serial;
  const queue=entries();
  const first=queue.findIndex(x=>x.entry.id===selected);
  if(first<0||!queue[first].track)throw Error('O item selecionado não possui MP3 definido na fila atual. Atualize a lista.');
  const chosen=[],blocks=new Set(),ignored=[];let boundary='',pauseAt=-1;
  for(let i=first;i<queue.length&&chosen.length<12;i++){
   const x=queue[i],key=blockKey(x.entry,i);
   if(!blocks.has(key)&&blocks.size===3){boundary='Fim do limite de 3 blocos.';break}
   blocks.add(key);
   if(stopMarker(x.entry)){
    if(String(x.entry.trackId||'').toUpperCase()==='@PAUSA')pauseAt=i;
    boundary='Parada obrigatória: '+(x.entry.blockName||x.entry.trackId)+'.';break;
   }
   if(!x.track){ignored.push(x.entry.trackId);continue}
   chosen.push(x);
  }
  if(!chosen.length)throw Error('Não há MP3 reproduzível antes de uma PAUSA ou leitura manual.');
  const channel=await api('native-grade-test');
  if(generation!==serial)return;
  if(channel.playing)throw Error('O Canal 3 já está em uso. Pare o ensaio anterior antes de testar a fila da tela.');
  const reply=await api('native-grade-test',{action:'play',device:Number(device),trackId:chosen[0].track.id});
  if(generation!==serial){await api('native-grade-test',{action:'stop'});return}
  session=reply.session;
  const expected=session;
  const volume=Number(document.getElementById('nativeGradeVolume')?.value);
  await api('native-grade-test',{action:'volume',volume:Number.isFinite(volume)?volume:80});
  let nextIndex=1,busy=false;
  const pump=async()=>{
   if(busy||generation!==serial||session!==expected)return;
   busy=true;
   try{
    const p=await api('native-grade-test');
    if(generation!==serial)return;
    if(!p.playing||p.session!==expected){
     const atPause=!p.playing&&nextIndex===chosen.length&&pauseAt>=0;
     const pauseEntry=atPause?queue[pauseAt].entry:null;
     stop();
     if(atPause){
      hold={entryId:pauseEntry.id,device,onStatus};
      onStatus('⏸ PAUSA DA GRADE — AGUARDANDO PLAY NATIVO. A fila ficou intacta. Clique em PLAY NATIVO para continuar após @PAUSA.');
     }else onStatus('Ensaio da fila atual concluído ou substituído. '+boundary);
     return;
    }
    if(!p.paused&&p.queuedCount===0&&nextIndex<chosen.length){
     const previous=chosen[nextIndex-1],next=chosen[nextIndex];
     const overlap=next.index===previous.index+1?fade(previous,next):0;
     await api('native-grade-test',{action:'autoqueue',session:expected,trackId:next.track.id,fadeSec:overlap});
     nextIndex++;
    }
    if(generation!==serial)return;
    onStatus(`FILA DESTA TELA: ${nextIndex}/${chosen.length} MP3 preparados · ${Math.round(p.remainingSec||0)}s no atual. ${ignored.length?'Sem arquivo definido: '+ignored.join(', ')+'. ':''}${boundary} Sem alterar a grade.`);
   }catch(e){if(generation===serial){stop();onStatus('Ensaio interrompido: '+e.message)}}
   finally{busy=false}
  };
  await pump();
  if(generation===serial&&session===expected)timer=setInterval(pump,1500);
  return {count:chosen.length,ignored:ignored.length,boundary};
 };
 const resumeHold=async()=>{
  if(!hold)throw Error('Nenhuma PAUSA programada aguardando PLAY.');
  const saved=hold,queue=entries();
  const marker=queue.findIndex(x=>x.entry.id===saved.entryId&&String(x.entry.trackId).toUpperCase()==='@PAUSA');
  if(marker<0)throw Error('A PAUSA foi alterada na fila. Atualize o ensaio.');
  let next=null;
  for(let i=marker+1;i<queue.length;i++){
   if(stopMarker(queue[i].entry))throw Error('Existe outra PAUSA ou leitura manual antes do próximo MP3. Escolha um novo ponto de início.');
   if(queue[i].track){next=queue[i];break}
  }
  if(!next)throw Error('Não existe MP3 depois da PAUSA nesta fila.');
  return start({selected:next.entry.id,device:saved.device,onStatus:saved.onStatus});
 };
 window.catarinaCurrentGradeRehearsal={entries,start,stop,resumeHold,hasHold:()=>!!hold};
})();
