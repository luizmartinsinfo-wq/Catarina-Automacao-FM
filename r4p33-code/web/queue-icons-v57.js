'use strict';
// Match every GRADE/MAPA row to the operator's folder icon configuration.
// The audio's source directory, not its category label or name, is authoritative.
(() => {
 const basic={music:'music',voice:'microphone',tts:'microphone',jingle:'radio',commercial:'commercial',news:'news',bed:'bed',reading:'microphone',pause:'pause',missing:'warning'};
 const emojis={folder:'📁',music:'🎵',microphone:'🎙️',radio:'📻',commercial:'📣',news:'📰',bed:'🎹',pause:'⏸️',warning:'⚠️'};
 function details(audio,kind='') {
  const iconAPI=window.catarinaFolderIcons;
  const type=audio?.kind||kind||'music';
  const file=String(audio?.path||'');
  const slash=Math.max(file.lastIndexOf('/'),file.lastIndexOf('\\'));
  const parent=slash>0?file.slice(0,slash):'';
  const fallback=basic[type]||'folder';
  const key=parent&&iconAPI?.chosen?iconAPI.chosen(parent,type):fallback;
  const choice=iconAPI?.choices?.find(item=>item[0]===key);
  return {key,emoji:choice?.[1]||emojis[key]||emojis[fallback]||'📁',description:choice?.[2]||type};
 }
 function decorateRow(row,audio,kind='') {
  const marker=row.querySelector(':scope > .kind-dot, :scope > .played-mark, :scope > .current-indicator');
  if(!marker)return;
  const picked=details(audio,kind);
  let symbol=row.querySelector(':scope > .catarina-queue-icon');
  if(!symbol){symbol=document.createElement('span');symbol.className='catarina-queue-icon';symbol.setAttribute('aria-hidden','true');marker.after(symbol)}
  if(symbol.dataset.icon!==picked.key){symbol.textContent=picked.emoji;symbol.dataset.icon=picked.key}
  symbol.title='Ícone da pasta: '+picked.description;
 }
 function decorate() {
  const box=document.getElementById('queue');if(!box||!state)return;
  const waiting=new Map((state.queue||[]).map(e=>[e.id,e]));
  for(const row of box.querySelectorAll('.queue-item[data-entry]')){
   const entry=waiting.get(row.dataset.entry);if(entry)decorateRow(row,entryTrack(entry));
  }
  const current=box.querySelector('.current-program-item[data-playing-entry]');
  if(current&&engine.active?.track)decorateRow(current,engine.active.track);
  for(const [index,row] of [...box.querySelectorAll('.played-item')].entries()){
   const record=state.played?.[index];if(record)decorateRow(row,track(record.trackId)||record,record.kind);
  }
  for(const row of box.querySelectorAll('.planned-code-row[data-plan-row]')){
   const block=txtPlanWindow?.blocks?.[Number(row.dataset.planRow)];
   const index=Number(row.dataset.planPosition),reference=block?.trackIds?.[index];
   if(reference===undefined)continue;
   const selectedTrackId=block.chosenTrackIds?.[index];
   const audio=entryTrack({trackId:reference,selectedTrackId});
   decorateRow(row,audio,block.source==='MAPA'?'commercial':'music');
  }
 }
 const oldRender=renderProgramQueue;
 renderProgramQueue=function(...args){const value=oldRender.apply(this,args);decorate();return value};
 window.catarinaQueueIconForTrack=details;
 window.catarinaQueueIconRefresh=decorate;
 decorate();
})();
