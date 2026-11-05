'use strict';
// Radio Catarina production tools: UI only, no source MP3 is rewritten.
(function installProductionV48(){
 const $id=id=>document.getElementById(id),clamp=(n,a,b)=>Math.max(a,Math.min(b,n));
 document.querySelector('.pilot-badge')?.remove(); // Only the visual pilot label.
 if($id('setCrossfade'))$id('setCrossfade').max='15';
 const readingHelp=document.querySelector('#readingEditorDialog p.muted');
 if(readingHelp)readingHelp.textContent='O programa salva em LEITURA/CODIGO.txt, ao lado do executável. O mesmo arquivo pode ser alterado no Bloco de Notas. Ao chegar à grade, a janela flutuante abre para o locutor.';

 function windows(id){
  const dialog=$id(id),head=dialog?.querySelector(id==='liveReadingDialog'?'.live-reading-header':'.dialog-head');
  if(!dialog||!head)return;
  const actions=document.createElement('div');actions.className='production-window-actions';
  actions.innerHTML='<button type="button" data-prod-window="min" title="Minimizar sem fechar" aria-label="Minimizar janela">—</button><button type="button" data-prod-window="max" title="Maximizar ou restaurar" aria-label="Maximizar ou restaurar janela">□</button>';
  const close=head.querySelector('[data-close]');if(close)head.insertBefore(actions,close);else head.append(actions);
  actions.addEventListener('click',e=>{
   const button=e.target.closest('[data-prod-window]');if(!button)return;
   if(button.dataset.prodWindow==='min'){
    dialog.classList.toggle('production-minimized');dialog.classList.remove('production-maximized');
    button.textContent=dialog.classList.contains('production-minimized')?'▢':'—';
    button.title=dialog.classList.contains('production-minimized')?'Restaurar janela':'Minimizar sem fechar';
   }else{
    dialog.classList.remove('production-minimized');actions.querySelector('[data-prod-window="min"]').textContent='—';
    dialog.classList.toggle('production-maximized');button.textContent=dialog.classList.contains('production-maximized')?'❐':'□';
    window.ChorusWaveform?.redraw();
   }
  });
  if(id==='liveReadingDialog'){
   const closeButton=document.createElement('button');closeButton.type='button';closeButton.textContent='×';closeButton.title='Ocultar janela (a grade continua aguardando a leitura)';closeButton.setAttribute('aria-label','Ocultar janela de leitura');actions.append(closeButton);
   closeButton.addEventListener('click',()=>{dialog.classList.add('production-minimized');actions.querySelector('[data-prod-window="min"]').textContent='▢'});
   let move=null;
   head.addEventListener('pointerdown',e=>{
    if(e.button!==0||e.target.closest('button,input,select'))return;
    const rect=dialog.getBoundingClientRect();dialog.style.margin='0';dialog.style.left=rect.left+'px';dialog.style.top=rect.top+'px';dialog.style.right='auto';dialog.style.bottom='auto';
    move={pointer:e.pointerId,x:e.clientX,y:e.clientY,left:rect.left,top:rect.top};head.setPointerCapture(e.pointerId);e.preventDefault();
   });
   head.addEventListener('pointermove',e=>{if(!move||e.pointerId!==move.pointer||dialog.classList.contains('production-maximized')||dialog.classList.contains('production-minimized'))return;dialog.style.left=clamp(move.left+e.clientX-move.x,0,Math.max(0,innerWidth-dialog.offsetWidth))+'px';dialog.style.top=clamp(move.top+e.clientY-move.y,0,Math.max(0,innerHeight-58))+'px'});
   head.addEventListener('pointerup',()=>move=null);head.addEventListener('pointercancel',()=>move=null);
  }
 }
 for(const id of ['editDialog','chorusDialog','liveReadingDialog'])windows(id);

 // Separate the end-of-file marker, segue point and per-song overlap.
 const editPanel=document.querySelector('#editDialog .audio-edit-panel');
 if(editPanel){
  const extra=document.createElement('section');extra.className='v48-edit-extras';extra.innerHTML=`
   <h3>TRANSIÇÕES · pontos independentes de IN, OUT e REFRÃO</h3>
   <label>Sobreposição individual antes do OUT (segundos; vazio = usar padrão musical)<input id="editTransitionSeconds" type="number" min="0" max="15" step="0.1" placeholder="Padrão geral"></label>
   <small>A marca SEGUE, quando preenchida acima, determina o instante exato da entrada. A sobreposição individual controla a duração do crossfade com a próxima música.</small>
   <div class="v48-options"><label>Padrão musical para todos os áudios sem ajuste próprio<input id="v48GlobalCrossfade" type="number" min="0" max="15" step="0.1" value="5"></label><button id="v48SaveGlobal" type="button">Salvar padrão geral</button></div>
   <div class="v48-options"><label>Em lote — segundos<input id="v48BatchSeconds" type="number" min="0" max="15" step="0.1" value="5"></label><label>Aplicação<select id="v48BatchScope"><option value="all">Todas as músicas</option><option value="selected">Apenas as selecionadas abaixo</option></select></label></div>
   <label>Músicas para edição em lote (Ctrl + clique para várias)<select id="v48BatchSongs" multiple size="4"></select></label>
   <label class="check-row"><input type="checkbox" id="v48BatchReplace"> Substituir também os ajustes individuais existentes (opcional)</label>
   <button type="button" id="v48ApplyBatch">Aplicar transição em lote</button><small id="v48BatchStatus" role="status">As configurações individuais têm prioridade sobre o padrão geral.</small>`;
  const follow=editPanel.querySelector('.broadcast-marker-row');if(follow)follow.after(extra);else editPanel.append(extra);
  const songs=$id('v48BatchSongs');
  function batchList(){const chosen=new Set([...songs.selectedOptions].map(o=>o.value));songs.replaceChildren();for(const t of state?.tracks||[]){if(t.kind!=='music')continue;const o=new Option(t.title,t.id);o.selected=chosen.has(t.id);songs.append(o)}if(state?.settings?.transitions?.music)$id('v48GlobalCrossfade').value=state.settings.transitions.music.crossfade}
  $id('editDialog').addEventListener('click',batchList,{once:false});
  $id('chorusDialog')?.addEventListener('click',batchList);
  $id('v48SaveGlobal').addEventListener('click',async()=>{try{
   const seconds=Number($id('v48GlobalCrossfade').value);if(!Number.isFinite(seconds)||seconds<0||seconds>15)throw Error('Use um valor entre 0 e 15 segundos.');
   const transitions=structuredClone(state.settings.transitions);transitions.music.crossfade=seconds;
   await change('settings',{...state.settings,transitions,crossfade:seconds});if($id('setCrossfade'))$id('setCrossfade').value=seconds;const musicCrossfade=document.querySelector('[data-transition-kind="music"] [data-transition-field="crossfade"]');if(musicCrossfade)musicCrossfade.value=seconds;$id('v48BatchStatus').textContent='Padrão musical salvo: '+seconds+' s. Ajustes individuais preservados.';
  }catch(e){toast(e.message,true)}});
  $id('v48ApplyBatch').addEventListener('click',async()=>{const button=$id('v48ApplyBatch');try{
   const seconds=Number($id('v48BatchSeconds').value),all=$id('v48BatchScope').value==='all',ids=[...songs.selectedOptions].map(o=>o.value),replace=$id('v48BatchReplace').checked;
   if(!Number.isFinite(seconds)||seconds<0||seconds>15||(!all&&!ids.length))throw Error('Escolha músicas e um valor entre 0 e 15 segundos.');
   if(all&&replace&&!await appConfirm('Substituir os ajustes individuais de todas as músicas?',{title:'Ajustes de músicas',confirmLabel:'Substituir ajustes'}))return;
   button.disabled=true;const result=await api('transition-batch',{seconds,all,trackIds:ids,replace});await refresh();
   $id('v48BatchStatus').textContent=result.updated+' música(s) atualizada(s) para '+seconds+' s. Arquivos MP3 originais preservados.';
  }catch(e){toast(e.message,true)}finally{button.disabled=false}});
  editPanel.querySelector('#editAudioStatus')?.insertAdjacentHTML('afterend','<small>Para editar o carimbo, escolha uma vinheta da pasta CARIMBOS no campo abaixo.</small>');
 }

 // The automatic stamp is optional. A song's own carimbo always wins.
 const form=$id('settingsForm');
 if(form){
  const panel=document.createElement('section');panel.className='v48-production-settings';panel.innerHTML=`
   <h3>CARIMBOS · Vinhetas durante a música</h3>
   <p id="v48StampFolder">Coloque os MP3 em CARIMBOS ao lado do executável. Para a voz de um artista, use ARTISTA - FRASE.mp3.</p>
   <div class="form-row"><label>Carimbo automático<select id="v48StampMode"><option value="off">Desativado</option><option value="fixed">Vinheta fixa</option><option value="random">Aleatório da pasta CARIMBOS</option><option value="artist">Voz correspondente ao artista</option></select></label><label>Vinheta fixa<select id="v48StampTrack"></select></label></div>
   <div class="form-row"><label>Início após o IN (segundos)<input id="v48StampAt" type="number" min="0" max="86400" step="0.1" value="15"></label><label>Volume da vinheta (%)<input id="v48StampGain" type="number" min="0" max="200" value="100"></label><label>Volume da música sob a vinheta (%)<input id="v48StampDuck" type="number" min="0" max="100" value="50"></label></div>
   <button type="button" id="v48SaveStamp">Salvar carimbos automáticos</button><p id="v48StampStatus" role="status">O MP3 original nunca será alterado.</p>`;
  form.append(panel);
  function populateStampRules(){if(!state)return;const x=state.settings.stampAutomation||{},selector=$id('v48StampTrack'),picked=x.trackId||selector.value||'';selector.replaceChildren(new Option('Escolha a vinheta',''));for(const t of state.tracks||[]){if(t.kind==='jingle')selector.add(new Option(t.title,t.id))}selector.value=picked;$id('v48StampMode').value=x.mode||'off';$id('v48StampAt').value=x.at??15;$id('v48StampGain').value=Math.round((x.gain??1)*100);$id('v48StampDuck').value=Math.round((x.duck??.5)*100);
   if(server?.readingFolder){$id('v48StampFolder').textContent='Pasta: '+server.readingFolder.replace(/[\\/]LEITURA$/,'')+'\\CARIMBOS · Voz de artista: ARTISTA - FRASE.mp3';}
  }
  $id('v48StampMode').addEventListener('focus',populateStampRules);$id('v48StampTrack').addEventListener('focus',()=>{const old=$id('v48StampTrack').value;populateStampRules();$id('v48StampTrack').value=old});
  $id('v48SaveStamp').addEventListener('click',async()=>{try{
   const mode=$id('v48StampMode').value,trackId=$id('v48StampTrack').value,at=Number($id('v48StampAt').value),gain=Number($id('v48StampGain').value)/100,duck=Number($id('v48StampDuck').value)/100;
   if(!Number.isFinite(at)||at<0||at>86400||gain<0||gain>2||duck<0||duck>1||(mode==='fixed'&&!trackId))throw Error('Confira o carimbo, o momento e os volumes.');
   await change('settings',{...state.settings,stampAutomation:{mode,trackId,at,gain,duck}});$id('v48StampStatus').textContent='Carimbo automático salvo. Preferências por música têm prioridade.';
  }catch(e){toast(e.message,true)}});
  document.addEventListener('click',e=>{if(e.target.closest('#studioMenuToggle,.sidebar .nav[data-view="settings"]'))setTimeout(populateStampRules,80)});
  setTimeout(populateStampRules,1200);
 }

 window.resolveAutomaticStamp=function(t){
  if(!t||t.kind!=='music'||t.stamp)return t?.stamp||null;
  const r=state?.settings?.stampAutomation||{},mode=r.mode||'off';if(mode==='off')return null;
  const stamps=(state.tracks||[]).filter(x=>x.kind==='jingle'&&x.path&&/[\\/]CARIMBOS[\\/]/i.test(x.path));let selected=null;
  if(mode==='fixed')selected=(state.tracks||[]).find(x=>x.kind==='jingle'&&x.id===r.trackId);
  else if(mode==='random')selected=stamps[Math.floor(Math.random()*stamps.length)];
  else if(mode==='artist'){
   const normalize=x=>String(x||'').normalize('NFD').replace(/[\u0300-\u036f]/g,'').toLocaleLowerCase('pt-BR').trim();
   const artist=normalize(t.artist||t.title.split(' - ')[0]);selected=stamps.find(x=>normalize(x.artist)===artist);
  }
  const length=Math.max(0,Number(t.edit?.out||t.duration||0)-Number(t.edit?.in||0));
  if(!selected||!length||Number(r.at||0)>=length)return null;
  return {trackId:selected.id,at:Number(r.at||0),gain:Number(r.gain??1),duck:Number(r.duck??.5)};
 };
})();
