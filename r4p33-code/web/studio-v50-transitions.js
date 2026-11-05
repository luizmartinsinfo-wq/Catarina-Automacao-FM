'use strict';
// One production window for waveform, trim, refrain and next-audio timing.
// All edits stay as metadata: the original audio files are never rewritten.
(() => {
 const dialog=$('chorusDialog'),form=$('chorusForm'),wave=form?.querySelector('.chorus-wave-panel');
 if(!dialog||!form||!wave)return;
 dialog.classList.add('v50-production-editor');
 const head=dialog.querySelector('.dialog-head');
 head.querySelector('.eyebrow').textContent='EDITOR DE ÁUDIO · ⠿ MOVER JANELA';
 head.querySelector('h2').textContent='Marcações, transições e refrão';
 const selectLabel=$('chorusTrack').closest('label');selectLabel.firstChild.textContent='Áudio a editar';
 const section=document.createElement('section');section.className='v50-transitions';
 section.innerHTML=`<div class="v50-section-head"><strong>⇄ ENTRADA DO PRÓXIMO ÁUDIO</strong><small>Funciona com música, vinheta ou comercial · independente do refrão</small></div>
 <div class="form-row v50-entry-controls">
  <label>Próximo áudio entra quantos segundos ANTES do fim?<input id="v50BeforeEnd" type="number" min="0.01" step="0.01" placeholder="Automático pelo perfil"></label>
  <label>Tempo de mistura/crossfade (segundos)<input id="v50Overlap" type="number" min="0" max="15" step="0.01" placeholder="Padrão do tipo de áudio"></label>
 </div>
 <small>O ponto roxo SEGUE é onde o próximo áudio COMEÇA. O FIM vermelho é onde este áudio TERMINA. Um SEGUE com mistura 0 provoca corte no ponto escolhido. Nos comerciais, o padrão continua sem sobreposição.</small>
 <div class="form-row v50-entry-controls"><label>Fade-in deste áudio (segundos)<input id="v50FadeIn" type="number" min="0" max="20" step="0.01" placeholder="Padrão do tipo"></label><label>Fade-out deste áudio (segundos)<input id="v50FadeOut" type="number" min="0" max="20" step="0.01" placeholder="Padrão do tipo"></label></div>
 <div class="inline v50-actions"><button type="button" class="primary" id="v50SaveAudio">✓ Salvar marcações e transição deste áudio</button><button type="button" id="v50ResetSegue">Restaurar entrada automática</button><button type="button" id="v50ListenTrim">▶ Pré-escutar trecho</button></div>
 <small id="v50SaveStatus" role="status">Edite as linhas vermelhas e roxa no gráfico. Salve tudo aqui em um único comando.</small>`;
 wave.after(section);
 const advanced=document.createElement('details');advanced.className='v50-advanced';
 advanced.innerHTML='<summary>▤ Padrão musical e edição de transições em lote</summary>';
 section.after(advanced);
 const batch=document.querySelector('#editDialog .v48-edit-extras');if(batch)advanced.append(batch);
 const oldEdit=$('editDialog'),oldEditorPanel=oldEdit?.querySelector('.audio-edit-panel');
 const legacySegue=$('editAudioSegue')?.closest('.broadcast-marker-row');
 if(legacySegue){const fades=legacySegue.nextElementSibling,description=fades?.nextElementSibling;legacySegue.hidden=true;if(fades?.querySelector('#editFadeIn'))fades.hidden=true;if(description?.classList.contains('muted'))description.hidden=true}
 if(oldEditorPanel){const shortcut=document.createElement('button');shortcut.type='button';shortcut.id='v50OpenFromEdit';shortcut.textContent='⇄ Abrir forma de onda, SEGUE e transições';shortcut.className='v50-from-editor';oldEditorPanel.append(shortcut)}
 const setting=$('openChorusEditor');if(setting){setting.textContent='⇄ Abrir editor completo de áudio e transições';setting.title='Refrão, IN/OUT, ponto SEGUE, mistura e edição em lote para músicas, vinhetas e comerciais'}
 const settingsCard=document.querySelector('.chorus-settings');if(settingsCard){const intro=settingsCard.querySelector('p');if(intro)intro.textContent='Editor flutuante com forma de onda para marcar início, fim, SEGUE, fades, sobreposição e refrão. Serve também para vinhetas e comerciais. Ajustes em lote disponíveis na mesma janela.'}
 const refrainRow=$('chorusStart').closest('.form-row');
 dialog.addEventListener('catarina:production-open',load);
 $('chorusTrack').addEventListener('change',load);
 function chosen(){return track($('chorusTrack').value)}
 function bounds(){const t=chosen(),start=Number($('chorusAudioIn').value)||0,raw=Number($('chorusAudioOut').value)||0,end=raw||Number(t?.duration)||0;return {start,end,length:end-start}}
 function setStatus(message,isError=false){const el=$('v50SaveStatus');el.textContent=message;el.classList.toggle('v50-error',isError)}
 function updateFromSegue(){const {end,start}=bounds(),segue=Number($('chorusSegueAt').value)||0;$('v50BeforeEnd').value=segue>start&&segue<end?(end-segue).toFixed(2):''}
 function setSegueFromLead(){const field=$('v50BeforeEnd'),raw=field.value.trim(),{start,end,length}=bounds();
  if(raw===''){$('chorusSegueAt').value='0';window.ChorusWaveform?.redraw();return}
  const seconds=Number(raw);if(!Number.isFinite(seconds)||seconds<=0||seconds>=length){setStatus('A antecipação deve ser maior que 0 e menor que a duração do trecho.',true);return}
  $('chorusSegueAt').value=(end-seconds).toFixed(2);
  if($('v50Overlap').value==='')$('v50Overlap').value=Math.min(15,seconds).toFixed(2);
  setStatus('Entrada marcada '+seconds.toFixed(2)+' s antes do fim. Salve para aplicar.');window.ChorusWaveform?.redraw();
 }
 function load(){
  const t=chosen();if(!t)return;
  $('v50Overlap').value=t.edit?.transitionSeconds??'';
  $('v50FadeIn').value=t.edit?.fadeIn??'';$('v50FadeOut').value=t.edit?.fadeOut??'';
  updateFromSegue();setStatus('Marcadores carregados do cadastro. Edite e clique em Salvar marcações e transição.');
  const music=t.kind==='music';dialog.classList.toggle('v50-no-refrain',!music);
  $('chorusModeRefrain').disabled=!music;
  if(!music)window.ChorusWaveform?.setMode('audio');
  const selected=new Set([...$('v48BatchSongs')?.selectedOptions||[]].map(o=>o.value));
  if(batch&&$('v48BatchSongs')){
   const list=$('v48BatchSongs');list.replaceChildren();for(const song of state?.tracks||[]){if(song.kind!=='music')continue;const item=new Option(song.title,song.id);item.selected=selected.has(song.id);list.add(item)}
  }
 }
 function parseOptional(id,max){const raw=$(id).value.trim();if(raw==='')return null;const value=Number(raw);if(!Number.isFinite(value)||value<0||value>max)throw Error('Confira o valor de '+$(id).closest('label').textContent.trim()+'. Use 0 a '+max+' segundos.');return value}
 async function save(){
  const t=chosen();if(!t)throw Error('Escolha um áudio do acervo.');
  const {start,end,length}=bounds(),total=Number(t.duration)||0,rawOut=Number($('chorusAudioOut').value)||0;
  if(!Number.isFinite(start)||start<0||length<.05||rawOut<0||(total>0&&(start>=total||rawOut>total+.001)))throw Error('As marcações INÍCIO/FIM precisam ficar dentro da duração do áudio.');
  const segue=Number($('chorusSegueAt').value)||0,lead=$('v50BeforeEnd').value.trim();
  if(lead!==''&&(!Number.isFinite(Number(lead))||Number(lead)<=0||Number(lead)>=length))throw Error('A entrada antecipada deve ficar dentro da duração do trecho.');
  if(segue>0&&(segue<=start||segue>=end))throw Error('A marca SEGUE deve estar entre o INÍCIO e o FIM.');
  const edit={...(t.edit||{}),gain:t.edit?.gain??1,in:start,out:rawOut,segue,
   transitionSeconds:parseOptional('v50Overlap',15),fadeIn:parseOptional('v50FadeIn',20),fadeOut:parseOptional('v50FadeOut',20)};
  await change('track',{id:t.id,title:t.title,artist:t.artist,kind:t.kind,duration:t.duration,code:t.code,edit});
  window.ChorusWaveform?.syncAudioMarkers(chosen());load();
  setStatus('✓ INÍCIO, FIM, SEGUE, crossfade e fades salvos. Válidos na próxima reprodução; MP3 original preservado.');
 }
 $('v50BeforeEnd').addEventListener('input',setSegueFromLead);
 $('chorusSegueAt').addEventListener('input',updateFromSegue);
 $('chorusAudioIn').addEventListener('input',()=>{if($('v50BeforeEnd').value)setSegueFromLead()});
 $('chorusAudioOut').addEventListener('input',()=>{if($('v50BeforeEnd').value)setSegueFromLead()});
 $('v50SaveAudio').addEventListener('click',async()=>{const button=$('v50SaveAudio');try{button.disabled=true;await save()}catch(error){setStatus(error.message,true);toast(error.message,true)}finally{button.disabled=false}});
 $('v50ResetSegue').addEventListener('click',()=>{$('v50BeforeEnd').value='';$('chorusSegueAt').value='0';$('v50Overlap').value='';setStatus('Entrada automática pelo perfil de áudio. Clique em Salvar para aplicar.');window.ChorusWaveform?.redraw()});
 $('v50ListenTrim').addEventListener('click',async()=>{try{const t=chosen();if(!t)throw Error('Escolha um áudio.');const {start,end}=bounds();await engine.playPreview(t.id,{edit:{gain:t.edit?.gain??1,in:start,out:Number($('chorusAudioOut').value)||0}});setStatus('Pré-escuta do trecho selecionado.')}catch(e){setStatus(e.message,true)}});
 $('v50OpenFromEdit')?.addEventListener('click',()=>{const id=$('editId').value;oldEdit.close();window.catarinaOpenChorusForTrack(id)});
 // The old separate save buttons remain in the DOM for compatibility, but
 // are hidden to avoid two competing transition-saving workflows.
 $('chorusSaveSegue').hidden=true;$('chorusSaveAudioMarks').hidden=true;
 window.catarinaTransitionEditor={load,save,bounds};
})();
