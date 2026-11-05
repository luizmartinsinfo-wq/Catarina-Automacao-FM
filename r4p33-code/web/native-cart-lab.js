/* v0.66 isolated WASAPI test for an independent cart channel. */
(()=>{
 'use strict';
 const settings=document.getElementById('view-settings');
 if(!settings)return;
 const panel=document.createElement('article');
 panel.className='panel native-cart-test-panel';
 panel.innerHTML=`<div class="panel-head"><div><span class="eyebrow">LABORATÓRIO · CANAL 2</span><h2>Disparos rápidos nativos — teste independente</h2></div></div>
 <p class="muted">Esta área testa um 2º canal WASAPI ao mesmo tempo que o CUE nativo da v0.65. Ainda não substitui os botões de disparo da operação normal. O áudio OFICIAL permanece isolado.</p>
 <div class="form-stack"><label>Arquivo MP3 para testar<select id="nativeCartTrack"></select></label>
 <label>Placa Windows para os disparos<select id="nativeCartDevice"></select></label>
 <div class="inline"><button type="button" id="nativeCartRefresh">Atualizar dispositivos</button><button type="button" id="nativeCartPlay">▶ Testar disparo nativo</button><button type="button" id="nativeCartSwitch">Trocar placa do disparo</button><button type="button" id="nativeCartStop">■ Parar disparo</button></div>
 <small id="nativeCartStatus" class="muted">O canal fica separado da pré-escuta nativa.</small></div>`;
 const prior=settings.querySelector('.native-lab-panel');
 if(prior)prior.after(panel);else settings.prepend(panel);
 const $=id=>document.getElementById(id);
 const esc=s=>String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
 const status=s=>{$('nativeCartStatus').textContent=s};
 const run=async cb=>{try{await cb()}catch(e){status('Erro no canal de disparos: '+e.message)}};
 const tracks=()=>{
  const old=$('nativeCartTrack').value;
  const found=(state?.tracks||[]).filter(t=>t.path&&/\.(mp3|wav)$/i.test(t.path)&&t.kind!=='reading').slice(0,200);
  $('nativeCartTrack').innerHTML=found.map(t=>`<option value="${esc(t.id)}">${esc(t.artist?`${t.artist} — ${t.title}`:t.title)}</option>`).join('');
  if(found.some(t=>t.id===old))$('nativeCartTrack').value=old;
 };
 const refresh=()=>run(async()=>{
  const data=await api('native-cart');
  const old=$('nativeCartDevice').value;
  $('nativeCartDevice').innerHTML=data.devices.map(d=>`<option value="${d.index}">${d.index} · ${esc(d.name)}</option>`).join('');
  if(data.devices.some(d=>String(d.index)===old))$('nativeCartDevice').value=old;
  status(data.playing?'Canal 2 tocando · '+data.device+' · '+data.status:'Canal de disparos disponível para teste paralelo.');
 });
 const device=()=>Number($('nativeCartDevice').value);
 $('nativeCartRefresh').addEventListener('click',refresh);
 $('nativeCartPlay').addEventListener('click',()=>run(async()=>{
  if(!$('nativeCartTrack').value||!device())throw Error('Escolha um MP3 e uma placa física.');
  const data=await api('native-cart',{action:'play',trackId:$('nativeCartTrack').value,device:device()});
  status('Disparo nativo em execução · '+data.device+' · '+data.status);
 }));
 $('nativeCartSwitch').addEventListener('click',()=>run(async()=>{
  const data=await api('native-cart',{action:'switch',device:device()});
  status('Placa do disparo alterada: '+data.device);
 }));
 $('nativeCartStop').addEventListener('click',()=>run(async()=>{
  await api('native-cart',{action:'stop'});
  status('Disparo de teste interrompido; CUE permanece independente.');
 }));
 document.querySelector('.nav[data-view="settings"]')?.addEventListener('click',()=>{tracks();refresh()});
})();
