'use strict';
// LAB 2L: headings stay in the DOM for clock estimates and operator rights,
// but take no vertical space. The category lives next to its audio rows.
(function installLateralQueue(){
 const previousRender=renderProgramQueue;
 const shuffleNote=document.querySelector('#settingsForm>p.muted');
 if(shuffleNote)shuffleNote.textContent='A GRADE usa somente os arquivos e comandos do TXT. MUSICA, VINHETA e pastas cadastradas escolhem antecipadamente o áudio exato para mostrar o nome na fila. Sem GRADE ou sem arquivos disponíveis, o programa não inventa músicas para tocar. Os áudios inseridos manualmente mantêm a ordem definida.';
 const dialog=document.createElement('dialog');
 dialog.id='queueLateralDialog';
 dialog.className='queue-lateral-dialog';
 dialog.innerHTML='<div class="queue-lateral-dialog-top"><strong>Detalhes do bloco</strong><button type="button" data-close-lateral-block aria-label="Fechar detalhes do bloco">✕ Fechar</button></div><div class="queue-lateral-dialog-body"></div>';
 document.body.append(dialog);
 dialog.addEventListener('click',event=>{if(event.target===dialog||event.target.closest('[data-close-lateral-block]'))dialog.close()});

 function blockKindLabelShort(kind){return kind==='commercial'?'COMERCIAL':kind==='speech'?'LOCUÇÕES':'MUSICAL'}
 function rowClock(row){const original=state?.queue?.find(item=>item.id===row.dataset.entry);if(!original?.scheduledAt)return '';
  const date=new Date(original.scheduledAt);return Number.isFinite(date.getTime())?date.toLocaleTimeString('pt-BR',{hour:'2-digit',minute:'2-digit'}):'';
 }
 function makeLateralGroup(box,heading){
  const rows=[];let next=heading.nextElementSibling;
  while(next&&(next.matches('.queue-item[data-entry]')||next.matches('.planned-block.operator-inline-disabled'))){rows.push(next);next=next.nextElementSibling}
  const first=rows.find(row=>row.matches('.queue-item[data-entry]'));
  if(!first)return;
  const kind=heading.dataset.blockKind||'musical',label=blockKindLabelShort(kind);
  const group=document.createElement('section');group.className='queue-lateral-group block-kind-'+kind;
  group.dataset.queueLateralGroup=first.dataset.entry;
  if(rows.filter(row=>row.matches('.queue-item[data-entry]')).length===1)group.classList.add('queue-lateral-single');
  const rail=document.createElement('div');rail.className='queue-lateral-rail';
  const opener=document.createElement('button');opener.type='button';opener.className='queue-lateral-open';
  opener.dataset.queueBlockInfo=first.dataset.entry;
  opener.title='Ver duração, horário e ações de '+label.toLowerCase();
  opener.setAttribute('aria-label','Detalhes e ações do bloco '+label.toLowerCase());
  opener.innerHTML='<span class="queue-lateral-type"></span><span class="queue-lateral-type-short"></span><span class="queue-lateral-dots" aria-hidden="true">⋯</span>';
  opener.querySelector('.queue-lateral-type').textContent=label;
  opener.querySelector('.queue-lateral-type-short').textContent=kind==='commercial'?'COM':kind==='speech'?'VOZ':'MUS';
  rail.append(opener);
  const content=document.createElement('div');content.className='queue-lateral-items';
  box.insertBefore(group,heading);
  group.append(rail,content,heading);
  for(const row of rows){
   content.append(row);
   if(!row.matches('.queue-item[data-entry]'))continue;
   const info=row.querySelector('.queue-info');
   const queued=state?.queue?.find(item=>item.id===row.dataset.entry);
   if(queued&&!queued.selectedTrackId&&(['@MUSICA','@VINHETA'].includes(queued.trackId)||queued.trackId.startsWith('@PASTA:'))){
    row.classList.add('queue-awaiting-choice');
    const ref=queued.trackId==='@MUSICA'?'MÚSICA':queued.trackId==='@VINHETA'?'VINHETA':'PASTA';
    const title=info?.querySelector('strong');if(title)title.textContent='AGUARDANDO ÁUDIO DA '+ref;
    const cue=row.querySelector('[data-queue-cue]');if(cue){cue.disabled=true;cue.title='Pré-escuta disponível após o áudio ser definido'}
    const duration=row.querySelector('.queue-duration');if(duration)duration.textContent='PENDENTE';
   }
   const meta=info?.querySelector('small:not(.queue-eta)');
   if(meta&&!row.title)row.title=meta.textContent.trim();
   const time=rowClock(row);
   if(time&&info&&!info.querySelector('.queue-inline-clock')){
    const clock=document.createElement('span');clock.className='queue-inline-clock';clock.textContent=time;
    clock.title='Horário programado no TXT';
    info.prepend(clock);
   }
  }
 }
 function tightenFutureCards(box){
  for(const card of box.querySelectorAll('.planned-block')){
   const head=card.querySelector('.planned-block-head');if(!head)continue;
   const controls=head.querySelector('.operator-block-actions');
   if(controls&&!head.querySelector('.queue-planned-actions')){
    const details=document.createElement('details');details.className='queue-planned-actions';
    const summary=document.createElement('summary');summary.textContent='⋯';summary.title='Ações deste bloco';
    summary.setAttribute('aria-label','Ações deste bloco futuro');
    details.append(summary,controls);head.append(details);
   }
   const source=card.classList.contains('block-kind-commercial')?'COMERCIAL':'MUSICAL';
   const label=card.querySelector('.planned-time')?.textContent.trim()||'';
   card.setAttribute('aria-label','Bloco '+source+' · '+label);
  }
 }
 function decorate(){
  const box=document.getElementById('queue');if(!box)return;
  const viewport=box.getBoundingClientRect();
  const visible=[...box.querySelectorAll('.queue-item[data-entry],.current-program-item[data-playing-entry]')]
   .find(row=>{const rect=row.getBoundingClientRect();return rect.bottom>viewport.top+2&&rect.top<viewport.bottom-2});
  const pin=visible?{row:visible,offset:visible.getBoundingClientRect().top-viewport.top}:null;
  // Take only whole groups out of the direct queue flow; row order, IDs and
  // DnD targets remain unchanged, and the original controls keep working.
  for(const heading of [...box.children].filter(child=>child.classList.contains('queue-block-heading')))makeLateralGroup(box,heading);
  tightenFutureCards(box);
  if(pin&&(browsePlayed||queueCenterDelay()<0||queueOperatorInspecting())){
   const delta=pin.row.getBoundingClientRect().top-box.getBoundingClientRect().top-pin.offset;
   if(Math.abs(delta)>1)box.scrollTop+=delta;
  }
 }
 renderProgramQueue=function(...args){const result=previousRender.apply(this,args);decorate();return result};
 document.addEventListener('click',event=>{
  const opener=event.target.closest?.('[data-queue-block-info]');if(!opener)return;
  const group=opener.closest('.queue-lateral-group'),heading=group?.querySelector('.queue-block-heading');
  if(!heading)return;
  event.preventDefault();
  const body=dialog.querySelector('.queue-lateral-dialog-body');
  body.replaceChildren(heading.cloneNode(true));
  // Keep all permission/disable/remove buttons. Their delegated handler on
  // document continues to validate the current state before changing it.
  if(!dialog.open)dialog.showModal();
 });
})();
