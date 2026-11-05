'use strict';
// Edit future GRADE and MAPA rows directly (drag, move and Delete).
// R4P36: changes are saved in a separate operator journal; TXT remains untouched.
(()=>{
 const box=document.getElementById('queue');if(!box)return;
 const dragType='application/x-catarina-future-grade';
 let dragging=null,busy=false;
 const blockFor=index=>txtPlanWindow?.blocks?.[index];
 const canEdit=block=>['GRADE','MAPA'].includes(block?.source)&&!block.disabled&&!block.removed&&!block.conflict&&Date.parse(block.at)>Date.now();
 async function confirmChange(block,verb){
  const name=new Date(block.at).toLocaleString('pt-BR',{day:'2-digit',month:'2-digit',hour:'2-digit',minute:'2-digit'});
  return appConfirm(verb+' no '+block.source+' das '+name+'? Ajuste salvo na Automação, inclusive após reiniciar; nenhum TXT será modificado.',{title:'Grade da Automação',confirmLabel:'Confirmar'});
 }
 async function save(block,updated,chosenTrackIds){
  if(busy)throw Error('Aguarde a edição anterior terminar.');
  if(!canEdit(block))throw Error('Este horário já entrou em execução ou não está disponível para edição.');
  if(!block.revision||!Array.isArray(block.codes)||!Array.isArray(updated)||updated.length>250)throw Error('Atualize a GRADE antes de editar este horário.');
  busy=true;
  try{
   await api('plan-block/live-edit',{source:block.source,at:block.at,revision:block.revision,liveRevision:block.liveRevision,codes:updated,hardStart:!!block.hardStart,...(chosenTrackIds?{chosenTrackIds}:{})});
   if(selectedPlanAnchor?.source===block.source&&selectedPlanAnchor.at===block.at){selectedPlanAnchor=null;selectedQueueID=''}
   await refreshPlanWindow();
   toast(block.source+' futuro salvo na Automação. TXT original preservado.');
  }finally{busy=false}
 }
 async function remove(index,position){
  const block=blockFor(index);
  if(!canEdit(block))throw Error('A remoção direta está disponível apenas em horários futuros da GRADE ou do MAPA.');
  if(position<0||position>=block.codes.length)throw Error('O áudio mudou de posição. Atualize a grade.');
  const code=block.codes[position];
  if(!await confirmChange(block,'Remover “'+code+'”'))return;
  const updated=[...block.codes];updated.splice(position,1);
  const choices=[...(block.chosenTrackIds||[])];choices.splice(position,1);
  await save(block,updated,choices);
 }
 async function move(index,position,direction){
  const block=blockFor(index);
  if(!canEdit(block))throw Error('A movimentação está disponível apenas nos próximos horários da GRADE ou MAPA.');
  const target=position+direction;
  if(position<0||target<0||position>=block.codes.length||target>=block.codes.length)return;
  const updated=[...block.codes];
  [updated[position],updated[target]]=[updated[target],updated[position]];
  const choices=[...(block.chosenTrackIds||[])];
  [choices[position],choices[target]]=[choices[target],choices[position]];
  await save(block,updated,choices);
 }
 function clearDrag(){dragging=null;for(const row of box.querySelectorAll('.future-grade-drag-target'))row.classList.remove('future-grade-drag-target')}
 box.addEventListener('dragstart',event=>{
  if(event.target.closest('button,input,select,textarea'))return;
  const row=event.target.closest('.planned-code-row[draggable="true"]');
  if(!row)return;
  const index=Number(row.dataset.planRow),position=Number(row.dataset.planPosition),block=blockFor(index);
  if(!canEdit(block)||position>=block.codes.length){event.preventDefault();return}
  dragging={source:block.source,at:block.at,revision:block.revision,position,code:block.codes[position]};
  event.dataTransfer.setData(dragType,JSON.stringify(dragging));
  event.dataTransfer.effectAllowed='move';
  // Keep the live queue DOM stable while a future item is being dragged.
  window.catarinaQueueDragging=true;
 });
 box.addEventListener('dragover',event=>{
  if(!Array.from(event.dataTransfer.types||[]).includes(dragType))return;
  const row=event.target.closest('.planned-code-row[data-plan-row]');
  for(const highlighted of box.querySelectorAll('.future-grade-drag-target'))highlighted.classList.remove('future-grade-drag-target');
  const block=row&&blockFor(Number(row.dataset.planRow));
  if(!dragging||!row||!canEdit(block)||block.at!==dragging.at||block.source!==dragging.source){event.dataTransfer.dropEffect='none';return}
  event.preventDefault();event.dataTransfer.dropEffect='move';row.classList.add('future-grade-drag-target');
 });
 box.addEventListener('drop',async event=>{
  if(!Array.from(event.dataTransfer.types||[]).includes(dragType))return;
  const row=event.target.closest('.planned-code-row[data-plan-row]'),payload=dragging;
  clearDrag();
  if(!row||!payload)return;
  const block=blockFor(Number(row.dataset.planRow)),position=Number(row.dataset.planPosition);
  if(!canEdit(block)||block.at!==payload.at||block.source!==payload.source)return;
  event.preventDefault();event.stopPropagation();
  window.lastAudioDropAt=Date.now();
  try{
   if(block.revision!==payload.revision||block.codes[payload.position]!==payload.code)throw Error('A GRADE mudou durante o arraste. Atualize e tente novamente.');
   if(position===payload.position)return;
   // Reorder only the operator playlist, saved separately from the TXT.
   const updated=[...block.codes];const [code]=updated.splice(payload.position,1);updated.splice(position,0,code);
   // Each displayed title belongs to a concrete selection. Move that choice
   // while retaining the exact selected recording for playout.
   const choices=[...(block.chosenTrackIds||[])];const [chosen]=choices.splice(payload.position,1);choices.splice(position,0,chosen);
   await save(block,updated,choices);
  }catch(error){toast(error.message,true)}
 });
 box.addEventListener('dragend',clearDrag);
 document.addEventListener('click',async event=>{
  const mover=event.target.closest?.('[data-plan-move-item]');
  const button=event.target.closest?.('[data-plan-remove-item]');
  const reset=event.target.closest?.('[data-plan-reset]');
  const useGrade=event.target.closest?.('[data-plan-use-grade]');
  const keepLocal=event.target.closest?.('[data-plan-keep-live]');
  if(!mover&&!button&&!reset&&!useGrade&&!keepLocal)return;
  event.preventDefault();event.stopImmediatePropagation();
  try{
   if(useGrade||keepLocal){
    const block=blockFor(Number((useGrade||keepLocal).dataset[useGrade?'planUseGrade':'planKeepLive']));
    if(!block?.conflict||Date.parse(block.at)<=Date.now())throw Error('Este conflito já não está disponível. Atualize a grade.');
    const action=useGrade?'use-grade':'keep-live';
    const question=useGrade?'Descartar os ajustes locais deste bloco e usar o Catarina '+(block.source==='GRADE'?'Grade':'Mapa')+'?':'Manter a programação salva na Automação para este bloco, mesmo após a alteração no Catarina '+(block.source==='GRADE'?'Grade':'Mapa')+'?';
    if(!await appConfirm(question,{title:'Resolver conflito na grade',confirmLabel:'Confirmar escolha'}))return;
    await api('plan-block/live-edit',{action,source:block.source,at:block.at,revision:block.revision,liveRevision:block.liveRevision});
    await refreshPlanWindow();
    toast(useGrade?'Atualização oficial aplicada.':'Programação da Automação mantida e salva.');
   }else if(reset){
    const block=blockFor(Number(reset.dataset.planReset));
    if(!block?.temporary||!canEdit(block))throw Error('Este bloco não possui ajuste salvo para restaurar.');
    if(!await appConfirm('Descartar a programação salva na Automação e restaurar este bloco do TXT original?',{title:'Restaurar bloco',confirmLabel:'Restaurar original'}))return;
    await api('plan-block/live-edit',{action:'reset',source:block.source,at:block.at,revision:block.revision,liveRevision:block.liveRevision});
    await refreshPlanWindow();
    toast('Bloco restaurado do TXT original; alteração local removida.');
   }else if(mover){const [index,position,direction]=mover.dataset.planMoveItem.split(':').map(Number);await move(index,position,direction)}
   else{const [index,position]=button.dataset.planRemoveItem.split(':').map(Number);await remove(index,position)}
  }catch(error){toast(error.message,true)}
 },true);
 document.addEventListener('keydown',async event=>{
  if(event.key!=='Delete'||event.repeat||event.isComposing||event.altKey||event.ctrlKey||event.metaKey||event.shiftKey||currentView!=='studio'||document.querySelector('dialog[open]'))return;
  if(event.target.closest?.('input,textarea,select,button,[contenteditable]'))return;
  const info=selectedPlanInfo?.();
  if(!info||!canEdit(info.block))return;
  if(!box.contains(event.target)&&event.target!==document.body&&event.target!==document.documentElement)return;
  event.preventDefault();event.stopImmediatePropagation();
  try{await remove(info.index,info.position)}catch(error){toast(error.message,true)}
 },true);
})();
