'use strict';

// An independent settings panel: later the external MAPA/GRADE manager can
// reuse the exact same stored permission flags.
(function installProgrammingRulesPanel(){
 const settingsForm=document.getElementById('settingsForm');
 if(!settingsForm)return;
 const panel=document.createElement('article');
 panel.className='panel grade-rules-panel';
 panel.innerHTML=`<div class="panel-head"><div><span class="eyebrow">REGRAS DA PROGRAMAÇÃO</span><h2>Permissões por categoria</h2></div></div>
 <form id="gradeRulesForm" class="form-stack">
  <label class="check-row"><input type="checkbox" id="ruleCommercialInMusic"><span><strong>Permitir comerciais em blocos musicais</strong><small>Desmarcado: impede adicionar um comercial no meio das músicas.</small></span></label>
  <label class="check-row"><input type="checkbox" id="ruleMusicInCommercial"><span><strong>Permitir músicas em blocos comerciais</strong><small>Desmarcado: impede adicionar música dentro do intervalo comercial.</small></span></label>
  <label class="check-row"><input type="checkbox" id="ruleRemoveJingles"><span><strong>Permitir excluir vinhetas da programação</strong><small>Desmarcado: impede retirar uma vinheta da fila, inclusive pelo atalho Delete.</small></span></label>
  <label class="check-row"><input type="checkbox" id="ruleRemoveMusicBlocks"><span><strong>Permitir excluir blocos musicais</strong><small>Desmarcado: bloqueia a exclusão de blocos musicais na grade.</small></span></label>
  <label class="check-row"><input type="checkbox" id="ruleRemoveAdBlocks"><span><strong>Permitir excluir blocos comerciais</strong><small>Desmarcado: bloqueia a exclusão dos intervalos comerciais na grade.</small></span></label>
  <p class="muted">As permissões de exclusão são aplicadas também pelo sistema, mesmo que o comando continue visível. Nada será apagado do disco. No futuro, estas regras poderão ser definidas por administrador e por locutor.</p>
  <button class="primary" type="submit">Salvar regras da programação</button>
 </form>`;
 settingsForm.closest('article').after(panel);
 panel.querySelector('form').addEventListener('submit',async event=>{
  event.preventDefault();
  await busy(event.submitter,async()=>{
   await change('settings',{...state.settings,
    allowCommercialInMusic:document.getElementById('ruleCommercialInMusic').checked,
    allowMusicInCommercial:document.getElementById('ruleMusicInCommercial').checked,
    allowRemoveJingles:document.getElementById('ruleRemoveJingles').checked,
    allowRemoveMusicBlocks:document.getElementById('ruleRemoveMusicBlocks').checked,
    allowRemoveAdBlocks:document.getElementById('ruleRemoveAdBlocks').checked});
   toast('Regras da programação salvas.');
  });
 });
})();

function renderGradeRules(){
 if(!state?.settings)return;
 const commercial=document.getElementById('ruleCommercialInMusic');
 const music=document.getElementById('ruleMusicInCommercial');
 if(commercial)commercial.checked=state.settings.allowCommercialInMusic!==false;
 if(music)music.checked=state.settings.allowMusicInCommercial!==false;
 for(const [id,key] of [['ruleRemoveJingles','allowRemoveJingles'],['ruleRemoveMusicBlocks','allowRemoveMusicBlocks'],['ruleRemoveAdBlocks','allowRemoveAdBlocks']]){
  const field=document.getElementById(id);if(field)field.checked=state.settings[key]!==false;
 }
}
