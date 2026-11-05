'use strict';
// Keep seldom-used controls available without sacrificing the playout list.
(function installCompactQueue(){
 const header=document.querySelector('.queue-panel .queue-head-actions');
 if(!header)return;
 const details=document.createElement('details');details.className='queue-tools';
 const summary=document.createElement('summary');summary.textContent='⚙';
 summary.title='Ferramentas da grade';
 summary.setAttribute('aria-label','Abrir ferramentas da grade');
 const menu=document.createElement('div');menu.className='queue-tools-menu';
 details.append(summary,menu);header.append(details);
 const move=(id)=>{const element=$(id);if(element)menu.append(element)};
 const windowControls=document.querySelector('.txt-window-controls');
 const label=windowControls?.querySelector('label');if(label)menu.append(label);
 for(const id of ['studioPlanRefresh','studioPlanJump','saveQueueTemplate','openSavedPrograms','clearQueue'])move(id);
 const exportLink=document.querySelector('.queue-footer a[download]');if(exportLink)menu.append(exportLink);
 const addAudio=document.querySelector('.queue-footer [data-view="library"]');if(addAudio)menu.append(addAudio);
 const hint=$('txtRefreshCountdown');if(hint)menu.append(hint);
 document.addEventListener('pointerdown',event=>{if(!details.contains(event.target))details.open=false});
 document.addEventListener('keydown',event=>{if(event.key==='Escape')details.open=false});
})();

function queueEstimatedClock(row){
 if(!row)return 'Sem estimativa';
 if(engine.mode==='held'||state.pauseHold||row.blocked)return 'Após PAUSA / leitura';
 if(row.manual)return 'Após avanço manual';
 if(engine.mode!=='playing'||!engine.automatic)return 'Após PLAY · +'+timerText(row.seconds);
 const clock=new Date(Date.now()+Math.max(0,row.seconds)*1000).toLocaleTimeString('pt-BR',{hour:'2-digit',minute:'2-digit',second:'2-digit'});
 return (row.missing?'≥ ':'≈ ')+clock;
}
function queueBlockTotal(items){
 let total=0,missing=0,manual=false;
 for(const entry of items){
  const t=entryTrack(entry);
  if(entry.trackId==='@PAUSA'||t?.kind==='reading'){manual=true;continue}
  if(programLoop(t)){manual=true;continue}
  const seconds=trackDuration(t);if(seconds>0)total+=seconds;else missing++;
 }
 return {total,missing,manual,label:(missing?'≥ ':'')+timerText(total)+(manual?' + leitura/pausa':'')+(missing?' · duração pendente':'')};
}
let lastFutureEstimateRefresh=0;
let lastFutureEstimateSignature='';
function decorateQueueTimes(includePlanned=true){
 if(!state||!engine||!$('queue'))return;
 const timeline=queueTimeline(engine,state);
 const rows=[...$('queue').querySelectorAll('.queue-item[data-entry]')];
 const headings=[...$('queue').querySelectorAll('.queue-block-heading')];
 const groups=[];let lastKey='';
 for(let i=0;i<state.queue.length;i++){
  const entry=state.queue[i],key=queueGroupKey(entry);
  if(key!==lastKey){groups.push({items:[],start:i});lastKey=key}
  groups.at(-1).items.push(entry);
  const label=rows[i]?.querySelector('.queue-eta');
  if(label)label.textContent='Execução prevista: '+queueEstimatedClock(timeline.rows[i]);
 }
 groups.forEach((group,index)=>{
  const heading=headings[index];if(!heading)return;
  const total=queueBlockTotal(group.items);
  const start=timeline.rows[group.start];
  let badge=heading.querySelector('.queue-block-estimate');
  if(!badge){badge=document.createElement('span');badge.className='queue-block-estimate';heading.append(badge)}
  badge.textContent='Duração: '+total.label+'  |  Previsão: '+queueEstimatedClock(start);
 });
 const current=engine.active?.entry,active=engine.active;
 const currentInfo=$('queue').querySelector('.current-program-item .queue-info');
 if(current&&currentInfo&&active?.track){
  const continuation=state.queue.filter(q=>q.blockId&&q.blockId===current.blockId);
  const rest=queueBlockTotal(continuation),playingLeft=playbackRemaining(active);
  let note=currentInfo.querySelector('.queue-current-estimate');
  if(!note){note=document.createElement('small');note.className='queue-current-estimate';currentInfo.append(note)}
  note.textContent='Bloco em execução · restante '+(Number.isFinite(playingLeft)?timerText(playingLeft+rest.total):'indeterminado')+(rest.manual||rest.missing?' + tempo variável':'');
 }
 if(!includePlanned)return;
 // 48 horas podem conter milhares de linhas. Se a secao futura foi
 // reaproveitada e o TXT nao mudou, seus horarios ja estao decorados:
 // nao recalcular e reescrever cada linha a toda atualizacao da fila ao vivo.
 const estimateSignature=typeof lastPlanWindowPaint==='string'?lastPlanWindowPaint:'';
 const nowForEstimate=Date.now();
 if(window.catarinaFutureDOMReused&&estimateSignature===lastFutureEstimateSignature&&nowForEstimate-lastFutureEstimateRefresh<60000)return;
 lastFutureEstimateSignature=estimateSignature;
 lastFutureEstimateRefresh=nowForEstimate;
 const planned=[...$('queue').querySelectorAll('.planned-block')];
 const forecast=window.catarinaGradeForecast;
 const timelineLast=timeline.rows.at(-1);
 const lastDuration=timelineLast?trackDuration(timelineLast.track):0;
 const projectedEnd=timelineLast&&!timelineLast.blocked&&!timelineLast.manual?
  Date.now()+(timelineLast.seconds+lastDuration)*1000:NaN;
 const blocks=txtPlanWindow?.blocks||[];
 const blockIndex=new Map(blocks.map((b,i)=>[b.source+'|'+b.at,i]));
 const estimates=forecast?.calculate(blocks,
  (picked,ref)=>entryTrack({trackId:ref,selectedTrackId:picked}),
  trackDuration,Date.now(),projectedEnd)||[];
 for(let i=0;i<planned.length;i++){
  const block=planned[i];
  const key=block.dataset.planKey;
  const index=blockIndex.get(key);
  const b=blocks[index],calc=estimates[index];if(!b||!calc)continue;
  if(Number.isFinite(calc.startMs))block.dataset.playlistTime=String(calc.startMs);
  else delete block.dataset.playlistTime;
  const head=block.querySelector('.planned-block-head .queue-info');if(!head)continue;
  const entries=b.trackIds.map((id,k)=>({trackId:id,selectedTrackId:b.chosenTrackIds?.[k]}));
  const total=queueBlockTotal(entries);
  let badge=head.querySelector('.planned-total');if(!badge){badge=document.createElement('span');badge.className='planned-total';head.append(badge)}
  const approximate=calc.provisional||calc.dependent;
  const clock=forecast.clock(calc.startMs);
  const projectedSeconds=Math.max(0,(calc.endMs-calc.startMs)/1000);
  badge.textContent=calc.disabled?'DESATIVADO · não será executado':
   'Início previsto: '+(approximate?'≈ ':'')+clock+
   ' · Duração: '+timerText(projectedSeconds)+(calc.manual?' + pausa/locução':'')+
   (approximate?' · estimativa provisória':'');
  badge.title='Agendado para '+new Date(b.at).toLocaleTimeString('pt-BR',{hour:'2-digit',minute:'2-digit'})+
   ' · Duração medida: '+total.label;
  for(const [k,row] of [...block.querySelectorAll('.planned-code-row')].entries()){
   let time=row.querySelector('.planned-item-time');if(!time){time=document.createElement('span');time.className='planned-item-time';row.querySelector('.queue-info')?.append(time)}
   const item=calc.rows[k];if(!item)continue;
   // A busca da playlist usa o horario calculado de CADA audio, e nao apenas
   // o horario inicial do bloco (que pode ter muitas musicas).
   if(!item.discarded&&!item.disabled&&!calc.disabled&&Number.isFinite(item.startMs))row.dataset.playlistTime=String(item.startMs);
   else delete row.dataset.playlistTime;
   time.textContent=item.disabled?'DESATIVADO':item.discarded?'FORA DA EXECUÇÃO':
    'Previsto: '+(item.provisional||item.dependent?'≈ ':'')+forecast.clock(item.startMs)+
    (item.dependent?' · após comando manual':item.provisional?' · provisório':'');
   time.title=item.provisional?'Previsão aproximada: aguardando a duração real do arquivo.':'Previsão baseada na sequência carregada.';
  }
 }
}
const originalRenderProgramQueue=renderProgramQueue;
let queueFinalDecoratorActive=false,queueDeferredRestore=null;
function queueStableScrollTarget(currentScroll,visibleOffset,anchorOffset){
 // Se o navegador zerar o scrollTop ao substituir o HTML, usar o valor
 // anterior aqui aplicaria a rolagem duas vezes e daria "pulinhos" na grade.
 return Math.max(0,currentScroll+visibleOffset-anchorOffset);
}
renderProgramQueue=function(){
 // R4P31 faz uma unica restauracao depois de TODOS os decoradores da grade.
 // Esta restauracao intermediaria antecedia a reorganizacao lateral e
 // deslocava blocos futuros que estavam muito longe do audio no ar.
 const box=$('queue'),keepPosition=!!box&&!window.catarinaFinalQueueScrollController&&(queueCenterDelay()<0||browsePlayed||queueOperatorInspecting());
 const previousTop=box?.scrollTop||0,viewport=box?.getBoundingClientRect();
 // Select an actual visible row, including future TXT blocks, so changes to
 // duration badges/height during the redraw cannot push the view up or down.
 const rows=keepPosition?[...box.querySelectorAll('.queue-item[data-entry],.current-program-item[data-playing-entry],.planned-code-row,.played-item,.planned-heading,.planned-block-head')]:[];
 const keyFor=(node)=>{
  if(node.dataset.entry)return 'entry:'+node.dataset.entry;
  if(node.dataset.playingEntry)return 'playing:'+node.dataset.playingEntry;
  // The numeric block index changes every time a future hour becomes due.
  // The schedule timestamp remains stable as other rows enter or leave.
  if(node.classList.contains('planned-code-row'))return 'planned:'+node.closest('.planned-block')?.dataset.planKey+':'+node.dataset.planPosition;
  if(node.classList.contains('planned-block-head'))return 'future:'+node.parentElement?.dataset.planKey;
  if(node.classList.contains('played-item'))return 'played:'+node.dataset.playedKey;
  return node.className;
 };
 let anchor=null;
 for(const node of rows){
  const rect=node.getBoundingClientRect(),key=keyFor(node);
  if(!anchor&&rect.bottom>viewport.top+2&&rect.top<viewport.bottom-2)anchor={key,offset:rect.top-viewport.top};
 }
 // One scroll owner per redraw: the original renderer must not restore the
 // old position and then have this decoration pass restore it a second time.
 queueScrollRestoring=true;
 try{
  originalRenderProgramQueue();for(const el of $('queue').querySelectorAll('.queue-item[data-entry]')){
   const info=el.querySelector('.queue-info');if(info){const note=document.createElement('small');note.className='queue-eta';info.append(note)}
  }decorateQueueTimes();
  if(keepPosition){
   const restore=()=>{
    const candidates=[...box.querySelectorAll('.queue-item[data-entry],.current-program-item[data-playing-entry],.planned-code-row,.played-item,.planned-heading,.planned-block-head')];
    const updated=anchor&&candidates.find(node=>keyFor(node)===anchor.key);
    const desired=updated?queueStableScrollTarget(box.scrollTop,updated.getBoundingClientRect().top-box.getBoundingClientRect().top,anchor.offset):previousTop;
    if(Math.abs(box.scrollTop-desired)>1)box.scrollTop=desired;
   };
   // The permission buttons are appended by the final decorator after this
   // pass. Wait until those buttons have their final height before restoring.
   if(queueFinalDecoratorActive)queueDeferredRestore=restore;else restore();
  }
 }finally{queueScrollRestoring=false}
};
let queueETALast=0;
const originalUpdateTopTimers=updateTopTimers;
updateTopTimers=function(e){originalUpdateTopTimers(e);if(state&&Date.now()-queueETALast>=1000){queueETALast=Date.now();decorateQueueTimes(false)}};
