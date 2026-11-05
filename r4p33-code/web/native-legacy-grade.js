/* v0.74: read-only snapshot of the previously saved on-air queue. */
(()=>{
 'use strict';
 const panel=document.querySelector('.native-grade-rehearsal');
 if(!panel)return;
 const region=document.createElement('div');region.className='form-stack';
 region.innerHTML=`<hr><h3>Ensaio de blocos da grade anterior (somente leitura)</h3>
 <p class="muted">Consulta a grade salva pela automação anterior, inclusive blocos comerciais e musicais. Ensaio manual fora do ar; não executa horários automaticamente nem altera a grade original. Limite de 5 MP3 por teste para evitar alto uso de memória.</p>
 <label>Bloco / música inicial<select id="nativeLegacyBlock"></select></label>
 <label><input type="checkbox" id="nativeLegacyStopBlock" checked> Parar no fim do bloco escolhido</label>
 <label><input type="checkbox" id="nativeLegacyCrossfade" checked> Crossfade somente entre músicas do mesmo bloco musical</label>
 <div class="inline"><button type="button" id="nativeLegacyRefresh">Reler grade anterior</button><button type="button" id="nativeLegacyPlay">▶ Ensaiar bloco</button></div>
 <hr><h3>Sequência automática de blocos — demonstração de transições</h3>
 <p class="muted">Ensaia 20 segundos de cada música e vinhetas/comerciais completos até 45 segundos, em até 3 blocos na ordem salva. Itens ausentes são indicados e ignorados; PAUSA ou leitura manual encerram o ensaio. Não segue o relógio nem transmite no ar.</p>
 <div class="inline"><button type="button" id="nativeLegacySequence">▶ Ensaiar até 3 blocos</button></div>
 <small class="muted" id="nativeLegacySequenceResult">Escolha a música inicial acima. Pare pelo botão do Canal 3.</small>
 <hr><h3>Arquivos completos — fila progressiva</h3>
 <p class="muted">Toca os arquivos inteiros em até 3 blocos, carregando somente 1 próximo arquivo por vez. Para comandos musicais sem faixa previamente definida, utiliza uma amostra da pasta cadastrada (não necessariamente a música que iria ao ar). Suporta MP3 e WAV; arquivos muito longos podem exceder o limite de memória. Teste fora do ar.</p>
 <div class="inline"><button type="button" id="nativeLegacyFullPlay">▶ Ensaiar arquivos completos</button><button type="button" id="nativeLegacyFullStop">■ Encerrar ensaio completo</button></div>
 <small class="muted" id="nativeLegacyFullResult">Aguardando teste com arquivos completos.</small>
 <small class="muted" id="nativeLegacyResult">Clique em Reler grade anterior para carregar.</small>`;
 panel.querySelector('.form-stack')?.append(region);
 const $=id=>document.getElementById(id);
 const esc=s=>String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
 let items=[];
 const say=s=>{$('nativeLegacyResult').textContent=s};
 const blockKey=(e,i)=>e.blockId||`avulso-${i}`;
 const refresh=async()=>{
  try{
   const data=await api('native-legacy-grade');items=data.items||[];
   const previous=$('nativeLegacyBlock').value;
   // Offer each playable start, not only the first line of a block: some
   // schedules place dynamic commands before the first actual MP3.
   const indexes=items.map((x,i)=>i).filter(i=>items[i].playable||i===0||blockKey(items[i],i)!==blockKey(items[i-1],i-1));
   $('nativeLegacyBlock').innerHTML=indexes.map(i=>`<option value="${i}">${esc((items[i].scheduledAt||'Sem horário')+' · '+(items[i].blockName||items[i].blockKind||'Avulso')+' · '+items[i].title+(items[i].fallback?' (amostra da pasta)':items[i].playable?'':' (sem MP3 disponível)'))}</option>`).join('');
   if(indexes.some(i=>String(i)===previous))$('nativeLegacyBlock').value=previous;
   say(items.length?`${items.length} itens encontrados em ${data.source}; ${items.filter(e=>e.playable).length} MP3 disponíveis (${items.filter(e=>e.fallback).length} amostras de pastas musicais).`:'Nenhuma fila salva encontrada nos cadastros anteriores.');
  }catch(e){say('Falha ao ler a grade: '+e.message)}
 };
 const fadeFor=(a,b)=>{
  if(!$('nativeLegacyCrossfade').checked)return 0;
  if(a.kind!=='music'||b.kind!=='music'||a.blockKind!=='musical'||b.blockKind!=='musical'||!a.blockId||a.blockId!==b.blockId)return 0;
  const saved=Number(state?.settings?.transitions?.music?.crossfade);
  const manual=Number($('nativeGradeFade').value);
  return Math.min(15,Math.max(0,Number.isFinite(saved)?saved:manual||0));
 };
 $('nativeLegacyRefresh').addEventListener('click',refresh);
 $('nativeLegacyPlay').addEventListener('click',async()=>{
  const button=$('nativeLegacyPlay');button.disabled=true;
  try{
   const start=Number($('nativeLegacyBlock').value);if(!items[start])throw Error('Escolha um bloco válido.');
   const device=Number($('nativeGradeDevice').value);if(!device)throw Error('Escolha a placa de saída no Canal 3.');
   const chosen=[],key=blockKey(items[start],start);let stop='';
   for(let i=start;i<items.length&&chosen.length<5;i++){
    const e=items[i];
    if(i>start&&$('nativeLegacyStopBlock').checked&&blockKey(e,i)!==key){stop='Fim do bloco.';break}
    if(!e.playable){stop='Parada antes do item '+(i+1)+' (arquivo/comando não suportado).';break}
    chosen.push(e);
   }
   if(!chosen.length)throw Error('Primeiro item indisponível. Selecione outro bloco com MP3 cadastrado.');
   const payload=e=>({legacyIndex:e.index,legacyTitle:e.title});
   await api('native-grade-test',{action:'playlegacy',device,...payload(chosen[0])});
   await api('native-grade-test',{action:'volume',volume:Number($('nativeGradeVolume').value)});
   for(let i=1;i<chosen.length;i++)await api('native-grade-test',{action:'autoqueuelegacy',fadeSec:fadeFor(chosen[i-1],chosen[i]),...payload(chosen[i])});
   say('Ensaio: '+chosen.map(e=>e.title).join(' → ')+'. '+stop+' PLAY oficial intacto.');
  }catch(e){say('Não foi possível ensaiar: '+e.message)}finally{button.disabled=false}
 });
 $('nativeLegacySequence').addEventListener('click',async()=>{
  const button=$('nativeLegacySequence');button.disabled=true;
  const saySequence=s=>{$('nativeLegacySequenceResult').textContent=s};
  try{
   const start=Number($('nativeLegacyBlock').value);
   if(!items[start])throw Error('Escolha a primeira música da sequência.');
   const device=Number($('nativeGradeDevice').value);
   if(!device)throw Error('Escolha a placa de saída no Canal 3.');
   const chosen=[],blocks=new Set(),ignored=[];let stop='';
   for(let i=start;i<items.length&&chosen.length<18;i++){
    const e=items[i],key=blockKey(e,i);
    if(!blocks.has(key)&&blocks.size===3){stop='Limite de 3 blocos.';break}
    blocks.add(key);
    if(!e.playable){
     const command=String(e.command||'').toUpperCase();
     if(command.includes('PAUSA')||command.includes('LEITURA')||command.includes('TXT_MANUAL')||command.includes('MANUAL')){
      stop=`Parada obrigatória antes do item ${i+1}: ${e.title}.`;break;
     }
     ignored.push(`${i+1}: ${e.title}`);continue;
    }
    chosen.push(e);
   }
   if(!chosen.length)throw Error('Nenhum MP3 reproduzível foi encontrado antes da próxima parada obrigatória.');
   const payload=e=>({legacyIndex:e.index,legacyTitle:e.title,legacyKind:e.kind});
   await api('native-grade-test',{action:'playlegacyshort',device,...payload(chosen[0])});
   await api('native-grade-test',{action:'volume',volume:Number($('nativeGradeVolume').value)});
   for(let i=1;i<chosen.length;i++){
    const contiguous=chosen[i].index===chosen[i-1].index+1;
    await api('native-grade-test',{action:'autoqueuelegacyshort',fadeSec:contiguous?fadeFor(chosen[i-1],chosen[i]):0,...payload(chosen[i])});
   }
   const sequence=chosen.map((e,i)=>`${i+1}. [${e.blockKind||'avulso'}] ${e.title}`).join(' → ');
   saySequence(`${chosen.length} áudios de ensaio em ${blocks.size} bloco(s): ${sequence}. ${ignored.length?'Itens ignorados (não reproduzíveis): '+ignored.join('; ')+'. ':''}${stop} Saída oficial não alterada.`);
  }catch(e){saySequence('Falha na sequência: '+e.message)}finally{button.disabled=false}
 });
 let fullTimer=null,fullSession='',fullHold=null;
 const fullStatus=s=>{$('nativeLegacyFullResult').textContent=s};
 const cancelFull=()=>{if(fullTimer){clearInterval(fullTimer);fullTimer=null;}fullSession=''};
 const stopFull=async()=>{
  cancelFull();fullHold=null;
  try{await api('native-grade-test',{action:'stop'});fullStatus('Ensaio completo encerrado. PLAY oficial sem alterações.');}
  catch(e){fullStatus('Falha ao encerrar o ensaio: '+e.message)}
 };
 $('nativeLegacyFullStop').addEventListener('click',stopFull);
 const startFull=async()=>{
  const button=$('nativeLegacyFullPlay');button.disabled=true;cancelFull();fullHold=null;
  try{
   const start=Number($('nativeLegacyBlock').value),device=Number($('nativeGradeDevice').value);
   if(!items[start])throw Error('Selecione o ponto inicial da grade.');
   if(!device)throw Error('Escolha a placa no Canal 3.');
   const list=[],ignored=[],blocks=new Set();let boundary='',pauseAt=-1;
   for(let i=start;i<items.length&&list.length<12;i++){
    const e=items[i],key=blockKey(e,i);
    if(!blocks.has(key)&&blocks.size===3){boundary='Limite de 3 blocos.';break}
    blocks.add(key);
    if(!e.playable){
     const cmd=String(e.command||'').toUpperCase();
     if(['PAUSA','LEITURA','TXT_MANUAL','MANUAL'].some(x=>cmd.includes(x))){
      if(cmd==='@PAUSA')pauseAt=i;
      boundary='Parada obrigatória: '+e.title;break;
     }
     ignored.push(e.title);continue;
    }
    list.push(e);
   }
   if(!list.length)throw Error('Não existe MP3 reproduzível antes de uma parada obrigatória.');
   const payload=e=>({legacyIndex:e.index,legacyTitle:e.title,legacyKind:e.kind});
   const startResult=await api('native-grade-test',{action:'playlegacy',device,...payload(list[0])});
   fullSession=startResult.session;
   await api('native-grade-test',{action:'volume',volume:Number($('nativeGradeVolume').value)});
   let nextIndex=1,busy=false;
   const pump=async()=>{
    if(busy||!fullSession)return;
    busy=true;
    try{
     const progress=await api('native-grade-test');
     if(!progress.playing||progress.session!==fullSession){
      const pausedAtMarker=!progress.playing&&nextIndex===list.length&&pauseAt>=0;
      const marker=pausedAtMarker?items[pauseAt]:null;
      cancelFull();
      if(pausedAtMarker){
       fullHold={index:marker.index,title:marker.title,device};
       fullStatus('⏸ PAUSA DA GRADE — AGUARDANDO PLAY NATIVO. Clique PLAY NATIVO para continuar após @PAUSA.');
      }else fullStatus('Ensaio terminado ou substituído. '+boundary);
      return;
     }
     if(!progress.paused&&progress.queuedCount===0&&nextIndex<list.length){
      const current=list[nextIndex-1],next=list[nextIndex];
      const fade=next.index===current.index+1?fadeFor(current,next):0;
      await api('native-grade-test',{action:'autoqueuelegacy',session:fullSession,fadeSec:fade,...payload(next)});
      nextIndex++;
     }
     fullStatus(`Ensaio contínuo: ${nextIndex}/${list.length} MP3 preparados, ${progress.queuedCount} aguardando, ${Math.round(progress.remainingSec||0)}s restantes no atual. ${ignored.length?'Ignorados: '+ignored.join('; ')+'. ':''}${boundary}`);
    }catch(e){cancelFull();fullStatus('Erro no carregamento progressivo: '+e.message)}finally{busy=false}
   };
   await pump();
   if(fullSession)fullTimer=setInterval(pump,2000);
  }catch(e){cancelFull();fullStatus('Não foi possível iniciar: '+e.message)}finally{button.disabled=false}
 };
 const resumeFullHold=async()=>{
  if(!fullHold)throw Error('Não há PAUSA programada aguardando PLAY.');
  const saved=fullHold;
  await refresh();
  const marker=items[saved.index];
  if(!marker||marker.title!==saved.title||String(marker.command||'').toUpperCase()!=='@PAUSA')throw Error('A PAUSA foi alterada; atualize o ensaio.');
  let next=null;
  for(let i=saved.index+1;i<items.length;i++){
   const cmd=String(items[i].command||'').toUpperCase();
   if(['PAUSA','LEITURA','TXT_MANUAL','MANUAL'].some(x=>cmd.includes(x)))throw Error('Outra PAUSA ou leitura manual vem antes do próximo áudio. Selecione um novo início.');
   if(items[i].playable){next=items[i];break}
  }
  if(!next)throw Error('Não existe MP3 depois da PAUSA nesta grade.');
  if(!Array.from($('nativeLegacyBlock').options).some(o=>o.value===String(next.index)))throw Error('Próximo item não está disponível no seletor.');
  $('nativeLegacyBlock').value=String(next.index);
  $('nativeGradeDevice').value=String(saved.device);
  await startFull();
 };
 $('nativeLegacyFullPlay').addEventListener('click',startFull);
 window.catarinaNativeRehearsal={refresh,startFull,stopFull,resumeFullHold,hasHold:()=>!!fullHold};
 document.querySelector('.nav[data-view="settings"]')?.addEventListener('click',refresh);
})();
