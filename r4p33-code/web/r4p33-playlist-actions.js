/* R4P33: complete inline GRADE/MAPA actions without rebuilding the live queue. */
(() => {
 'use strict';
 const box=document.getElementById('queue');
 if(!box||typeof window.renderProgramQueue!=='function')return;
 const previous=window.renderProgramQueue;
 function decorate(){
  for(const card of box.querySelectorAll('.planned-block[data-plan-key]')){
   const index=Number(card.querySelector('[data-plan-edit]')?.dataset.planEdit);
   const block=typeof txtPlanWindow!=='undefined'?txtPlanWindow?.blocks?.[index]:null;
   if(!block?.temporary||card.querySelector('[data-plan-reset]'))continue;
   const head=card.querySelector('.planned-block-head'),edit=head?.querySelector('[data-plan-edit]');
   if(!head)continue;
   const reset=document.createElement('button');
   reset.type='button';reset.className='planned-edit';
   reset.dataset.planReset=String(index);
   reset.textContent='↺ Original';
   reset.title='Desfazer ajustes temporários e recuperar a sequência do TXT original';
   if(edit)head.insertBefore(reset,edit);else head.append(reset);
  }
  for(const row of box.querySelectorAll('.planned-code-row[data-plan-row][data-plan-position]')){
   const index=Number(row.dataset.planRow),position=Number(row.dataset.planPosition);
   const block=typeof txtPlanWindow!=='undefined'?txtPlanWindow?.blocks?.[index]:null;
   const editable=!!block&&['GRADE','MAPA'].includes(block.source)&&
    !block.disabled&&!block.removed&&Date.parse(block.at)>Date.now();
   row.classList.toggle('r4p33-future-editable',editable);
   if(!editable||row.querySelector('[data-plan-move-item]'))continue;
   const remove=row.querySelector('.planned-row-remove');
   for(const direction of [-1,1]){
    const b=document.createElement('button');
    b.type='button';b.className='planned-row-move';
    b.dataset.planMoveItem=index+':'+position+':'+direction;
    b.textContent=direction<0?'↑':'↓';
    b.title=direction<0?'Mover áudio para cima neste bloco':'Mover áudio para baixo neste bloco';
    b.setAttribute('aria-label',b.title);
    b.disabled=position+direction<0||position+direction>=block.codes.length;
    row.insertBefore(b,remove);
   }
  }
 }
 window.renderProgramQueue=function(...args){const result=previous.apply(this,args);decorate();return result};
 decorate();
})();
