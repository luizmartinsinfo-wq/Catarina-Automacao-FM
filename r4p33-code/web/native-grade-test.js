/* v0.68 isolated WASAPI grade rehearsal: never controls the official PLAY. */
(()=>{
 'use strict';
 const settings=document.getElementById('view-settings');
 if(!settings)return;
 const panel=document.createElement('article');
 panel.className='panel native-grade-rehearsal';
 panel.innerHTML=`<div class="panel-head"><div><span class="eyebrow">LABORATÓRIO · CANAL 3</span><h2>Ensaio da grade — reprodução nativa Windows</h2></div></div>
 <p class="muted">Canal independente para testar a reprodução sequencial e as transições WASAPI, sem alterar o PLAY oficial. Pode tocar junto com CUE e disparos dos laboratórios anteriores.</p>
 <div class="form-stack">
 <label>Faixa inicial<select id="nativeGradeFirst"></select></label>
 <label>Próxima faixa<select id="nativeGradeNext"></select></label>
 <label>Placa de saída do ensaio<select id="nativeGradeDevice"></select></label>
 <label>Transição entre faixas, em segundos<input type="number" min="0" max="15" step="0.5" value="3" id="nativeGradeFade"></label>
 <label>Volume do ensaio (independente) <input type="range" min="0" max="100" value="80" id="nativeGradeVolume"><output id="nativeGradeVolumeReadout">80%</output></label>
 <div class="inline"><button id="nativeGradeRefresh" type="button">Atualizar</button><button id="nativeGradePlay" type="button">▶ Iniciar ensaio</button><button id="nativeGradeQueue" type="button">⇆ Transição agora</button><button id="nativeGradeAutoQueue" type="button">→ Programar próxima</button></div>
 <div class="inline"><button id="nativeGradeSwitch" type="button">Trocar placa sem parar</button><button id="nativeGradeStop" type="button">■ Parar somente ensaio</button></div>
 <small class="muted" id="nativeGradeStatus">Este canal não transmite a grade oficial.</small>
 </div>`;
 const previous=settings.querySelector('.native-cart-test-panel');
 if(previous)previous.after(panel);else settings.prepend(panel);
 const $=id=>document.getElementById(id);
 const esc=s=>String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
 const status=s=>{$('nativeGradeStatus').textContent=s};
 const run=async f=>{try{await f()}catch(e){status('Erro no ensaio WASAPI: '+e.message)}};
 const volume=()=>Number($('nativeGradeVolume').value);
 const device=()=>Number($('nativeGradeDevice').value);
 const fade=()=>Number($('nativeGradeFade').value);
 const refreshTracks=()=>{
  const first=$('nativeGradeFirst').value,second=$('nativeGradeNext').value;
  const found=(state?.tracks||[]).filter(t=>t.path&&/\.(mp3|wav)$/i.test(t.path)&&t.kind!=='reading').slice(0,350);
  const opts=found.map(t=>`<option value="${esc(t.id)}">${esc(t.artist?`${t.artist} — ${t.title}`:t.title)}</option>`).join('');
  $('nativeGradeFirst').innerHTML=opts;
  $('nativeGradeNext').innerHTML=opts;
  if(found.some(t=>t.id===first))$('nativeGradeFirst').value=first;
  if(found.some(t=>t.id===second))$('nativeGradeNext').value=second;
  else if(found.length>1)$('nativeGradeNext').selectedIndex=1;
 };
 const refresh=()=>run(async()=>{
  const data=await api('native-grade-test');
  const selected=$('nativeGradeDevice').value;
  $('nativeGradeDevice').innerHTML=data.devices.map(d=>`<option value="${d.index}">${d.index} · ${esc(d.name)}</option>`).join('');
  if(data.devices.some(d=>String(d.index)===selected))$('nativeGradeDevice').value=selected;
  status(data.playing?'Ensaio tocando · '+data.status+' · '+data.device:'Canal 3 aguardando teste. PLAY oficial não foi alterado.');
 });
 $('nativeGradeRefresh').addEventListener('click',()=>{refreshTracks();refresh()});
 $('nativeGradePlay').addEventListener('click',()=>run(async()=>{
  if(!$('nativeGradeFirst').value||!device())throw Error('Escolha uma faixa inicial e uma placa.');
  const data=await api('native-grade-test',{action:'play',trackId:$('nativeGradeFirst').value,device:device()});
  await api('native-grade-test',{action:'volume',volume:volume()});
  status('Ensaio nativo iniciado: '+data.device+' · '+data.status);
 }));
 for(const [button,action] of [['nativeGradeQueue','queue'],['nativeGradeAutoQueue','autoqueue']]){
  $(button).addEventListener('click',()=>run(async()=>{
   if(!$('nativeGradeNext').value)throw Error('Selecione a próxima música.');
   const data=await api('native-grade-test',{action,trackId:$('nativeGradeNext').value,fadeSec:fade()});
   status((action==='queue'?'Transição iniciada':'Próxima música programada')+' · '+data.status);
  }));
 }
 $('nativeGradeSwitch').addEventListener('click',()=>run(async()=>{
  const data=await api('native-grade-test',{action:'switch',device:device()});
  status('Placa do ensaio trocada sem parar · '+data.device);
 }));
 $('nativeGradeStop').addEventListener('click',()=>run(async()=>{
  await api('native-grade-test',{action:'stop'});
  status('Somente o ensaio foi parado; os outros canais permanecem livres.');
 }));
 $('nativeGradeVolume').addEventListener('input',()=>{
  $('nativeGradeVolumeReadout').textContent=volume()+'%';
  api('native-grade-test',{action:'volume',volume:volume()}).catch(()=>{});
 });
 document.querySelector('.nav[data-view="settings"]')?.addEventListener('click',()=>{refreshTracks();refresh()});
})();
