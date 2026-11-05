'use strict';
// Broadcast markers and the dedicated chorus editor. Original media files are not modified.
(function installBroadcastTools(){
 // The single + PAUSA button supports both click and pointer dragging.
 const quickPause=$('queueQuickPause');
 if(quickPause){
  quickPause.draggable=false;delete quickPause.dataset.dragCommand;
  quickPause.title='Clique para inserir após a seleção ou segure e solte na posição desejada da fila';
 }
 const editPanel=document.querySelector('#editDialog .audio-edit-panel');
 if(editPanel){
  const row=document.createElement('div');row.className='form-row broadcast-marker-row';
  row.innerHTML='<label>Marcador SEGUE (segundo absoluto; 0 = automático)<input id="editAudioSegue" type="number" min="0" step="0.01" value="0"></label><button type="button" id="editMarkSegue" title="Use a pré-escuta e marque o início da próxima faixa">⌖ Marcar SEGUE aqui</button>';
  editPanel.querySelector('.audio-edit-timeline')?.before(row);
  const fades=document.createElement('div');fades.className='form-row';
  fades.innerHTML='<label>Fade-in individual (segundos)<input id="editFadeIn" type="number" min="0" max="20" step="0.1" placeholder="Usar ajuste geral"></label><label>Fade-out individual (segundos)<input id="editFadeOut" type="number" min="0" max="20" step="0.1" placeholder="Usar ajuste geral"></label>';
  row.after(fades);
  const info=document.createElement('p');info.className='muted';info.textContent='SEGUE é o instante em que a próxima faixa começa a entrar. Fades vazios herdam os ajustes gerais. Todos os marcadores são por áudio.';fades.after(info);
 }
 const cross=$('setCrossfade');if(cross){cross.max='15';cross.closest('label').firstChild.textContent='Sobreposição / transição entre áudios (segundos)';
  const row=document.createElement('div');row.className='form-row';row.innerHTML='<label>Fade-in padrão (segundos)<input id="setFadeIn" type="number" min="0" max="20" step="0.1" required></label><label>Fade-out padrão (segundos)<input id="setFadeOut" type="number" min="0" max="20" step="0.1" required></label>';
  cross.closest('label').after(row);
  const note=document.createElement('small');note.textContent='Vale para músicas, vinhetas, comerciais, locuções gravadas e TTS. Os tempos individuais, quando preenchidos no editor de áudio, têm prioridade.';row.after(note);
 }
 for(const node of document.querySelectorAll('#routingForm p, #editDialog #editAudioStatus')){
  if(/exclusiv|diferent|separad/i.test(node.textContent)){node.textContent='As saídas podem ser iguais ou diferentes. Se a PRÉ-ESCUTA usar a saída OFICIAL, o áudio ouvido na pré-escuta também poderá ir ao ar.'}
 }
 const shelf=document.querySelector('#studioCommandsPane .command-shelf');
 if(shelf){
  const pause=document.createElement('div');pause.className='pause-shelf-tile';pause.draggable=true;pause.tabIndex=0;pause.dataset.dragCommand='@PAUSA';pause.title='Arraste diretamente para a posição escolhida na fila ou dê 2 cliques para inserir após a seleção';pause.innerHTML='<b>⠿ PAUSA · ARRASTE PARA A FILA</b><small>Solte antes ou depois de qualquer áudio</small>';shelf.querySelector('#speechCommandShelf')?.before(pause);
  const button=document.createElement('button');button.type='button';button.id='addChorus';button.draggable=true;button.dataset.dragCommand='@REFRAO';button.title='2 cliques ou arraste: toca um trecho da próxima música na programação';button.innerHTML='<b>♫ REFRÃO · PRÓXIMA MÚSICA</b><small>Executa somente o trecho salvo ou detectado</small>';shelf.querySelector('#speechCommandShelf')?.before(button)
 }
 const settings=document.querySelector('#view-settings .settings-grid');
 if(settings){
  const card=document.createElement('article');card.className='panel chorus-settings';
  card.innerHTML='<div class="panel-head"><div><span class="eyebrow">FERRAMENTA DE PRODUÇÃO</span><h2>Editor de refrões</h2></div></div><p>Marque o início e o fim na forma de onda, ou gere sugestões automáticas dos trechos mais repetidos da música. Para chamadas TTS, coloque <code>@REFRAO</code> depois da locução e antes da música.</p><div class="form-row"><label>Duração padrão (segundos)<input id="chorusDefaultSeconds" type="number" min="3" max="90" step="1" value="20"></label><button type="button" id="saveChorusDefault">Salvar duração padrão</button></div><div class="inline"><button type="button" class="primary" id="openChorusEditor">♫ Abrir editor flutuante</button><button type="button" id="chorusBatch">✦ Detectar para músicas ainda sem refrão</button></div><small id="chorusBatchStatus" role="status">Detecção automática por análise de repetição musical. Não utiliza modelo de IA treinado; sugestões precisam ser conferidas antes de ir ao ar.</small>';
  settings.before(card);
 }
 const dialog=document.createElement('dialog');dialog.id='chorusDialog';dialog.className='wide-dialog';
 dialog.innerHTML='<form id="chorusForm" class="form-stack"><div class="dialog-head chorus-drag-title" title="Arraste esta barra para mover a janela"><div><span class="eyebrow">EDITOR DE REFRÕES · ⠿ MOVER JANELA</span><h2>Trecho para a chamada</h2></div><button type="button" data-close="chorusDialog" aria-label="Fechar">×</button></div><label>Música cadastrada<select id="chorusTrack" required></select></label><small id="chorusTrackInfo">Escolha uma música do acervo.</small><div class="form-row"><label>Começa aos (segundos)<input id="chorusStart" type="number" min="0" step="0.01" value="0" required></label><label>Duração do refrão (segundos)<input id="chorusLength" type="number" min="3" max="90" step="0.1" value="20" required></label></div><div class="audio-edit-buttons"><button type="button" id="chorusListenOriginal">▶ Ouvir música</button><button type="button" id="chorusMarkStart">⌖ Marcar início aqui</button><button type="button" id="chorusListenClip">♫ Ouvir refrão</button><button type="button" id="chorusStop">■ Parar</button></div><button type="button" id="chorusAuto">✦ Sugerir refrão pela análise musical</button><p class="muted">A análise automática procura padrões musicais repetidos; não é um modelo de IA treinado. Confira a pré-escuta e os marcadores antes de salvar.</p><small id="chorusStatus" role="status" aria-live="polite"></small><div class="inline"><button type="submit" class="primary">Salvar este refrão</button><button type="button" id="chorusClear">Remover marcação desta música</button></div></form>';
 dialog.querySelector('button[type="submit"]').textContent='Salvar refrão (amarelo)';
 document.body.append(dialog);
 let previewSong='';
 const chorusTrack=()=>track($('chorusTrack').value);
 function chorusLimits(){const t=chorusTrack(),length=Number($('chorusLength').value),start=Number($('chorusStart').value),duration=Number(t?.duration)||0;if(!t||t.kind!=='music')throw Error('A marcação de refrão é exclusiva para músicas.');if(!Number.isFinite(start)||!Number.isFinite(length)||start<0||length<3||length>90||(duration>0&&start+length>duration+.05))throw Error('O refrão deve ter entre 3 e 90 segundos e ficar dentro da duração da música.');return {t,start,length}}
 function chorusMessage(msg){$('chorusStatus').textContent=msg}
 function loadChorusSong(){const t=chorusTrack();const n=Math.min(90,Math.max(3,Number(state?.settings?.chorusSeconds)||20));$('chorusStart').value=t?.chorus?.start??(t?.duration?Math.max(0,Math.round((t.duration-n)*.55)):0);$('chorusLength').value=t?.chorus?.length??Math.min(n,Math.max(3,Number(t?.duration)||n));$('chorusTrackInfo').textContent=t?`${t.code||''} · ${t.artist||'Sem artista'} · duração ${duration(t.duration)}${t.chorus?' · refrão salvo':''}`:'Nenhum áudio cadastrado.';chorusMessage(t?.kind!=='music'?'Use início, fim e transições; refrão é exclusivo de música.':t?.chorus?'Esta música já tem um refrão salvo.':'Ajuste o ponto manualmente ou detecte automaticamente.');const music=t?.kind==='music';for(const id of ['chorusStart','chorusLength','chorusListenClip','chorusMarkStart','chorusAuto','chorusClear'])$(id).disabled=!music;dialog.querySelector('button[type="submit"]').disabled=!music;window.ChorusWaveform?.syncAudioMarkers(t)}
 function openChorus(requestedId=null){
  const songs=state?.tracks?.filter(t=>['music','commercial','voice','news'].includes(t.kind))||[];
  const previous=$('chorusTrack').value;
  const selected=requestedId===null?previous:requestedId;
  if(requestedId!==null&&!songs.some(t=>t.id===requestedId))throw Error('O áudio selecionado não está mais na biblioteca.');
  $('chorusTrack').innerHTML='<option value="">Selecione o áudio…</option>'+songs.map(t=>`<option value="${esc(t.id)}">${esc(kinds[t.kind]||t.kind)} · ${esc(t.code||'')} · ${esc(t.title)}</option>`).join('');
  $('chorusTrack').value=songs.some(t=>t.id===selected)?selected:(requestedId===null?songs[0]?.id||'':'');
  dialog.dataset.editorContext=requestedId===null?'settings':'individual';
  $('chorusTrack').disabled=requestedId!==null;
  loadChorusSong();if(!dialog.open)dialog.show();
  dialog.dispatchEvent(new Event('catarina:production-open'));
  window.ChorusWaveform?.loadSelected();
 }
 window.catarinaOpenChorusForTrack=id=>{
  const chosen=track(id);
  if(!chosen||!['music','jingle','commercial','voice','news'].includes(chosen.kind))throw new Error('Escolha um áudio reproduzível para editar as marcações.');
  if(chosen.kind==='jingle'){
   if(typeof window.catarinaOpenJingleEditor!=='function')throw new Error('Editor de vinhetas indisponível.');
   window.catarinaOpenJingleEditor(id);return;
  }
  openChorus(id);
 };
 async function chorusPlay(clip){const t=chorusTrack();if(!t)throw Error('Escolha uma música.');let override={edit:{gain:1,in:0,out:0}};if(clip){const {start,length}=chorusLimits();override={edit:{gain:trackGain(t),in:start,out:start+length}}}previewSong=t.id;await engine.playPreview(t.id,override);chorusMessage(clip?'Ouvindo o trecho selecionado.':'Ouvindo o original. Clique em Marcar início no ponto desejado.')}
 async function saveChorus(clear=false){const t=chorusTrack();if(!t)throw Error('Escolha uma música.');const data=clear?{clearChorus:true}:({chorus:((({start,length})=>({start,length}))(chorusLimits()))});await change('track',{id:t.id,title:t.title,artist:t.artist,kind:t.kind,duration:t.duration,code:t.code,...data});openChorus(dialog.dataset.editorContext==='individual'?t.id:null);chorusMessage(clear?'Refrão removido.':'Refrão salvo. O comando @REFRAO já poderá reproduzi-lo.')}
 async function automaticChorus(){const t=chorusTrack();if(!t)throw Error('Escolha uma música.');if(engine.mode==='playing')throw Error('Para proteger o áudio OFICIAL, faça a análise com a programação parada.');chorusMessage('Analisando repetições musicais…');await new Promise(r=>setTimeout(r,20));const seconds=Math.max(3,Math.min(90,Number($('chorusLength').value)||20));const suggestion=await window.ChorusWaveform.suggest(t,seconds);$('chorusStart').value=suggestion.start.toFixed(2);$('chorusLength').value=suggestion.length.toFixed(1);window.ChorusWaveform.redraw();chorusMessage((suggestion.confidence<.40?'Análise com baixa confiança: ':'Sugestão encontrada: ')+ 'ouça e ajuste o trecho antes de salvar.')}
 let chorusBatchCancelled=false,chorusBatchRunning=false;
 async function batchChorus(){
  if(chorusBatchRunning){chorusBatchCancelled=true;return}
  if(engine.mode==='playing')throw Error('Pare a programação antes de processar refrões em lote, para não sobrecarregar o áudio OFICIAL.');
  const songs=(state?.tracks||[]).filter(t=>t.kind==='music'&&!t.chorus&&Number(t.duration)>=4);
  if(!songs.length){$('chorusBatchStatus').textContent='Todas as músicas com duração conhecida já possuem refrão.';return}
  if(!await appConfirm(`Analisar ${songs.length} música(s) e salvar sugestões automáticas? Os arquivos originais não serão alterados.`,{title:'Análise automática de refrões',confirmLabel:'Iniciar análise'}))return;
  chorusBatchRunning=true;chorusBatchCancelled=false;
  let success=0,failed=0,uncertain=0;
  const button=$('chorusBatch');button.textContent='■ Cancelar análise';
  try{
   for(const t of songs){
    if(chorusBatchCancelled||engine.mode==='playing'){chorusBatchCancelled=true;break}
    const n=success+failed+uncertain+1;
    $('chorusBatchStatus').textContent=`Analisando ${n} / ${songs.length}: ${t.title}…`;
    try{
     const suggestion=await window.ChorusWaveform.suggest(t,Math.min(Number(state.settings.chorusSeconds)||20,t.duration-1));
     if(chorusBatchCancelled||engine.mode==='playing'){chorusBatchCancelled=true;break}
     if(suggestion.confidence<.40){uncertain++;continue}
     await api('track',{id:t.id,title:t.title,artist:t.artist,kind:t.kind,duration:t.duration,code:t.code,chorus:{start:suggestion.start,length:suggestion.length}});
     success++;
    }catch(error){failed++;console.warn('Refrão não analisado:',t.code||t.title,error)}
    finally{window.ChorusWaveform.release();await new Promise(r=>setTimeout(r,0))}
   }
   await refresh();
   $('chorusBatchStatus').textContent=`${success} sugestões salvas; ${uncertain} sem repetição confiável (marque manualmente); ${failed} não analisadas${chorusBatchCancelled?' · interrompido':''}. Confira antes de ir ao ar.`;
  }finally{chorusBatchRunning=false;window.ChorusWaveform.release();button.textContent='✦ Detectar para músicas ainda sem refrão'}
 }
 document.addEventListener('click',async event=>{
  const b=event.target.closest('button');if(!b)return;
  try{switch(b.id){
   case 'openChorusEditor':openChorus();break;
   case 'saveChorusDefault':{const value=Number($('chorusDefaultSeconds').value);if(!Number.isFinite(value)||value<3||value>90)throw Error('Escolha de 3 a 90 segundos.');await change('settings',{...state.settings,chorusSeconds:value});toast('Duração padrão dos refrões salva.');break}
   case 'chorusListenOriginal':await chorusPlay(false);break;
   case 'chorusListenClip':await chorusPlay(true);break;
   case 'chorusStop':engine.stopPreview();break;
   case 'chorusMarkStart':{if(engine.previewTrack?.id!==previewSong||previewSong!==$('chorusTrack').value)throw Error('Toque a música antes de marcar o ponto.');$('chorusStart').value=engine.preview.currentTime.toFixed(2);chorusMessage('Início marcado na posição da pré-escuta.');break}
   case 'chorusAuto':await busy(b,automaticChorus);break;
   case 'chorusBatch':await batchChorus();break;
   case 'chorusClear':await saveChorus(true);break;
   case 'ttsChorusQueue':if(!ttsGenerated)throw Error('Gere a locução TTS primeiro.');await insertQueueReferences([ttsGenerated.id,'@REFRAO']);toast('TTS + REFRÃO inseridos. Coloque a música anunciada imediatamente em seguida.');break;
  }}catch(error){chorusMessage(error.message);toast(error.message,true)}
 });
 $('chorusTrack').addEventListener('change',loadChorusSong);
 $('chorusForm').addEventListener('submit',async e=>{e.preventDefault();try{await busy(e.submitter,()=>saveChorus(false))}catch(error){chorusMessage(error.message);toast(error.message,true)}});
 dialog.addEventListener('close',()=>{if(previewSong===engine.previewTrack?.id)engine.stopPreview();previewSong='' });
 // Queue rows are fully regenerated; keep the live REFRÃO duration up to date.
 // PAUSA rows are already draggable through the shared queue drag-and-drop.
 const previousRender=renderProgramQueue;
 renderProgramQueue=function(){COMMANDS['@REFRAO'].duration=Number(state?.settings?.chorusSeconds)||20;previousRender()};
 const originalSettings=renderSettings;
 renderSettings=function(){originalSettings();$('chorusDefaultSeconds').value=Number(state.settings.chorusSeconds)||20};
 const ttsResult=$('ttsResult');new MutationObserver(()=>{if(ttsResult.hidden||!ttsResult.querySelector('#ttsQueue')||ttsResult.querySelector('#ttsChorusQueue'))return;const button=document.createElement('button');button.type='button';button.id='ttsChorusQueue';button.textContent='＋ TTS + refrão na fila';button.title='Insere a locução gerada e depois @REFRAO; coloque a música anunciada logo após';ttsResult.querySelector('#ttsQueue').after(button)}).observe(ttsResult,{childList:true});
})();
