'use strict';
// A preview never moves, removes or starts the programmed entry. It uses the
// existing isolated cue bus, distinct from the official playout channel.
async function previewQueueClock(){
 await engine.ensure();
 const t=await prepareClockTrack();
 try{
  await engine.router.start('cue',state.settings);
  engine.stopPreview('interrompido');
  engine.previewTrack=t;
  await engine.previewSegment.prepare(t,t.mediaURL);
  if(engine.previewTrack!==t)return;
  await engine.preview.play();
  if(engine.previewTrack!==t)return;
  await engine.event('inicio',t,'pre-escuta','HC · somente na pré-escuta');
  engine.updateUI();
 }catch(e){
  if(engine.previewTrack===t)engine.stopPreview('erro');else if(t.objectURL)URL.revokeObjectURL(t.mediaURL);
  throw e;
 }
}
async function previewProgramEntry(en){
 if(!en)throw new Error('Este item saiu da programação.');
 const id=en.selectedTrackId||en.trackId;
 if(id==='@PAUSA'||id.startsWith('@LEITURA:'))throw new Error('Leitura/PAUSA não é um áudio. Use Ver texto para leitura ao vivo.');
 if(id==='@HC'){await previewQueueClock();return}
 if(id.startsWith('@TTS:')||id.startsWith('@SMART:')){
  // Previewing a live TTS command deliberately prepares it now; on-air
  // execution rechecks freshness and the selected voice before taking it.
  const reply=await api('speech-command/prepare',{entryId:en.id,at:new Date().toISOString()});
  if(!state.queue.some(q=>q.id===en.id))throw new Error('O comando saiu da fila durante a geração.');
  await refresh();
  await engine.playPreview(reply.track.id);
  toast('Locução preparada e tocando somente na pré-escuta.');
  return;
 }
 if(id.startsWith('@'))throw new Error('Este item é uma seleção automática: o arquivo é escolhido quando chegar sua vez.');
 if(!track(id))throw new Error('O áudio não está mais cadastrado.');
 await engine.playPreview(id);
}
// Future TXT rows are real resolved audio choices in the 24h playlist.
// They are not yet entries in state.queue, so a normal queue-cue lookup
// cannot find them. Audition the selected media directly on the cue bus.
function plannedCueTrack(button){
 const parts=String(button.dataset.planCue||'').split(':').map(Number);
 const [blockIndex,position]=parts;
 if(parts.length!==2||!Number.isInteger(blockIndex)||!Number.isInteger(position)||blockIndex<0||position<0)return null;
 const block=txtPlanWindow?.blocks?.[blockIndex];
 if(!block||!block.trackIds?.[position])return null;
 const resolved=entryTrack({trackId:block.trackIds[position],selectedTrackId:block.chosenTrackIds?.[position]});
 return resolved?.id&&track(resolved.id)||null;
}
async function previewPlannedAudio(button){
 const parts=String(button.dataset.planCue||'').split(':').map(Number);
 const [blockIndex,position]=parts;
 if(parts.length!==2||!Number.isInteger(blockIndex)||!Number.isInteger(position)||blockIndex<0||position<0){
  throw new Error('Posição da playlist inválida. Atualize a grade.');
 }
 const block=txtPlanWindow?.blocks?.[blockIndex];
 const panel=button.closest('.planned-block');
 if(!block||!panel||panel.dataset.planKey!==block.source+'|'+block.at||!block.trackIds?.[position]){
  throw new Error('A programação mudou. Atualize a grade para ouvir este áudio.');
 }
 if(block.disabled||block.removed||Array.isArray(block.playIndices)&&!block.playIndices.includes(position)){
  throw new Error('Este áudio não faz parte da execução ativa do bloco.');
 }
 const ref=block.trackIds[position];
 const chosen=block.chosenTrackIds?.[position];
 const resolved=entryTrack({trackId:ref,selectedTrackId:chosen});
 const media=resolved?.id&&track(resolved.id);
 if(!media?.path||['missing','reading','pause'].includes(media.kind)||String(media.id).startsWith('@')){
  throw new Error('O áudio deste horário ainda não foi definido ou está indisponível para pré-escuta.');
 }
 await engine.playPreview(media.id);
 button.classList?.toggle?.('cue-playing',engine.previewTrack?.id===media.id);
 if('textContent' in button)button.textContent=engine.previewTrack?.id===media.id?'■ Stop':'◖ Ouvir';
}
function cueButtonMediaID(button){
 if(button.dataset.planCue)return plannedCueTrack(button)?.id||'';
 if(button.dataset.playingCue)return button.dataset.playingCue;
 if(button.dataset.playedCue)return button.dataset.playedCue;
 if(button.dataset.queueCue){
  const entry=visibleQueueEntries().find(item=>item.id===button.dataset.queueCue);
  return entry&&entryTrack(entry)?.id||'';
 }
 return '';
}
function syncCueButtons(){
 if(typeof engine==='undefined'||!engine)return;
 const active=engine.previewTrack?.id||'';
 document.querySelectorAll('[data-queue-cue],[data-playing-cue],[data-played-cue],[data-plan-cue]').forEach(button=>{
  const id=cueButtonMediaID(button),playing=!!active&&id===active;
  button.classList.toggle('cue-playing',playing);
  button.textContent=playing?'■ Stop':'◖ Ouvir';
  button.title=playing?'Parar esta pré-escuta':'Ouvir na saída PRÉ-ESCUTA sem alterar o AR';
 });
}
if(typeof setInterval==='function')setInterval(syncCueButtons,250);

document.addEventListener('click',async e=>{
 const b=e.target.closest?.('button');if(!b)return;
 try{
  if(b.id==='queueCueStop'){engine.stopPreview();return}
  if(b.dataset.playedCue){await busy(b,()=>engine.playPreview(b.dataset.playedCue));return}
  if(b.dataset.playingCue){await busy(b,()=>engine.playPreview(b.dataset.playingCue));return}
  if(b.dataset.planCue){await busy(b,()=>previewPlannedAudio(b));return}
  if(b.dataset.queueCue){
   const en=visibleQueueEntries().find(q=>q.id===b.dataset.queueCue);
   await busy(b,()=>previewProgramEntry(en));
  }
 }catch(error){toast(error.message,true)}
 finally{syncCueButtons()}
});
