'use strict';
// Clique direito em arquivos, acervo e grade. Não interfere no ar.
(()=>{
 const menu=document.createElement('div');menu.id='audioContextMenu';menu.className='audio-context-menu';menu.hidden=true;menu.setAttribute('role','menu');
 menu.innerHTML='<div id="audioContextTitle" class="audio-context-title">Áudio selecionado</div>'+
  '<button type="button" data-audio-action="queue" role="menuitem">＋ Adicionar à grade</button>'+
  '<button type="button" data-audio-action="cue" class="audio-context-cue" role="menuitem">◖ CUE · pré-escuta</button>'+
  '<button type="button" data-audio-action="chorus" role="menuitem">♫ Editar refrão · janela flutuante</button>'+
  '<button type="button" data-audio-action="edit" class="audio-context-edit" role="menuitem">✂ Início, fim, fades e carimbo</button>';
 document.body.append(menu);
 let selected=null;
 function hide(){menu.hidden=true;selected=null}
 function getTarget(node){
  const explorerFile=node.closest('#explorerItems .audio-file[data-file]');
  if(explorerFile){const path=explorerFile.dataset.file,file=explorer.items.find(f=>f.path===path);if(!file||file.directory)return null;const t=state?.tracks.find(t=>t.path===path);return {path,id:t?.id||'',kind:t?.kind||$('explorerKind').value,title:t?.title||file.name}}
  const libraryRow=node.closest('#libraryRows [data-drag-track]');
  if(libraryRow){const t=track(libraryRow.dataset.dragTrack);return t?{id:t.id,kind:t.kind,title:musicDisplayName(t)}:null}
  const queued=node.closest('#queue [data-entry]');
  if(queued){const entry=state?.queue.find(e=>e.id===queued.dataset.entry);if(!entry)return null;const id=entry.selectedTrackId||entry.trackId,t=track(id);return {entry,id:t?.id||'',kind:t?.kind||'',title:t?musicDisplayName(t):codedTitle(entryTrack(entry))}}
  const playing=node.closest('#queue [data-playing-entry]');
  if(playing){const t=engine.active?.track;return t&&!t.id.startsWith('@')?{id:t.id,kind:t.kind,title:musicDisplayName(t),playing:true}:null}
  const played=node.closest('#queue .played-item[data-history-track]');
  if(played){const t=track(played.dataset.historyTrack);return t?{id:t.id,kind:t.kind,title:musicDisplayName(t)}:null}
  return null;
 }
 document.addEventListener('contextmenu',event=>{
  if(event.target.closest('#audioContextMenu')){event.preventDefault();return}
  const item=getTarget(event.target);if(!item){hide();return}
  event.preventDefault();selected=item;$('audioContextTitle').textContent=item.title;
  menu.querySelector('[data-audio-action="edit"]').textContent=item.kind==='jingle'?'♫ Editor exclusivo de vinhetas':'✂ Início, fim, fades e carimbo';
  menu.querySelector('[data-audio-action="chorus"]').disabled=!!item.entry&&!item.id||item.kind!=='music';
  menu.querySelector('[data-audio-action="edit"]').disabled=!item.id&&!item.path;
  menu.querySelector('[data-audio-action="queue"]').disabled=!item.id&&!item.path;
  menu.querySelector('[data-audio-action="cue"]').disabled=!item.id&&!item.path&&!item.entry;
  menu.hidden=false;
  const x=Math.max(7,Math.min(event.clientX,window.innerWidth-menu.offsetWidth-7));
  const y=Math.max(7,Math.min(event.clientY,window.innerHeight-menu.offsetHeight-7));
  menu.style.left=x+'px';menu.style.top=y+'px';menu.querySelector('button:not([disabled])')?.focus({preventScroll:true});
 });
 async function resolve(item){
  if(item.id)return item.id;
  if(!item.path)throw new Error('Este item é um comando, não um arquivo editável.');
  const result=await api('files/add',{paths:[item.path],kind:item.kind,enqueue:false});
  await refresh();return result.trackIds[0];
 }
 menu.addEventListener('click',async event=>{
  const button=event.target.closest('[data-audio-action]');if(!button||button.disabled||!selected)return;
  const action=button.dataset.audioAction,item={...selected};hide();
  try{
   if(action==='cue'&&item.entry){await previewProgramEntry(item.entry);return}
   const id=await resolve(item);if(!id)throw new Error('Arquivo ainda não cadastrado.');
   if(action==='queue'){await insertQueueReferences([id]);toast('Áudio inserido na grade.');return}
   if(action==='cue'){await engine.playPreview(id);return}
   if(action==='edit'){
    const selectedTrack=track(id);
    if(selectedTrack?.kind==='jingle'&&typeof window.catarinaOpenJingleEditor==='function')window.catarinaOpenJingleEditor(id);
    else openEdit(id);
    return;
   }
   if(action==='chorus'){window.catarinaOpenChorusForTrack(id);return}
  }catch(error){toast(error.message,true)}
 });
 document.addEventListener('pointerdown',event=>{if(!menu.hidden&&!event.target.closest('#audioContextMenu'))hide()},true);
 document.addEventListener('keydown',event=>{if(event.key==='Escape')hide()});
 window.addEventListener('wheel',hide,{capture:true,passive:true});
 window.addEventListener('resize',hide);

 // O editor existente já salva pontos de início/fim, fades e carimbo.
 // A janela modal passa a ser arrastável sem afetar seu formulário.
 const dialog=$('editDialog'),bar=dialog?.querySelector('.dialog-head');if(!dialog||!bar)return;
 dialog.classList.add('audio-edit-floating');bar.title='Segure e arraste para posicionar o editor flutuante';
 bar.querySelector('h2').textContent='⠿ Editor flutuante de áudio';
 let moving=null;
 function clamp(n,min,max){return Math.max(min,Math.min(max,n))}
 bar.addEventListener('pointerdown',event=>{
  if(event.button!==0||event.target.closest('button,input'))return;
  const r=dialog.getBoundingClientRect();dialog.style.left=r.left+'px';dialog.style.top=r.top+'px';
  moving={id:event.pointerId,startX:event.clientX,startY:event.clientY,left:r.left,top:r.top};
  bar.setPointerCapture(event.pointerId);event.preventDefault();
 });
 bar.addEventListener('pointermove',event=>{
  if(moving?.id!==event.pointerId)return;
  dialog.style.left=clamp(moving.left+event.clientX-moving.startX,7,Math.max(7,innerWidth-dialog.offsetWidth-7))+'px';
  dialog.style.top=clamp(moving.top+event.clientY-moving.startY,7,Math.max(7,innerHeight-70))+'px';
 });
 bar.addEventListener('pointerup',()=>moving=null);bar.addEventListener('pointercancel',()=>moving=null);
})();
