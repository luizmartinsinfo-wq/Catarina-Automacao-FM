'use strict';
const AUDIO_DND={queue:'application/x-catarina-queue',track:'application/x-catarina-track',files:'application/x-catarina-files',command:'application/x-catarina-command',folder:'application/x-catarina-folder',templateItem:'application/x-catarina-template-item'};
let audioDropBusy=false;
document.addEventListener('dragend',()=>{
 window.catarinaAudioFilesDragging=false;
 if(!window.catarinaQueueDragging)return;
 window.catarinaQueueDragging=false;
 if(window.catarinaQueueNeedsRender&&!audioDropBusy)renderQueue();
},true);
function clearAudioDrop(){document.querySelectorAll('.audio-drop-target,.audio-drop-empty,.drop-before,.drop-after').forEach(el=>el.classList.remove('audio-drop-target','audio-drop-empty','drop-before','drop-after'))}
function supportedAudioDrag(dt){
 const types=Array.from(dt?.types||[]);
 return Object.entries(AUDIO_DND).some(([name,type])=>name!=='templateItem'&&types.includes(type))||
        (types.includes('text/plain')&&!!window.catarinaAudioFilesDragging);
}
// One geometric rule for BOTH hover and drop. A heading, gap, icon or block
// control must resolve to the same insertion boundary as the visible line.
// Never interpret an invalid drop as "append at the end".
function editableFutureDrop(index){
 const block=txtPlanWindow?.blocks?.[index];
 return block&&['GRADE','MAPA'].includes(block.source)&&!block.disabled&&!block.removed&&!block.conflict&&Date.parse(block.at)>Date.now();
}
// Choose the exact live row or future GRADE/MAPA block beneath the cursor.
// The 24-hour window is an editable grade too, not an invalid drop zone.
function queueDropPosition(e){
 const list=$('queue'),rect=list?.getBoundingClientRect(),x=e.clientX,y=e.clientY;
 if(!rect||!Number.isFinite(x)||!Number.isFinite(y)||x<rect.left||x>rect.right||y<rect.top||y>rect.bottom)return null;
 const target=e.target;
 const plannedRow=target?.closest?.('.planned-code-row[data-plan-row][data-plan-position]');
 if(plannedRow&&list.contains(plannedRow)){
  const index=Number(plannedRow.dataset.planRow);
  if(!editableFutureDrop(index))return null;
  const r=plannedRow.getBoundingClientRect();
  return {planIndex:index,insertAt:Number(plannedRow.dataset.planPosition)+(y>=r.top+r.height/2?1:0),row:plannedRow,side:y>=r.top+r.height/2?'after':'before'};
 }
 const plannedBlock=target?.closest?.('.planned-block[data-plan-key]');
 if(plannedBlock&&list.contains(plannedBlock)){
  const trigger=plannedBlock.querySelector('[data-plan-edit]');
  const index=Number(trigger?.dataset.planEdit);
  if(!trigger||!editableFutureDrop(index))return null;
  return {planIndex:index,insertAt:0,row:plannedBlock,side:'before'};
 }
 const future=list.querySelector('.planned-heading');
 if(future&&y>=future.getBoundingClientRect().top)return null;
 const start=list.querySelector('#programAnchor');
 if(start&&y<start.getBoundingClientRect().top)return null;
 const rows=[...list.querySelectorAll('.queue-item[data-entry]')];
 if(!rows.length)return {beforeId:'',row:null,side:'empty'};
 for(const row of rows){
  const r=row.getBoundingClientRect();
  if(y<r.top+r.height/2)return {beforeId:row.dataset.entry,row,side:'before'};
 }
 return {beforeId:'',row:rows.at(-1),side:'after'};
}
function markAudioDrop(position){
 if(!position)return;
 if(position.row)position.row.classList.add(position.side==='after'?'drop-after':'drop-before');
 else $('queue').classList.add('audio-drop-empty');
}
function focusAudioDrop(entryId){
 if(!entryId||!state.queue.some(item=>item.id===entryId))return;
 browsePlayed=true;selectQueueEntry(entryId);
}
document.addEventListener('dragstart',e=>{
 const command=e.target.closest('[data-drag-command]');if(command){
  // A prompt's Editar button is an action, not a draggable grip.
  if(e.target.closest('button')&&e.target.closest('button')!==command){e.preventDefault();return}
  e.dataTransfer.setData(AUDIO_DND.command,JSON.stringify({trackId:command.dataset.dragCommand}));
  e.dataTransfer.setData('text/plain',command.dataset.dragCommand);
  e.dataTransfer.effectAllowed='copy';return;
 }
 const folder=e.target.closest('.directory[data-file],[data-drag-folder]');if(folder){const path=folder.dataset.file||folder.dataset.dragFolder;e.dataTransfer.setData(AUDIO_DND.folder,JSON.stringify(folderDragInfo(path)));e.dataTransfer.effectAllowed='copy';return}
 if(e.target.closest('.audio-file[data-file]'))return;
 if(e.target.closest('button,input,select,textarea,a')){if(e.target.closest('.queue-item,[data-drag-track]'))e.preventDefault();return}
 const row=e.target.closest('.queue-item[data-entry]'),item=e.target.closest('[data-drag-track]');
 if(row){e.dataTransfer.setData(AUDIO_DND.queue,JSON.stringify({entryId:row.dataset.entry,trackId:row.dataset.track}));e.dataTransfer.effectAllowed='copyMove'}
 else if(item){e.dataTransfer.setData(AUDIO_DND.track,JSON.stringify({trackId:item.dataset.dragTrack}));e.dataTransfer.effectAllowed='copy'}
});
document.addEventListener('dragstart',e=>{
 // Only freeze the queue for a valid Catarina drag. A drag started on an
 // Editar/Excluir button is cancelled above and may never fire dragend.
 if(e.defaultPrevented)return;
 const types=Array.from(e.dataTransfer?.types||[]);
 if(types.some(type=>Object.values(AUDIO_DND).includes(type)))window.catarinaQueueDragging=true;
});
document.addEventListener('dragover',e=>{
 if(!supportedAudioDrag(e.dataTransfer))return;const cart=e.target.closest('.cart[data-cart]'),queue=e.target.closest('.queue-panel');
 clearAudioDrop();if(!cart&&!queue)return;
 e.preventDefault();if(cart){cart.classList.add('audio-drop-target');e.dataTransfer.dropEffect='copy';return}
 const position=queueDropPosition(e);
 e.dataTransfer.dropEffect=position?(position.planIndex!==undefined?'copy':Array.from(e.dataTransfer.types).includes(AUDIO_DND.queue)?'move':'copy'):'none';
 markAudioDrop(position);
});
document.addEventListener('dragleave',e=>{const cart=e.target.closest('.cart[data-cart]');if(cart&&!cart.contains(e.relatedTarget))cart.classList.remove('audio-drop-target')});
document.addEventListener('dragend',clearAudioDrop);
async function tracksFromDrop(dt,cart){
 const folder=dt.getData(AUDIO_DND.folder);if(folder){if(cart)throw new Error('Arraste 1 arquivo de áudio para o botão; pastas são usadas na programação ou no roteiro.');const data=JSON.parse(folder);if(typeof data.path!=='string'&&typeof data.ref!=='string')throw new Error('Pasta inválida.');return {folder:data}}
 for(const type of [AUDIO_DND.queue,AUDIO_DND.track,AUDIO_DND.command]){const raw=dt.getData(type);if(!raw)continue;const payload=JSON.parse(raw);if(cart&&programReference(payload.trackId))throw new Error('Comandos são usados somente na programação.');if(typeof payload.trackId!=='string'||(!track(payload.trackId)&&!((type===AUDIO_DND.queue||type===AUDIO_DND.command)&&programReference(payload.trackId))))throw new Error('Áudio não encontrado no acervo.');return {ids:[payload.trackId],entryId:type===AUDIO_DND.queue?payload.entryId:null}}
 const plain=dt.getData('text/plain')||'';
 const rawPaths=dt.getData(AUDIO_DND.files)||(plain.startsWith('CATARINA_AUDIO_FILES:')?plain.slice(21):'');
 if(!rawPaths)throw new Error('O arraste não trouxe um áudio válido. Selecione o arquivo na biblioteca e arraste novamente.');
 const paths=JSON.parse(rawPaths);if(!Array.isArray(paths)||!paths.length||!paths.every(p=>typeof p==='string'))throw new Error('Seleção inválida.');if(cart&&paths.length!==1)throw new Error('Arraste apenas 1 áudio para cada botão.');
 const result=await api('files/add',{paths,kind:$('explorerKind').value,enqueue:false});return {ids:result.trackIds};
}
async function insertFutureDrop(position,result){
 const original=txtPlanWindow?.blocks?.[position.planIndex];
 if(!editableFutureDrop(position.planIndex)||!original)throw new Error('O bloco escolhido não está disponível para edição.');
 const refs=result.folder?result.folder.ref?[result.folder.ref]:[]:result.ids||[];
 if(!refs.length)throw new Error('Para arrastar uma pasta para um horário futuro, cadastre primeiro essa pasta no acervo da Automação.');
 let codes=refs.map(futureTXTCode);
 if(codes.some(code=>!code)){await refresh();codes=refs.map(futureTXTCode)}
 if(codes.some(code=>!code||!/^[\p{L}\p{N}_.-]{1,64}$/u.test(code))) throw new Error('O áudio precisa ter um código válido no cadastro para ser inserido neste bloco.');
 const block=(txtPlanWindow?.blocks||[]).find(item=>item.source===original.source&&item.at===original.at);
 if(!block||!['GRADE','MAPA'].includes(block.source)||block.disabled||block.removed||block.conflict||Date.parse(block.at)<=Date.now())throw new Error('Este bloco mudou durante o arraste. Atualize a grade.');
 const kinds=refs.map(ref=>track(ref)?.kind);
 if(block.source==='MAPA'&&kinds.some(kind=>kind==='music'))throw new Error('Músicas não podem entrar em um bloco comercial do Catarina Mapa.');
 if(block.source==='GRADE'&&kinds.some(kind=>kind==='commercial'))throw new Error('Comerciais devem entrar nos blocos do Catarina Mapa.');
 const at=Math.max(0,Math.min(block.codes.length,position.insertAt));
 const updated=[...block.codes],choices=[...(block.chosenTrackIds||[])];
 updated.splice(at,0,...codes);choices.splice(at,0,...codes.map(()=>''));
 await api('plan-block/live-edit',{source:block.source,at:block.at,revision:block.revision,liveRevision:block.liveRevision,codes:updated,chosenTrackIds:choices,hardStart:!!block.hardStart});
 await refreshPlanWindow();
 renderQueue();
 toast(refs.length+' áudio(s) incluído(s) e salvo(s) na grade da Automação. TXT original preservado.');
}
document.addEventListener('drop',async e=>{
 if(!supportedAudioDrag(e.dataTransfer))return;const cart=e.target.closest('.cart[data-cart]'),queue=e.target.closest('.queue-panel');if(!cart&&!queue)return;
 e.preventDefault();e.stopPropagation();const position=queue?queueDropPosition(e):null,anchor=position?.beforeId||'';
 clearAudioDrop();window.lastAudioDropAt=Date.now();
 if(queue&&!position){toast('Solte o áudio entre os itens da lista da programação, na linha indicada.',true);return}
 if(audioDropBusy){toast('Aguarde a conclusão do arraste anterior.',true);return}audioDropBusy=true;
 try{
  const result=await tracksFromDrop(e.dataTransfer,!!cart);
  if(queue&&position?.planIndex!==undefined){await insertFutureDrop(position,result)}
  else if(result.folder){const chosen=await change('files/random',{...result.folder,beforeId:anchor});focusAudioDrop(chosen.entry?.id);toast('1 áudio sorteado da pasta: '+chosen.track.title)}
  else if(!cart&&!result.entryId&&result.ids?.[0]?.startsWith('@PASTA:')){const chosen=await change('files/random',{ref:result.ids[0],beforeId:anchor});focusAudioDrop(chosen.entry?.id);toast('1 áudio sorteado da pasta: '+chosen.track.title)}
  else if(cart){const index=Number(cart.dataset.cart);await cartChange(index,{trackId:result.ids[0]});toast('Áudio atribuído ao botão '+(cartLocalIndex(index)+1)+'.')}
  else if(result.entryId){await change('queue',{action:'reorder',entryId:result.entryId,beforeId:anchor});focusAudioDrop(result.entryId);toast('Ordem da programação atualizada na posição indicada.')}
  else{const inserted=await change('queue',{action:'add',trackIds:result.ids,beforeId:anchor});focusAudioDrop(inserted.entries?.at(-1)?.id);toast(result.ids.length+' áudio(s) inserido(s) na posição indicada.')}
 }catch(error){toast(error.message,true);try{await refresh()}catch{}}
 finally{audioDropBusy=false;window.lastAudioDropAt=Date.now();if(window.catarinaQueueNeedsRender&&!window.catarinaQueueDragging)renderQueue()}
});
