/* v0.90: ensaio nativo acessivel em Ajustes, sem encobrir a grade do Estudio. */
(()=>{
 'use strict';
 const settings=document.getElementById('view-settings');
 if(!settings)return;
 const drawer=document.createElement('details');
 drawer.className='panel native-grade-studio-rehearsal';
 drawer.style.cssText='padding:12px;border:1px solid #b58b48;border-radius:8px;margin:12px 0';
 const summary=document.createElement('summary');
 summary.textContent='Laboratorio de audio · Ensaio WASAPI (clique para abrir)';
 summary.style.cssText='cursor:pointer;font-weight:700;padding:5px 0';
 drawer.append(summary);
 const box=document.createElement('section');
 box.className='native-grade-studio-gate';
 box.style.cssText='padding:10px 0;margin-top:8px;border-top:1px solid #b58b48';
 box.innerHTML=`<strong>WASAPI · PLAY NATIVO EXPERIMENTAL — FORA DO AR</strong>
 <p class="muted">Canal 3 independente. Escolha a fila da tela de testes ou uma cópia da grade anterior. Nenhum dos ensaios consome a fila, executa horários ou substitui o PLAY oficial.</p>
 <label><input type="checkbox" id="nativeStudioEnable"> Habilitar somente o ensaio nativo isolado</label>
 <label>Origem da sequência <select id="nativeStudioSource"><option value="legacy">Grade anterior salva (somente leitura)</option><option value="current">Fila que aparece nesta tela de testes</option></select></label>
 <label>Placa do ensaio <select id="nativeStudioDevice"></select></label>
 <label>Iniciar no item <select id="nativeStudioStart"></select></label>
 <small class="muted" id="nativeStudioSourceHint">A grade anterior é consultada sem modificar o cadastro original.</small>
 <div class="inline"><button type="button" id="nativeStudioRefresh">↻ Atualizar grade e placas</button><button type="button" id="nativeStudioPlay" disabled>▶ PLAY NATIVO (TESTE)</button><button type="button" id="nativeStudioStop">■ PARAR NATIVO / VOLTAR AO ORIGINAL</button></div>
 <div class="inline"><button type="button" id="nativeStudioPause" disabled>Ⅱ PAUSAR NATIVO</button><button type="button" id="nativeStudioResume" disabled>▶ RETOMAR NATIVO</button><button type="button" id="nativeStudioSkip" disabled>⏭ PRÓXIMO NATIVO</button></div>
 <div id="nativeStudioMonitor" role="status" aria-live="polite" style="border:1px solid #66808a;border-radius:6px;padding:10px;margin:10px 0">
  <strong id="nativeStudioNow">TOCANDO AGORA: —</strong>
  <div class="muted" id="nativeStudioTime">00:00 / 00:00 · restante 00:00</div>
  <progress id="nativeStudioProgress" max="100" value="0" style="width:100%"></progress>
  <div id="nativeStudioNext">PRÓXIMO: —</div>
  <small class="muted" id="nativeStudioQueue">Canal de ensaio parado.</small>
 </div>
 <small class="muted" id="nativeStudioStatus">Desabilitado. O PLAY normal continua no motor original.</small>`;
 drawer.append(box);
 const previous=settings.querySelector('.native-grade-rehearsal');
 if(previous)previous.after(drawer);else settings.append(drawer);
 const $=id=>document.getElementById(id);
 const esc=s=>String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
 const status=s=>{$('nativeStudioStatus').textContent=s};
 const clock=seconds=>{const n=Math.max(0,Math.floor(Number(seconds)||0));return String(Math.floor(n/60)).padStart(2,'0')+':'+String(n%60).padStart(2,'0')};
 let monitorBusy=false;
 const monitor=async()=>{
  if(monitorBusy)return;
  monitorBusy=true;
  try{
   const p=await api('native-grade-test');
   const source=$('nativeStudioSource').value;
   const waiting=source==='current'?!!window.catarinaCurrentGradeRehearsal?.hasHold?.():!!window.catarinaNativeRehearsal?.hasHold?.();
   $('nativeStudioNow').textContent=waiting?'⏸ PAUSA DA GRADE — AGUARDANDO PLAY':'TOCANDO AGORA: '+(p.playing?p.trackName||'Carregando...':'—');
   $('nativeStudioTime').textContent=`${clock(p.elapsedSec)} / ${clock(p.durationSec)} · restante ${clock(p.remainingSec)}${p.paused?' · PAUSADO':''}`;
   $('nativeStudioProgress').value=p.playing&&p.durationSec?Math.min(100,Math.max(0,100*p.elapsedSec/p.durationSec)):0;
   $('nativeStudioNext').textContent='PRÓXIMO: '+(p.playing?p.nextName||'Aguardando carga do próximo arquivo':'—');
   $('nativeStudioQueue').textContent=p.lastError?'Falha na saída WASAPI: '+p.lastError+' · verifique a placa e reinicie o ensaio.':waiting?'Aguardando comando manual PLAY NATIVO para continuar no próximo item, sem mexer na fila.':p.playing?`${p.queuedCount||0} arquivo(s) preparado(s) · saída: ${p.device||'não identificada'} · ensaio fora do ar`:'Canal de ensaio parado. O PLAY oficial não foi alterado.';
   $('nativeStudioPlay').textContent=waiting?'▶ PLAY NATIVO — CONTINUAR APÓS PAUSA':'▶ PLAY NATIVO (TESTE)';
   const active=!!p.playing&&$('nativeStudioEnable').checked;
   $('nativeStudioPause').disabled=!active||!!p.paused;
   $('nativeStudioResume').disabled=!active||!p.paused;
   $('nativeStudioSkip').disabled=!active||(!p.nextName&&!(p.queuedCount>0));
  }catch(e){$('nativeStudioQueue').textContent='Monitor indisponível: '+e.message}
  finally{monitorBusy=false}
 };
 const stop=async()=>{
  window.catarinaCurrentGradeRehearsal?.stop?.();
  await window.catarinaNativeRehearsal?.stopFull?.();
  status('Canal 3 em parada. O PLAY original da grade não foi alterado.');
  setTimeout(monitor,500);
 };
 const refresh=async()=>{
  try{
   const source=$('nativeStudioSource').value;
   const [grade,channel]=await Promise.all([source==='legacy'?api('native-legacy-grade'):Promise.resolve(null),api('native-grade-test')]);
   const live=window.catarinaCurrentGradeRehearsal?.entries?.()||[];
   const items=source==='legacy'?(grade.items||[]).filter(e=>e.playable):live.filter(e=>e.track);
   const beforeItem=$('nativeStudioStart').value,beforeDevice=$('nativeStudioDevice').value;
   $('nativeStudioStart').innerHTML=items.slice(0,200).map(e=>source==='legacy'?`<option value="${e.index}">${esc((e.blockName||e.blockKind||'Grade')+' · '+e.title+(e.fallback?' [amostra da pasta]':''))}</option>`:`<option value="${esc(e.entry.id)}">${esc((e.index+1)+'. '+(e.entry.blockName||e.entry.blockKind||'Fila')+' · '+e.track.title)}</option>`).join('');
   $('nativeStudioDevice').innerHTML=(channel.devices||[]).map(d=>`<option value="${d.index}">${esc(d.name)}</option>`).join('');
   if(items.some(e=>String(source==='legacy'?e.index:e.entry.id)===beforeItem))$('nativeStudioStart').value=beforeItem;
   if((channel.devices||[]).some(d=>String(d.index)===beforeDevice))$('nativeStudioDevice').value=beforeDevice;
   $('nativeStudioSourceHint').textContent=source==='legacy'?'Cópia da grade do perfil '+(grade.source||'anterior')+'; comandos de pasta sem faixa definida usam amostras identificadas.':`Fila desta tela: ${live.length} itens, ${items.length} áudios MP3/WAV definidos. @PAUSA aguarda o PLAY do operador; leitura manual termina o trecho; comandos sem áudio são ignorados.`;
   status(`${items.length} itens reproduzíveis ${source==='legacy'?'da grade anterior':'da fila visível neste perfil de testes'}. ${channel.playing?'Canal 3 ocupado: pare antes de iniciar outro ensaio.':'Aguardando habilitação.'}`);
  }catch(e){status('Não foi possível atualizar o ensaio: '+e.message)}
 };
 $('nativeStudioEnable').addEventListener('change',()=>{
  $('nativeStudioPlay').disabled=!$('nativeStudioEnable').checked;
  if(!$('nativeStudioEnable').checked){stop();status('Ensaio desabilitado; PLAY original permanece disponível.')}
 });
 $('nativeStudioRefresh').addEventListener('click',refresh);
 $('nativeStudioSource').addEventListener('change',async()=>{await stop();await refresh()});
 $('nativeStudioStop').addEventListener('click',stop);
 const nativeControl=async(action)=>{
  try{
   if(!$('nativeStudioEnable').checked)throw Error('Habilite o ensaio isolado primeiro.');
   if(engine.mode!=='stopped')throw Error('O PLAY normal deste perfil precisa estar parado.');
   const p=await api('native-grade-test');
   if(!p.playing||!p.session)throw Error('Não há ensaio nativo em reprodução.');
   await api('native-grade-test',{action,session:p.session});
   status(action==='pause'?'Ensaio nativo pausado.':action==='resume'?'Ensaio nativo retomado.':'Passou para o próximo áudio do ensaio.');
   await monitor();
  }catch(e){status('Comando nativo não executado: '+e.message)}
 };
 $('nativeStudioPause').addEventListener('click',()=>nativeControl('pause'));
 $('nativeStudioResume').addEventListener('click',()=>nativeControl('resume'));
 $('nativeStudioSkip').addEventListener('click',()=>nativeControl('skip'));
 $('nativeStudioPlay').addEventListener('click',async()=>{
  const button=$('nativeStudioPlay');button.disabled=true;
  try{
   if(!$('nativeStudioEnable').checked)throw Error('Habilite explicitamente o ensaio isolado.');
   if(engine.nativeOfficial)throw Error('Desative primeiro o motor WASAPI OFICIAL (teste), com o PLAY parado, para evitar duas reproduções simultâneas.');
   if(engine.mode!=='stopped')throw Error('Pare ou conclua primeiro o PLAY normal deste perfil para evitar reproduções simultâneas.');
   const selected=$('nativeStudioStart').value,device=$('nativeStudioDevice').value;
   if(selected===''||!device)throw Error('Escolha uma música e uma placa de saída.');
   if($('nativeStudioSource').value==='current'){
    const lab=window.catarinaCurrentGradeRehearsal;
    if(!lab)throw Error('Leitura da fila atual não inicializada.');
    if(lab.hasHold()){
     const resumed=await lab.resumeHold();
     if(resumed)status('PLAY após @PAUSA: continuação iniciada no próximo MP3 da fila.');
     await monitor();
     return;
    }
    const result=await lab.start({selected,device,onStatus:status});
    if(result)status(`Ensaio nativo da fila atual iniciado com ${result.count} MP3. ${result.ignored} comando(s) sem MP3 definidos serão ignorados. ${result.boundary}`);
    await monitor();
    return;
   }
   const lab=window.catarinaNativeRehearsal;
   if(!lab)throw Error('Laboratório não inicializado. Abra Ajustes e volte à grade.');
   if(lab.hasHold()){
    await lab.resumeFullHold();
    status('PLAY após @PAUSA solicitado na grade anterior. '+$('nativeLegacyFullResult').textContent);
    await monitor();
    return;
   }
   await lab.refresh();
   const gradeStart=$('nativeLegacyBlock'),gradeDevice=$('nativeGradeDevice');
   if(!Array.from(gradeStart.options).some(o=>o.value===selected))throw Error('Item indisponível: atualize a grade.');
   gradeStart.value=selected;
   const channel=await api('native-grade-test');
   gradeDevice.innerHTML=channel.devices.map(d=>`<option value="${d.index}">${esc(d.name)}</option>`).join('');
   gradeDevice.value=device;
   await lab.startFull();
   status('PLAY NATIVO de ensaio solicitado. '+$('nativeLegacyFullResult').textContent);
   await monitor();
  }catch(e){status('Teste não iniciado: '+e.message)}finally{button.disabled=!$('nativeStudioEnable').checked}
 });
 document.querySelector('.nav[data-view="studio"]')?.addEventListener('click',refresh);
 setInterval(()=>{if($('nativeStudioEnable').checked)monitor()},1000);
 refresh();
 monitor();
})();
