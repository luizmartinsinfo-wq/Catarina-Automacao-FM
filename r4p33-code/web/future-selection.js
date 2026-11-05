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
   // Selecionar clicando na linha, sem criar controles circulares adicionais.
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
