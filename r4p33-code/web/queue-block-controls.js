'use strict';
// Operator-only edits: the original GRADE/MAPA text files remain untouched.
(function installQueueBlockControls(){
 const previous=renderProgramQueue;
 function canStartHere(){return leaseReady&&!state.pauseHold&&engine.mode==='stopped'&&!engine.busy&&!engine.transportBusy&&!engine.active?.track}
 function button(label,attribute,value,title){const b=document.createElement('button');b.type='button';b.className='operator-block-button';b.textContent=label;b.dataset[attribute]=value;if(title)b.title=title;return b}
 function jingleDeleteAllowed(entry){return state.settings.allowRemoveJingles!==false||entryTrack(entry)?.kind!=='jingle'}
 function locked(button,why){button.disabled=true;button.title='BLOQUEADO · '+why;button.classList.add('operator-rule-locked');return button}
 function planIndexOf(card){const raw=card.querySelector('[data-plan-edit]')?.dataset.planEdit;return raw===undefined?-1:Number(raw)}
 function keepDisabledBlocksInPlace(box){
  // A disabled block is removed from the playable queue, but its planned
  // card remains right where the operator disabled it, not at the bottom.
  const anchors=state?.disabledBlockAnchors||{};
  const rows=[...box.querySelectorAll('.queue-item[data-entry]')];
  const played=[...box.querySelectorAll('.played-item[data-played-key]')];
  const findRow=id=>rows.find(row=>row.dataset.entry===id);
  const findPlayed=id=>played.find(row=>row.dataset.playedKey===id);
  const blockStart=row=>{
   let first=row;
   while(first.previousElementSibling?.matches('.queue-item[data-entry]'))first=first.previousElementSibling;
   return first.previousElementSibling?.classList.contains('queue-block-heading')?first.previousElementSibling:first;
  };
  const planned=[...box.querySelectorAll('.planned-block[data-plan-key]')];
  for(const card of planned){
   const plan=txtPlanWindow?.blocks?.[planIndexOf(card)];
   if(!plan?.disabled)continue;
   const key=plan.scheduleId+'/'+String(plan.at||'').slice(0,10),anchor=anchors[key];
   if(!anchor)continue; // Block disabled before entering the current queue.
   card.classList.add('operator-inline-disabled');
   card.title='Bloco desativado. Mantido no lugar; pode ser reativado antes da passagem da programação.';
   let target=findRow(anchor.afterId);
   if(target){
    // Never split the DOM rows of the next audio block: its lateral label
    // and the drag targets depend on those rows remaining together.
    box.insertBefore(card,blockStart(target));
    continue;
   }
   const before=findRow(anchor.beforeId);
   if(before){
    let next=before.nextElementSibling;
    while(next?.matches('.queue-item[data-entry]'))next=next.nextElementSibling;
    box.insertBefore(card,next||box.querySelector('.planned-heading'));
    continue;
   }
   // Once both neighbours have gone to JÁ TOCOU, keep the grey block
   // alongside that history, rather than jumping it to the live queue end.
   const afterPlayed=findPlayed(anchor.afterId);
   if(afterPlayed){box.insertBefore(card,afterPlayed);continue}
   const beforePlayed=findPlayed(anchor.beforeId);
   if(beforePlayed){box.insertBefore(card,beforePlayed.nextElementSibling||box.querySelector('#programAnchor'));continue}
   if(anchor.afterId){
    const current=[...box.querySelectorAll('.current-program-item[data-playing-entry]')].find(row=>row.dataset.playingEntry===anchor.afterId);
    if(current){box.insertBefore(card,current);continue}
   }
   // If both neighbours have already played, the former index is only a
   // visual fallback; it must not affect real playback order.
   target=rows[Math.min(Math.max(0,Number(anchor.position)||0),rows.length)];
   if(target)target=blockStart(target);
   else target=box.querySelector('.planned-heading');
   if(target)box.insertBefore(card,target);
  }
 }
 renderProgramQueue=function(){
  queueFinalDecoratorActive=true;
  try{
  previous();const box=$('queue');if(!box||!state)return;
  for(const row of box.querySelectorAll('.queue-item[data-entry]')){
   const entry=visibleQueueEntries().find(en=>en.id===row.dataset.entry);
   const remove=row.querySelector('[data-queue="remove"]');
   if(remove&&entry&&!jingleDeleteAllowed(entry))locked(remove,'Exclusão de vinhetas desativada em Ajustes > Regras');
  }
  const headings=[...box.querySelectorAll('.queue-block-heading')];let number=0,last='';
  for(const item of visibleQueueEntries()){const key=queueGroupKey(item);if(key===last)continue;last=key;
   const heading=headings[number++];if(!heading||!item.blockId)continue;
   const actions=document.createElement('span');actions.className='operator-block-actions';
   if(canStartHere())actions.append(button('▶ Começar daqui','startQueueEntry',item.id,'Descartar tudo antes deste bloco e iniciar agora'));
   if(item.blockId.startsWith('txt-'))actions.append(button('Ⅱ Desativar','disableQueueBlock',item.blockId,'Ignorar os áudios pendentes e manter este bloco na posição original'));
   heading.append(actions);
  }
  for(const row of box.querySelectorAll('.queue-item[data-entry]')){
   if(row.dataset.entry!==selectedQueueID||!canStartHere())continue;
   const actions=row.querySelector('.queue-actions');
   if(actions)actions.prepend(button('▶ Daqui','startQueueEntry',row.dataset.entry,'Começar neste arquivo e ignorar os anteriores'));
  }
  const planned=[...box.querySelectorAll('.planned-block')];
  for(const element of planned){
   // Os blocos futuros podem ser reutilizados entre atualizacoes do audio.
   // Nao criar outra copia dos botoes em cada nova passagem de musica.
   if(element.querySelector('.operator-block-actions'))continue;
   const i=planIndexOf(element),plan=txtPlanWindow?.blocks?.[i];if(!plan)continue;
   const head=element.querySelector('.planned-block-head');if(!head)continue;
   const controls=document.createElement('span');controls.className='operator-block-actions';
   if(plan.disabled||plan.removed){
    element.classList.add('operator-plan-disabled');
    const badge=document.createElement('strong');badge.className='operator-block-state';badge.textContent='DESATIVADO';head.querySelector('.queue-info')?.append(badge);
    controls.append(button('↺ Ativar','planOperate','enable:'+i,'Ativa somente se o ponto de reprodução ainda não tiver passado'));
   }else{
    if(canStartHere())controls.append(button('▶ Começar daqui','planOperate','start:'+i,'Pular a programação anterior e começar por este bloco agora'));
    controls.append(button('Ⅱ Desativar','planOperate','disable:'+i,'Manter aqui, em cinza, sem executar os áudios'));
   }
   head.append(controls);
  }
  keepDisabledBlocksInPlace(box);
  }finally{
   const restore=queueDeferredRestore;
   queueDeferredRestore=null;queueFinalDecoratorActive=false;
   restore?.();
  }
 };
 async function updateAndShow(){await refresh();await refreshPlanWindow();}
 async function operateQueueBlock(id){
  const group=visibleQueueEntries().filter(e=>e.blockId===id);if(!group.length)throw Error('Este bloco já saiu da grade.');
  const name=group[0].blockName||group[0].source||'bloco';
  const onAir=engine.active?.entry?.blockId===id;
  if(!await appConfirm('Desativar o bloco '+name+' e seus '+group.length+' item(ns) pendentes? Ele continuará em cinza no mesmo lugar. O TXT original será preservado.',{title:'Desativar bloco',confirmLabel:'Desativar'}))return;
  // change('queue') already owns the native WASAPI edit transaction. Nesting
  // nativeWithQueueEdit here deadlocked its serial editChain while on air.
  const result=await change('queue',{action:'disable-block',blockId:id});
  await refreshPlanWindow();
  const notice=onAir?' O áudio que já está no ar continuará até terminar.':'';
  toast('Bloco desativado: '+(result.removed??group.length)+' áudio(s) pendente(s) retirados da execução.'+notice);
 }
 async function startQueueEntry(id){
  if(!canStartHere())throw Error('Para escolher onde começar, pare a reprodução oficial primeiro.');
  const index=state.queue.findIndex(q=>q.id===id);if(index<0)throw Error('Este arquivo não está mais na fila.');
  const title=codedTitle(entryTrack(state.queue[index]));
  if(!await appConfirm('Começar agora em “'+title+'”? Os '+index+' item(ns) anteriores serão ignorados nesta execução. O TXT original será preservado.',{title:'Iniciar aqui',confirmLabel:'Iniciar'}))return;
  await api('queue',{action:'start-from',entryId:id});selectedQueueID='';await refresh();await refreshPlanWindow();await engine.playPause();
  toast('Programação iniciada no arquivo escolhido.');
 }
 async function operatePlan(action,index){
  const plan=txtPlanWindow?.blocks?.[index];if(!plan)throw Error('O bloco mudou. Atualize a grade.');
  if(action==='start'&&!canStartHere())throw Error('Pare a reprodução oficial antes de escolher um bloco futuro.');
  const clock=new Date(plan.at).toLocaleTimeString('pt-BR',{hour:'2-digit',minute:'2-digit'}),desc=(plan.source==='MAPA'?'comercial':'musical')+' das '+clock;
  const planKey=plan.scheduleId+'/'+String(plan.at||'').slice(0,10);
  const onAir=engine.active?.entry?.blockId===planKey;
  const verb={start:'Começar agora no',disable:'Desativar o',enable:'Ativar o'}[action];
  if(action!=='enable'&&!await appConfirm(verb+' bloco '+desc+'? '+(action==='start'?'Os áudios anteriores serão ignorados. ':'')+'O TXT original não será alterado.',{title:action==='start'?'Iniciar bloco':'Desativar bloco',confirmLabel:action==='start'?'Iniciar':'Desativar'}))return;
  const edit=async()=>{await api('plan-block/operate',{action,scheduleId:plan.scheduleId,at:plan.at,source:plan.source});await updateAndShow()};
  if(typeof engine.nativeWithQueueEdit==='function')await engine.nativeWithQueueEdit(edit);else await edit();
  if(action==='start'){selectedQueueID='';await engine.playPause();toast('Começou no bloco '+desc+'.')}
  else toast({disable:'Bloco desativado nesta posição. Use Ativar para reativar antes de passar.',enable:'Bloco ativado na programação.'}[action]+(onAir&&action!=='enable'?' O áudio que já está no ar continuará até terminar.':''));
 }
 document.addEventListener('click',async e=>{
  const target=e.target.closest?.('[data-disable-queue-block],[data-start-queue-entry],[data-plan-operate]');
  if(!target)return;e.preventDefault();e.stopImmediatePropagation();
  if(target.disabled)return;target.disabled=true;
  try{
   if(target.dataset.disableQueueBlock)await operateQueueBlock(target.dataset.disableQueueBlock);
   else if(target.dataset.startQueueEntry)await startQueueEntry(target.dataset.startQueueEntry);
   else if(target.dataset.planOperate){const [action,index]=target.dataset.planOperate.split(':');await operatePlan(action,Number(index))}
  }catch(error){toast(error.message,true)}finally{target.disabled=false}
 },true);
 document.addEventListener('keydown',async e=>{
  if(e.key!=='Delete'||e.repeat||e.isComposing||e.altKey||e.ctrlKey||e.metaKey||e.shiftKey||!state||currentView!=='studio'||document.querySelector('dialog[open]'))return;
  if(e.target.closest?.('input,textarea,select,[contenteditable="true"],[contenteditable=""]'))return;
  if(!selectedQueueID)return;
  const selected=visibleQueueEntries().find(entry=>entry.id===selectedQueueID);
  if(!selected)return; // The current on-air item can never be deleted.
  const box=$('queue');if(!box?.contains(e.target)&&e.target!==document.body&&e.target!==document.documentElement)return;
  e.preventDefault();e.stopImmediatePropagation();
  const prior=visibleQueueEntries().findIndex(item=>item.id===selected.id);
  try{await change('queue',{action:'remove',entryId:selected.id});
   const current=visibleQueueEntries(),next=current[Math.min(prior,current.length-1)];selectedQueueID=next?.id||'';renderQueue();
   // Keep the list exactly where the operator was editing it.
   paintQueueSelection();
   toast('Arquivo removido apenas da grade. O áudio original permanece no acervo.');
  }catch(error){toast(error.message,true)}
 },true);
})();
