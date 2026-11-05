'use strict';
let selectedQueueID='',selectedPlanAnchor=null,queueSelectionEpoch=0,manualInsertionChain=Promise.resolve();
// WASAPI prepares the first item internally. For the operator it remains
// the first ordinary editable row of the same grade, not a separate deck.
function visibleQueueEntries(){
 const reserved=engine.nativeOfficial?window.catarinaNativeOfficialPending?.entry:null;
 // A detached Qt/WASAPI prefetch can be observed before the next state poll.
 // Never display the reserved item twice while that poll is catching up.
 return reserved?[reserved,...(state.queue||[]).filter(item=>item.id!==reserved.id)]:state.queue||[];
}
function selectionSnapshot(){return {id:selectedQueueID,plan:selectedPlanAnchor?{...selectedPlanAnchor}:null,epoch:queueSelectionEpoch,playing:!!selectedQueueID&&engine.active?.entry?.id===selectedQueueID}}
function selectedEntry(){if(!selectedQueueID)return null;return visibleQueueEntries().find(q=>q.id===selectedQueueID)||(engine.active?.entry?.id===selectedQueueID&&!playbackDone(engine.active)?engine.active.entry:null)}
function selectedPlanInfo(){
 if(!selectedPlanAnchor)return null;
 const index=(txtPlanWindow?.blocks||[]).findIndex(b=>b.source===selectedPlanAnchor.source&&b.at===selectedPlanAnchor.at);
 if(index<0)return null;
 const block=txtPlanWindow.blocks[index],position=selectedPlanAnchor.position;
 return position>=0&&position<block.codes.length?{block,index,position}:null;
}
function normalizeQueueSelection(){if(selectedQueueID&&!selectedEntry()){selectedQueueID='';queueSelectionEpoch++}if(selectedPlanAnchor&&!selectedPlanInfo()){selectedPlanAnchor=null;queueSelectionEpoch++}}
function queueSelectionClass(id){return selectedQueueID===id?' queue-selected':''}
function queueSelectButton(id){return ''} // A linha inteira é selecionável; não exibir bolinhas extras.
// Selecting a line must never reconstruct the entire scrolling grade. The
// old renderQueue() call detached every row and could visibly jump while a
// track was playing or while the operator was selecting an insertion point.
function paintQueueSelection(){
 const box=$('queue');if(!box)return;
 for(const row of box.querySelectorAll('[data-entry],[data-playing-entry]')){
  const id=row.dataset.entry||row.dataset.playingEntry;
  row.classList.toggle('queue-selected',!!selectedQueueID&&id===selectedQueueID);
 }
 for(const button of box.querySelectorAll('[data-select-entry]')){
  const selected=button.dataset.selectEntry===selectedQueueID;
  button.setAttribute('aria-pressed',String(selected));
  button.textContent=selected?'●':'○';
 }
 const planned=selectedPlanInfo();
 for(const row of box.querySelectorAll('.planned-code-row[data-plan-row]')){
  const selected=!!planned&&Number(row.dataset.planRow)===planned.index&&Number(row.dataset.planPosition)===planned.position;
  row.classList.toggle('queue-selected',selected);
  // The future TXT rows use their own selection class. Update it here on
  // click, not only on the next complete queue render (which could jump the
  // scroll position). Keep the selection dot synchronized as well.
  row.classList.toggle('queue-plan-selected',selected);
  const choose=row.querySelector('[data-select-plan]');
  if(choose){choose.setAttribute('aria-pressed',String(selected));choose.textContent=selected?'●':'○'}
 }
 updateQueueSelectionStatus();
}
function updateQueueSelectionStatus(){
 const en=selectedEntry(),plan=selectedPlanInfo(),playing=en&&engine.active?.entry?.id===en.id,t=playing?engine.active.track:entryTrack(en);
 if(plan){const when=new Date(plan.block.at),code=plan.block.codes[plan.position];$('queueInsertionLabel').textContent=`TXT ${plan.block.source} · ${when.toLocaleDateString('pt-BR')} ${when.toLocaleTimeString('pt-BR',{hour:'2-digit',minute:'2-digit'})} · INSERIR APÓS: ${code}`;$('queueInsertionLabel').title='Inserção temporária apenas nesta execução. O TXT original permanece inalterado.'}
 else{$('queueInsertionLabel').textContent=en?'INSERIR APÓS: '+codedTitle(t):'Novos itens: no fim da programação';$('queueInsertionLabel').title=en?codedTitle(t):'Clique em um item pendente ou no áudio atual para escolher o ponto de inserção.'}
 $('clearQueueSelection').hidden=!en&&!plan;
}
function selectQueueEntry(id,manual=true){
 if(id&&!visibleQueueEntries().some(q=>q.id===id)&&!(engine.active?.entry?.id===id&&!playbackDone(engine.active)))return;selectedQueueID=id;selectedPlanAnchor=null;if(manual)queueSelectionEpoch++;browsePlayed=true;queueLastUserBrowse=Date.now();paintQueueSelection();
}
function selectPlannedAudio(index,position,manual=true){
 const block=txtPlanWindow?.blocks?.[index];if(!block||position<0||position>=block.codes.length)return;
 selectedQueueID='';selectedPlanAnchor={source:block.source,at:block.at,revision:block.revision,liveRevision:block.liveRevision,position,code:block.codes[position]};
 if(manual)queueSelectionEpoch++;browsePlayed=true;queueLastUserBrowse=Date.now();paintQueueSelection();
}
function selectionAnchor(snapshot){
 const live=snapshot.epoch===queueSelectionEpoch,chosen=live?selectionSnapshot():snapshot;if(!chosen.id)return {};
 if(chosen.playing)return {afterPlaybackId:chosen.id};return {afterId:chosen.id};
}
function futureTXTCode(ref){
 const value=String(ref||'');
 if(value.startsWith('@PASTA:'))return state.audioFolders?.find(f=>f.id===value.slice(7))?.code||'';
 if(value.startsWith('@TTS:'))return state.speechCommands?.find(c=>c.id===value.slice(5))?.code||'';
 if(value.startsWith('@SMART:'))return state.smartScripts?.find(c=>c.id===value.slice(7))?.code||'';
 if(value.startsWith('@LEITURA:'))return value.slice(9);
 if(value.startsWith('@'))return value.slice(1);
 return state.tracks.find(t=>t.id===value)?.code||'';
}
async function insertIntoFutureTXT(snapshot,ids){
 const info=selectedPlanInfo(),anchor=snapshot.plan;
 if(!anchor||!info||anchor.source!==info.block.source||anchor.at!==info.block.at||anchor.position!==info.position||anchor.code!==info.block.codes[info.position]||anchor.liveRevision!==info.block.liveRevision)throw Error('O bloco futuro mudou. Selecione novamente o ponto de inserção.');
 const block=info.block;if(block.disabled||block.removed)throw Error('Reative este bloco antes de inserir áudios nele.');
 if(block.conflict)throw Error('Resolva primeiro o conflito com o Catarina Grade/Mapa neste bloco.');
 if(block.revision!==anchor.revision)throw Error('O arquivo TXT foi atualizado. Recarregue a grade e selecione o áudio novamente.');
 let codes=ids.map(futureTXTCode);
 if(codes.some(code=>!code)){await refresh();codes=ids.map(futureTXTCode)}
 if(codes.some(code=>!code||!/^[\p{L}\p{N}_.-]{1,64}$/u.test(code)))throw Error('Um áudio não possui código cadastrado para o TXT. Cadastre um código no acervo.');
 const updated=[...block.codes];updated.splice(info.position+1,0,...codes);
 const choices=[...(block.chosenTrackIds||[])];
 choices.splice(info.position+1,0,...codes.map(()=>'')); 
 const result=await api('plan-block/live-edit',{source:block.source,at:block.at,revision:block.revision,liveRevision:block.liveRevision,codes:updated,chosenTrackIds:choices,hardStart:!!block.hardStart});
 await refreshPlanWindow();
 const newer=(txtPlanWindow?.blocks||[]).find(b=>b.source===block.source&&b.at===block.at);
 selectedPlanAnchor=newer?{source:block.source,at:block.at,revision:newer.revision,liveRevision:newer.liveRevision,position:info.position+codes.length,code:codes.at(-1)}:null;
 renderQueue();toast('Áudio inserido e salvo na Automação. TXT original preservado.');
 return {...result,planned:true};
}
function manualQueueInsert(endpoint,body,prepare=null){
 const selection=selectionSnapshot();
 const work=async()=>{
  if(selection.plan&&(endpoint!=='queue'||body.action!=='add'))throw Error('Para incluir um roteiro inteiro nesse horário futuro, abra o editor do bloco TXT.');
  const prepared=prepare?await prepare():{};
  if(selection.plan)return insertIntoFutureTXT(selection,[...(prepared.trackIds||body.trackIds||[])]);
  const anchor=selectionAnchor(selection);let result;
  try{result=await change(endpoint,{...body,...prepared,...anchor})}
  catch(e){if(e.status===409&&selection.epoch===queueSelectionEpoch){selectQueueEntry('');}throw e}
  const entries=result.entries||[result.entry].filter(Boolean);if(entries.length&&selection.epoch===queueSelectionEpoch){selectedQueueID=entries.at(-1).id;paintQueueSelection()}
  return result;
 };const result=manualInsertionChain.then(work);manualInsertionChain=result.catch(()=>{});return result;
}
function insertQueueReferences(ids){return manualQueueInsert('queue',{action:'add',trackIds:ids})}
function insertExplorerFiles(paths,kind){return manualQueueInsert('queue',{action:'add'},async()=>{const result=await api('files/add',{paths,kind,enqueue:false});return {trackIds:result.trackIds}})}
async function moveQueueUp(id){
 await change('queue',{action:'move',entryId:id,direction:-1});
}
document.addEventListener('click',e=>{
 const choose=e.target.closest?.('[data-select-entry]');if(choose){e.preventDefault();selectQueueEntry(choose.dataset.selectEntry);return}
 if(e.target.closest?.('#clearQueueSelection')){selectQueueEntry('');return}
 if(Date.now()-(window.lastAudioDropAt||0)<400||e.target.closest?.('button,input,select,textarea,a'))return;
 const planned=e.target.closest?.('#queue .planned-code-row[data-plan-row][data-plan-position]');
 if(planned){selectPlannedAudio(Number(planned.dataset.planRow),Number(planned.dataset.planPosition));return}
 const row=e.target.closest?.('.queue-item[data-entry],.current-program-item[data-playing-entry]');if(row)selectQueueEntry(row.dataset.entry||row.dataset.playingEntry);
});
document.addEventListener('keydown',e=>{if((e.key==='Enter'||e.key===' ')&&e.target.matches?.('.queue-item[data-entry],.current-program-item[data-playing-entry]')){e.preventDefault();selectQueueEntry(e.target.dataset.entry||e.target.dataset.playingEntry)}});
// The insertion anchor follows keyboard navigation just as it follows mouse selection.
document.addEventListener('keydown',e=>{
 if(e.key!=='ArrowDown'&&e.key!=='ArrowUp'||e.altKey||e.ctrlKey||e.metaKey||e.shiftKey||!state||currentView!=='studio'||document.querySelector('dialog[open]'))return;
 if(e.target.closest?.('input,textarea,select,[contenteditable="true"],[contenteditable=""],button'))return;
 const box=$('queue'),fromQueue=box?.contains(e.target),bodyFocus=e.target===document.body||e.target===document.documentElement;
 if(!fromQueue&&!selectedQueueID&&!bodyFocus)return;
 const active=engine.active?.entry&&!playbackDone(engine.active)?engine.active.entry:null;
 const ids=[...(active?[active.id]:[]),...visibleQueueEntries().map(item=>item.id)];if(!ids.length)return;
 const index=ids.indexOf(selectedQueueID),direction=e.key==='ArrowDown'?1:-1;
 const next=index<0?(direction===1?0:ids.length-1):Math.min(ids.length-1,Math.max(0,index+direction));
 e.preventDefault();e.stopPropagation();browsePlayed=true;selectQueueEntry(ids[next]);
 const row=[...box.querySelectorAll('[data-entry],[data-playing-entry]')].find(item=>(item.dataset.entry||item.dataset.playingEntry)===ids[next]);
 row?.scrollIntoView({block:'nearest',inline:'nearest'});row?.focus?.({preventScroll:true});
},true);
document.addEventListener('dblclick',async e=>{const row=e.target.closest?.('#libraryRows tr[data-drag-track]');if(row&&!e.target.closest?.('button,a,input')){e.preventDefault();try{await insertQueueReferences([row.dataset.dragTrack]);toast('Áudio inserido após a seleção.')}catch(e){toast(e.message,true)}}});
