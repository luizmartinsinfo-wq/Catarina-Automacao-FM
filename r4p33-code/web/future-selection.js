'use strict';
// O agendamento futuro é pré-visualizado a partir do TXT; selecionar uma linha
// permite inserir novos códigos depois dela, editando o TXT com backup.
(() => {
 const previous=renderProgramQueue;
 renderProgramQueue=function(){
  previous();
  const box=document.getElementById('queue');
  if(!box)return;
  for(const row of box.querySelectorAll('.planned-code-row[data-plan-row]')){
   const index=Number(row.dataset.planRow),position=Number(row.dataset.planPosition),block=txtPlanWindow?.blocks?.[index];
   if(!block)continue;
   const chosen=!!selectedPlanAnchor&&selectedPlanAnchor.source===block.source&&selectedPlanAnchor.at===block.at&&selectedPlanAnchor.position===position;
   row.classList.toggle('queue-plan-selected',chosen);
   row.tabIndex=0;
   const button=document.createElement('button');button.type='button';button.className='mini queue-select queue-plan-select';
   button.dataset.selectPlan=`${index}:${position}`;
   button.setAttribute('aria-label','Selecionar esta posição da programação futura');
   button.setAttribute('aria-pressed',String(chosen));
   button.title='Selecionar para inserir áudios logo depois, salvando o TXT deste horário com backup';
   button.textContent=chosen?'●':'○';row.append(button);
  }
 };
 document.addEventListener('click',event=>{
  const button=event.target.closest?.('[data-select-plan]');
  const row=event.target.closest?.('.planned-code-row[data-plan-row]');
  if(!button&&!row)return;
  if(!button&&event.target.closest('button,input,select,a'))return;
  event.preventDefault();event.stopImmediatePropagation();
  const from=button?button.dataset.selectPlan.split(':').map(Number):[Number(row.dataset.planRow),Number(row.dataset.planPosition)];
  selectPlannedAudio(from[0],from[1]);
 },true);
 document.addEventListener('keydown',event=>{
  if(!['Enter',' '].includes(event.key)||!event.target.matches?.('.planned-code-row[data-plan-row]'))return;
  event.preventDefault();event.stopImmediatePropagation();
  selectPlannedAudio(Number(event.target.dataset.planRow),Number(event.target.dataset.planPosition));
 },true);
})();
