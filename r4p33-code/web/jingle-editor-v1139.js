'use strict';
// As vinhetas possuem um editor de transição próprio, sem compartilhar as
// marcações de Fade In de músicas e sem modificar os arquivos MP3 originais.
(()=>{
 const originalRow=document.querySelector('[data-transition-kind="jingle"]');
 const profile=document.querySelector('.transition-settings');
 if(originalRow&&profile){
  const own=document.createElement('section');
  own.className='jingle-settings-v1139';
  own.innerHTML='<h3>Vinhetas · transições independentes</h3><p>As vinhetas têm seus próprios tempos. Por padrão, <strong>Fade In = 0</strong>: começam imediatamente no volume normal enquanto a música anterior diminui. As exceções são configuradas apenas no editor de cada vinheta.</p><div class="jingle-settings-actions"><button id="jingleOpenEditor" type="button">Editar vinheta individual…</button></div>';
  profile.after(own);
  own.querySelector('.jingle-settings-actions').before(originalRow);
 }
 const dialog=document.createElement('dialog');
 dialog.id='jingleEditorDialog';dialog.className='wide-dialog jingle-editor-dialog jingle-floating-window';
 dialog.setAttribute('aria-labelledby','jingleEditorTitle');
 dialog.setAttribute('aria-modal','false');
 dialog.innerHTML=`<form id="jingleEditorForm" class="form-stack">
  <div class="dialog-head jingle-drag-title" title="Segure e arraste para mover esta janela"><div><span class="eyebrow">VINHETAS · ⠿ JANELA FLUTUANTE</span><h2 id="jingleEditorTitle">Entrada e saída de vinhetas</h2></div><div class="jingle-window-actions"><button type="button" id="jingleMaximize" title="Maximizar ou restaurar janela" aria-label="Maximizar ou restaurar janela">□</button><button type="button" data-close="jingleEditorDialog" aria-label="Fechar">×</button></div></div>
  <p class="muted">O Fade In da música anterior não é aplicado à vinheta. Zero significa entrada imediata, inclusive durante a sobreposição. Só uma configuração individual positiva cria Fade In.</p>
  <label>Vinheta cadastrada<select id="jingleTrackSelect" required></select></label>
  <div class="form-row">
   <label>Fade In da vinheta (segundos)<input id="jingleFadeIn" type="number" min="0" max="20" step="0.1" value="0" required></label>
   <label>Fade Out da vinheta (segundos)<input id="jingleFadeOut" type="number" min="0" max="20" step="0.1" value="0" required></label>
  </div>
  <label>Transição desta vinheta para o próximo áudio (segundos)<input id="jingleOverlap" type="number" min="0" max="15" step="0.1" placeholder="Usar padrão das vinhetas"></label>
  <small>Essa última duração regula a saída da vinheta. A música anterior tem seu próprio Fade Out e a entrada da vinheta não recebe fade automático.</small>
  <div class="inline"><button id="jinglePreview" type="button">◖ Pré-escutar</button><button id="jingleResetFades" type="button">Zerar fades</button><button id="jingleSave" class="primary" type="submit">Salvar esta vinheta</button></div>
  <small id="jingleEditorStatus" role="status">As alterações valem na próxima reprodução. O MP3 não é modificado.</small>
 </form>`;
 document.body.append(dialog);
 const $j=id=>document.getElementById(id);
 const chosen=()=>track($j('jingleTrackSelect').value);
 function setStatus(message,error=false){const e=$j('jingleEditorStatus');e.textContent=message;e.classList.toggle('jingle-error',error)}
 function populate(id){
  const jingles=(state?.tracks||[]).filter(t=>t.kind==='jingle');
  $j('jingleTrackSelect').innerHTML='<option value="">Selecione uma vinheta…</option>'+jingles.map(t=>`<option value="${esc(t.id)}">${esc(t.code||'')} · ${esc(t.title)}</option>`).join('');
  $j('jingleTrackSelect').value=jingles.some(t=>t.id===id)?id:(jingles[0]?.id||'');load();
 }
 function load(){
  const t=chosen();
  $j('jingleFadeIn').value=t?.edit?.fadeIn??0;
  $j('jingleFadeOut').value=t?.edit?.fadeOut??0;
  $j('jingleOverlap').value=t?.edit?.transitionSeconds??'';
  setStatus(!t?'Nenhuma vinheta cadastrada.':Number(t.edit?.fadeIn)>0?'Esta vinheta tinha um Fade In individual salvo. Para entrada seca, coloque 0 e salve.':'Entrada direta (Fade In = 0). Altere apenas se quiser uma exceção.');
 }
 function checkedNumber(id,max){const field=$j(id);const n=Number(field.value);if(field.value.trim()===''||!Number.isFinite(n)||n<0||n>max)throw Error('Informe um valor de 0 a '+max+' segundos em '+field.closest('label').textContent.trim());return n}
 let positioned=false;
 function open(id){
  populate(id);
  if(!dialog.open)dialog.show(); // nao modal: a grade continua acessivel
  if(!positioned){
   dialog.style.margin='0';
   dialog.style.left=Math.max(8,Math.round((innerWidth-dialog.offsetWidth)/2))+'px';
   dialog.style.top=Math.max(8,Math.round((innerHeight-dialog.offsetHeight)/2))+'px';
   dialog.style.right='auto';dialog.style.bottom='auto';
   positioned=true;
  }
  dialog.focus();
 }
 const dragHead=dialog.querySelector('.jingle-drag-title');
 const maximize=$j('jingleMaximize');
 maximize.addEventListener('click',()=>{
  const enlarged=dialog.classList.toggle('jingle-maximized');
  maximize.textContent=enlarged?'❐':'□';
  maximize.title=enlarged?'Restaurar tamanho':'Maximizar janela';
 });
 let dragging=null;
 const clamp=(v,minimum,maximum)=>Math.max(minimum,Math.min(v,maximum));
 dragHead.addEventListener('pointerdown',event=>{
  if(event.button!==0||event.target.closest('button,input,select')||dialog.classList.contains('jingle-maximized'))return;
  const rect=dialog.getBoundingClientRect();
  dragging={pointer:event.pointerId,x:event.clientX,y:event.clientY,left:rect.left,top:rect.top};
  dragHead.setPointerCapture(event.pointerId);
  event.preventDefault();
 });
 dragHead.addEventListener('pointermove',event=>{
  if(!dragging||event.pointerId!==dragging.pointer)return;
  dialog.style.left=clamp(dragging.left+event.clientX-dragging.x,0,Math.max(0,innerWidth-dialog.offsetWidth))+'px';
  dialog.style.top=clamp(dragging.top+event.clientY-dragging.y,0,Math.max(0,innerHeight-56))+'px';
 });
 for(const type of ['pointerup','pointercancel','lostpointercapture'])dragHead.addEventListener(type,()=>{dragging=null});
 window.catarinaOpenJingleEditor=open;
 $j('jingleTrackSelect').addEventListener('change',load);
 $j('jingleOpenEditor')?.addEventListener('click',()=>open());
 $j('jingleResetFades').addEventListener('click',()=>{$j('jingleFadeIn').value=0;$j('jingleFadeOut').value=0;setStatus('Fade In e Fade Out em 0. Clique em Salvar para confirmar.')});
 $j('jinglePreview').addEventListener('click',async()=>{try{const t=chosen();if(!t)throw Error('Escolha uma vinheta.');await engine.playPreview(t.id);setStatus('Pré-escuta acionada. Salve a edição antes de ouvir os novos tempos.')}catch(e){setStatus(e.message,true)}});
 $j('jingleEditorForm').addEventListener('submit',async e=>{
  e.preventDefault();const button=$j('jingleSave');button.disabled=true;
  try{
   const t=chosen();if(!t||t.kind!=='jingle')throw Error('Escolha uma vinheta válida.');
   const fadeIn=checkedNumber('jingleFadeIn',20),fadeOut=checkedNumber('jingleFadeOut',20),raw=$j('jingleOverlap').value.trim();
   const transitionSeconds=raw===''?null:checkedNumber('jingleOverlap',15);
   const edit={...(t.edit||{}),gain:t.edit?.gain??1,in:t.edit?.in??0,out:t.edit?.out??0,segue:t.edit?.segue??0,fadeIn,fadeOut,transitionSeconds};
   await change('track',{id:t.id,title:t.title,artist:t.artist,kind:'jingle',duration:t.duration,code:t.code,edit});
   setStatus('✓ Vinheta salva: entrada '+fadeIn+' s, saída '+fadeOut+' s. A próxima reprodução usará estes valores.');
  }catch(error){setStatus(error.message,true);toast(error.message,true)}finally{button.disabled=false}
 });
 dialog.addEventListener('close',()=>{if(engine.previewTrack?.kind==='jingle')engine.stopPreview('interrompido')});
})();
