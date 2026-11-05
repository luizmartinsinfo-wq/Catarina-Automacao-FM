'use strict';
// Compact, single-track editing. Bulk operations live exclusively in Settings.
(() => {
 const dialog=document.getElementById('chorusDialog'),form=document.getElementById('chorusForm');
 if(!dialog||!form)return;
 const byId=id=>document.getElementById(id);
 const head=dialog.querySelector('.dialog-head h2');
 const tabs=document.createElement('nav');tabs.className='v52-editor-tabs';tabs.setAttribute('aria-label','Etapa da edição');
 tabs.innerHTML='<button type="button" data-v52-tab="refrain">♫ Refrão</button><button type="button" data-v52-tab="trim">✂ Início e fim</button><button type="button" data-v52-tab="transition">⇄ Transição e fades</button>';
 byId('chorusTrackInfo').after(tabs);
 const info=document.createElement('p');info.className='v52-edit-scope';tabs.before(info);
 const trackRow=byId('chorusStart')?.closest('.form-row');
 const refrainButtons=byId('chorusListenOriginal')?.closest('.audio-edit-buttons');
 const saveRefrain=form.querySelector('button[type="submit"]')?.closest('.inline');
 const autoButton=byId('chorusAuto');
 const audioMarks=byId('chorusAudioIn')?.closest('.chorus-audio-marks');
 const segueMarks=byId('chorusSegueAt')?.closest('.chorus-audio-marks');
 const transition=dialog.querySelector('.v50-transitions');
 const modeBar=dialog.querySelector('.chorus-marker-modes');
 const extraButtons=dialog.querySelector('.chorus-extra-buttons');
 const batchPanel=dialog.querySelector('.v50-advanced');
 const batch=byId('v48BatchSongs')?.closest('.v48-edit-extras');
 const settingsCard=document.querySelector('.chorus-settings');
 if(batch&&settingsCard){
  const panel=document.createElement('article');panel.className='panel v52-batch-settings';
  panel.innerHTML='<div class="panel-head"><div><span class="eyebrow">AJUSTES GERAIS</span><h2>Transições para várias músicas</h2></div></div><p class="muted">Defina o padrão para o acervo ou aplique uma alteração em lote. A edição individual é feita pelo clique direito na música.</p>';
  panel.append(batch);settingsCard.after(panel);
  batchPanel?.remove();
  // The legacy editor previously populated this list only on editor clicks.
  panel.addEventListener('pointerenter',()=>{
   const list=byId('v48BatchSongs');if(!list||list.options.length)return;
   for(const t of state?.tracks||[])if(t.kind==='music')list.add(new Option(t.title,t.id));
  });
 }
 const off=(element,disabled)=>element?.classList.toggle('v52-tab-off',disabled);
 function setTab(tab){
  dialog.dataset.editorTab=tab;
  for(const button of tabs.querySelectorAll('button')){
   const active=button.dataset.v52Tab===tab;button.classList.toggle('active',active);button.setAttribute('aria-pressed',String(active));
  }
  const refrain=tab==='refrain',trim=tab==='trim',trans=tab==='transition';
  off(trackRow,!refrain);off(refrainButtons,!refrain);off(autoButton,!refrain);
  off(saveRefrain,!refrain);off(byId('chorusStatus'),!refrain);
  off(audioMarks,!trim);off(segueMarks,!trans);off(transition,!trans);
  off(extraButtons,!refrain&&!trim);off(modeBar,true);
  byId('chorusModeRefrain')?.click?.();
  if(trim)byId('chorusModeAudio')?.click?.();
  if(trans)byId('chorusModeSegue')?.click?.();
  window.ChorusWaveform?.redraw();
 }
 tabs.addEventListener('click',event=>{const button=event.target.closest('[data-v52-tab]');if(button)setTab(button.dataset.v52Tab)});
 const originalTitle=head?.textContent||'';
 dialog.addEventListener('catarina:production-open',()=>{
  const t=track(byId('chorusTrack').value),individual=dialog.dataset.editorContext==='individual';
  if(head)head.textContent=individual?'Editar áudio selecionado':originalTitle;
  info.textContent=individual?`Edição individual: ${t?.artist?t.artist+' — ':''}${t?.title||'arquivo não localizado'}. Somente este áudio será alterado.`:'Edição do acervo: escolha o áudio acima. Para alterar várias músicas, use Ajustes gerais.';
  byId('chorusTrack').closest('label')?.classList.toggle('v52-locked-selection',individual);
  tabs.querySelector('[data-v52-tab="refrain"]').disabled=t?.kind!=='music';
  setTab(t?.kind==='music'?'refrain':'trim');
 });
 byId('chorusTrack').addEventListener('change',()=>{
  const t=track(byId('chorusTrack').value);
  tabs.querySelector('[data-v52-tab="refrain"]').disabled=t?.kind!=='music';
  if(t?.kind!=='music'&&dialog.dataset.editorTab==='refrain')setTab('trim');
 });
 const openSettings=byId('openChorusEditor');if(openSettings)openSettings.textContent='Abrir editor de 1 áudio';
})();
