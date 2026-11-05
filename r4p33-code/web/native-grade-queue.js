/* v0.72: block-aware, read-only rehearsal of the actual queue. */
(()=>{
 'use strict';
 const panel=document.querySelector('.native-grade-rehearsal');
 if(!panel)return;
 const region=document.createElement('div');
 region.className='form-stack';
 region.innerHTML=`<hr><h3>Ensaio com a lista real da programação</h3>
 <p class="muted">Lê a grade atual sem removê-la ou alterar o PLAY. Inicia no item escolhido e prepara até 8 áudios consecutivos em ordem. Este laboratório carrega os MP3 em memória; use sequências curtas. Para antes de PAUSA, leitura manual, comando dinâmico ou item sem MP3.</p>
 <label>Começar no item da grade<select id="nativeQueueStart"></select></label>
 <label>Ir direto ao início de um bloco<select id="nativeQueueBlock"></select></label>
 <label><input type="checkbox" id="nativeQueueOnlyBlock" checked> Parar no final do bloco selecionado</label>
 <label><input type="checkbox" id="nativeQueueUseProfile" checked> Usar o crossfade musical configurado nos Ajustes</label>
 <label>Quantidade máxima de áudios<select id="nativeQueueLimit"><option value="3">3 áudios</option><option value="5" selected>5 áudios</option><option value="8">8 áudios (teste com arquivos curtos)</option></select></label>
 <div class="inline"><button type="button" id="nativeQueueRefresh">Reler programação</button><button type="button" id="nativeQueuePlay">▶ Ensaiar trecho da grade</button></div>
 <div class="inline"><button type="button" id="nativeQueuePause">⏸ Pausar ensaio</button><button type="button" id="nativeQueueResume">▶ Retomar do ponto</button></div>
 <small class="muted" id="nativeQueueResult">A lista da grade será exibida aqui.</small>`;
 panel.querySelector('.form-stack')?.append(region);
 const $=id=>document.getElementById(id);
 const esc=s=>String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
 const result=s=>{$('nativeQueueResult').textContent=s};
 const playable=entry=>{
  if(!entry||String(entry.trackId||'').startsWith('@PAUSA'))return null;
  const t=entryTrack(entry);
  if(!t?.id||!t.path||!/\.(mp3|wav)$/i.test(t.path)||t.kind==='reading'||t.kind==='missing'||t.kind==='pause'||t.edit)return null;
  // Do not resolve arbitrary commands, virtual folders, TTS or dynamic media.
  if(!(state.tracks||[]).some(candidate=>candidate.id===t.id))return null;
  return t;
 };
 const label=(entry,i)=>{
  const t=entryTrack(entry);
  const name=t?.title||entry.trackId||'Item não identificado';
  const block=entry.blockName|| (entry.blockKind==='commercial'?'Comercial':entry.blockKind==='musical'?'Musical':'Avulso');
  return `${i+1}. [${block}] ${name}${playable(entry)?'':' (parada/sem MP3 nativo)'}`;
 };
 const keyFor=(entry,i)=>entry.blockId||`avulso-${i}`;
 const refresh=()=>{
  const previous=$('nativeQueueStart').value;
  const entries=state?.queue||[];
  $('nativeQueueStart').innerHTML=entries.slice(0,120).map((entry,i)=>`<option value="${i}">${esc(label(entry,i))}</option>`).join('');
  if(entries[Number(previous)]&&previous!=='')$('nativeQueueStart').value=previous;
  const blockIndexes=[];
  for(let i=0;i<entries.length&&i<120;i++){
   if(i===0||keyFor(entries[i],i)!==keyFor(entries[i-1],i-1))blockIndexes.push(i);
  }
  $('nativeQueueBlock').innerHTML=blockIndexes.map(i=>`<option value="${i}">${esc((entries[i].blockName||entries[i].blockKind||'Avulso')+' · item '+(i+1))}</option>`).join('');
  result(entries.length?`${entries.length} itens na grade; nenhum será retirado durante o ensaio.`:'A grade de teste está vazia. Carregue uma programação primeiro.');
 };
 const secondsFor=(previous,next)=>{
  const profile=Number(state?.settings?.transitions?.music?.crossfade);
  const manual=Number($('nativeGradeFade').value);
  const chosen=$('nativeQueueUseProfile').checked&&Number.isFinite(profile)?profile:manual;
  const fade=Math.min(15,Math.max(0,chosen||0));
  if(previous.track.kind!=='music'||next.track.kind!=='music')return 0;
  if(previous.entry.blockKind!=='musical'||next.entry.blockKind!=='musical')return 0;
  if(!previous.entry.blockId||previous.entry.blockId!==next.entry.blockId)return 0;
  return fade;
 };
 $('nativeQueueBlock').addEventListener('change',()=>{$('nativeQueueStart').value=$('nativeQueueBlock').value});
 $('nativeQueueRefresh').addEventListener('click',refresh);
 $('nativeQueuePlay').addEventListener('click',async()=>{
  $('nativeQueuePlay').disabled=true;
  try{
   const snapshot=[...(state?.queue||[])];
   const start=Number($('nativeQueueStart').value);
   if(!snapshot.length||!snapshot[start])throw Error('Escolha um item válido da grade.');
   const selected=[];
   let stoppedAt='';
   const limit=Number($('nativeQueueLimit').value)||5;
   const firstBlock=keyFor(snapshot[start],start);
   for(let i=start;i<snapshot.length&&selected.length<limit;i++){
    if(i>start&&$('nativeQueueOnlyBlock').checked&&keyFor(snapshot[i],i)!==firstBlock){stoppedAt='Fim do bloco selecionado.';break}
    const t=playable(snapshot[i]);
    if(!t){stoppedAt=`Parada prevista no item ${i+1}: ${entryTrack(snapshot[i])?.title||snapshot[i].trackId||'comando'}.`;break}
    selected.push({entry:snapshot[i],track:t});
   }
   if(!selected.length)throw Error('Este item não pode iniciar um ensaio MP3. Escolha uma música ou comercial cadastrado.');
   const device=Number($('nativeGradeDevice').value);
   if(!device)throw Error('Selecione a placa de saída no Canal 3.');
   await api('native-grade-test',{action:'play',device,trackId:selected[0].track.id});
   const volume=Number($('nativeGradeVolume').value);
   await api('native-grade-test',{action:'volume',volume});
   const programmed=[selected[0].track.title];
   for(let i=1;i<selected.length;i++){
    await api('native-grade-test',{action:'autoqueue',trackId:selected[i].track.id,fadeSec:secondsFor(selected[i-1],selected[i])});
    programmed.push(selected[i].track.title);
   }
   const message=`Ensaio carregado: ${programmed.join(' → ')}.${stoppedAt?' '+stoppedAt:''}`;
   result(message);
   $('nativeGradeStatus').textContent='Reproduzindo cópia da grade. A programação oficial não foi modificada.';
  }catch(e){result('Falha no ensaio da lista: '+e.message)}
  finally{$('nativeQueuePlay').disabled=false}
 });
 for(const [button,action,label] of [
  ['nativeQueuePause','pause','Ensaio pausado sem perder a posição.'],
  ['nativeQueueResume','resume','Ensaio retomado do mesmo ponto.']
 ]){
  $(button).addEventListener('click',async()=>{
   try{const data=await api('native-grade-test',{action});result(label+' '+data.status)}
   catch(e){result('Não foi possível '+(action==='pause'?'pausar':'retomar')+': '+e.message)}
  });
 }
 document.querySelector('.nav[data-view="settings"]')?.addEventListener('click',refresh);
})();
