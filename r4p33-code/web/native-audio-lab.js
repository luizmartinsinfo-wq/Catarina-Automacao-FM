/* Independent native CUE. WASAPI is the default when a physical headphone
 * endpoint is configured; the editor's unsaved draft uses browser preview. */
(()=>{
 'use strict';
 const settings=document.getElementById('view-settings');
 if(!settings)return;
 const panel=document.createElement('article');
 panel.className='panel native-lab-panel';
 panel.innerHTML=`<div class="panel-head"><div><span class="eyebrow">LABORATÓRIO · WASAPI WINDOWS</span><h2>Pré-escuta nativa integrada (v0.65)</h2></div></div>
 <p class="muted">Diagnóstico isolado da pré-escuta WASAPI. A saída padrão da pré-escuta é configurada no painel das 4 saídas.</p>
 <div class="form-stack">
 <label>Pesquisar MP3 cadastrado<input id="nativeSearch" autocomplete="off" placeholder="Nome da música ou arquivo"></label>
 <label>Arquivo da biblioteca<select id="nativeTrack"></select></label>
 <label>Placa física Windows<select id="nativeDevice"></select></label>
 <div class="inline"><button type="button" id="nativeRefresh">Atualizar placas</button><button type="button" id="nativePlay">▶ Testar MP3 nativo</button><button type="button" id="nativeSwitch">Trocar placa durante áudio</button><button type="button" id="nativeStop">■ Parar teste</button></div>
 <small id="nativeStatus" class="muted">Carregue as placas para iniciar.</small>
 </div>`;
 const routing=settings.querySelector('.routing-panel');
 if(routing)routing.after(panel);else settings.prepend(panel);
 const get=id=>document.getElementById(id);
 const status=message=>{get('nativeStatus').textContent=message};
 const originalPlay=engine.playPreview.bind(engine);
 const originalStop=engine.stopPreview.bind(engine);
 let nativeCueTrack=null;
 let cueSerial=0;
 let cueStarting=false;
 let lastNativeVolume=-1,nativeVolumeTimer=null,nativeVolumeBusy=false;
 // Fones em outra placa ignoram o GERAL. Se apontarem para a placa de AR,
 // passam pelo volume mestre como qualquer outro sinal dessa saida.
 const effectiveVolume=()=>{
  const settings=state?.settings||{};
  const onAir=(settings.officialEngine||'wasapi')==='wasapi'&&settings.wasapiCueDevice&&settings.wasapiCueDevice===settings.wasapiOfficialDevice;
  const master=onAir?(settings.master??1)*(globalThis.catarinaMixer?.gainFactor('official')??1):1;
  return Math.max(0,Math.min(100,Math.round(100*(settings.cueVolume??0.8)*master*(globalThis.catarinaMixer?.gainFactor('cue')??1))));
 };
 const silenceLevels=()=>{globalThis.catarinaNativeCueLevels={left:0,right:0,at:performance.now()};globalThis.catarinaNativeCueSourceLevels={left:0,right:0,at:performance.now()};globalThis.catarinaNativeCueActive=false};
 function scheduleNativeVolume(){
  if(!nativeCueTrack||nativeVolumeTimer)return;
  nativeVolumeTimer=setTimeout(async()=>{
   nativeVolumeTimer=null;
   if(!nativeCueTrack||nativeVolumeBusy)return;
   const current=nativeCueTrack,desired=effectiveVolume();
   if(desired===lastNativeVolume)return;
   nativeVolumeBusy=true;
   let failed=false;
   try{await api('native-audio',{action:'volume',volume:desired});if(nativeCueTrack===current)lastNativeVolume=desired}
   catch(error){failed=true;if(nativeCueTrack===current)status('Falha no volume da pré-escuta: '+error.message)}
   finally{nativeVolumeBusy=false;if(nativeCueTrack&&effectiveVolume()!==(failed?desired:lastNativeVolume))scheduleNativeVolume()}
  },90);
 }
 globalThis.catarinaNativeCueSyncVolume=scheduleNativeVolume;
 const nativeRequested=()=>state?.settings&&(state.settings.cueEngine||'wasapi')==='wasapi';
 const nativeEnabled=()=>nativeRequested()&&!!state.settings.wasapiCueDevice;
 // If WASAPI is requested but CUE has never been assigned, adopt a physical
 // endpoint only when there is exactly one safe choice different from AR.
 // This repairs old configurations without ever guessing the on-air device.
 const resolveSafeCueDevice=async()=>{
  if(!nativeRequested())return '';
  if(state.settings.wasapiCueDevice)return state.settings.wasapiCueDevice;
  const official=state.settings.wasapiOfficialDevice||'';
  if(!official)return '';
  try{
   const info=await api('native-audio');
   const candidates=(info.devices||[]).filter(device=>device.id&&device.id!==official);
   if(candidates.length!==1)return '';
   const id=candidates[0].id;
   await api('settings',{...state.settings,wasapiCueDevice:id});
   state.settings.wasapiCueDevice=id;
   status('Pré-escuta WASAPI vinculada automaticamente a '+candidates[0].name+'.');
   return id;
  }catch{return ''}
 };
 // Prepare a single MP3/WAV on intentional hover or keyboard focus. No
 // decoder work is started just because the operator scrolls the grade.
 let warmTimer=null,lastWarmId='',lastWarmAt=0,warmBusy=false;
 const cueSelector='[data-queue-cue],[data-playing-cue],[data-played-cue],[data-plan-cue],[data-preview]';
 const cueID=button=>{
  if(button.hasAttribute('data-queue-cue')){
   const entry=state.queue?.find(item=>item.id===button.dataset.queueCue);
   return entry&&entryTrack(entry)?.id;
  }
  if(button.hasAttribute('data-plan-cue')){
   const [blockIndex,position]=String(button.dataset.planCue||'').split(':').map(Number);
   const block=typeof txtPlanWindow!=='undefined'?txtPlanWindow?.blocks?.[blockIndex]:null;
   if(!block||!Number.isInteger(position)||position<0)return '';
   const resolved=entryTrack({trackId:block.trackIds?.[position],selectedTrackId:block.chosenTrackIds?.[position]});
   return resolved?.id||'';
  }
  return button.dataset.playingCue||button.dataset.playedCue||button.dataset.preview;
 };
 const queueWarmup=button=>{
  if(!nativeEnabled()||!button)return;
  const id=cueID(button),item=id&&track(id);
  if(!item?.path||!/\.(mp3|wav)$/i.test(item.path))return;
  // The native MP3 CUE now starts from a small progressive buffer. The old
  // hover warmup decoded whole MP3s and could compete with the next Play.
  if(/\.mp3$/i.test(item.path))return;
  if(id===lastWarmId&&Date.now()-lastWarmAt<60000)return;
  clearTimeout(warmTimer);
  warmTimer=setTimeout(async()=>{
   if(warmBusy)return;
   warmBusy=true;
   try{await api('native-audio',{action:'warmup',trackId:id});lastWarmId=id;lastWarmAt=Date.now()}
   catch{/* Preloading is optional; clicking Ouvir still plays normally. */}
   finally{warmBusy=false}
  },60);
 };
 document.addEventListener?.('pointerover',event=>{
  const button=event.target.closest?.(cueSelector);
  if(button&&!button.contains(event.relatedTarget))queueWarmup(button);
 });
 document.addEventListener?.('focusin',event=>queueWarmup(event.target.closest?.(cueSelector)));
 document.addEventListener?.('pointerout',event=>{
  const button=event.target.closest?.(cueSelector);
  if(button&&!button.contains(event.relatedTarget))clearTimeout(warmTimer);
 });
 const nativeDevice=()=>Number(get('nativeDevice').value);
 engine.playPreview=async function(id,override=null,position=null){
  const t=track(id);
  // Unsaved editor overrides and seek positions remain on the original
  // preview; saved IN/OUT markers are applied by the native Go decoder.
  if(!nativeRequested()||override||position!==null&&position!==undefined||!t?.path||!/\.(mp3|wav)$/i.test(t.path)){
   if(nativeCueTrack)engine.stopPreview('interrompido');
   return originalPlay(id,override,position);
  }
  if(nativeCueTrack?.id===id){engine.stopPreview('interrompido');return}
  const nativeOutput=nativeEnabled()?state.settings.wasapiCueDevice:await resolveSafeCueDevice();
  if(!nativeOutput)return originalPlay(id,override,position);
  const serial=++cueSerial;
  cueStarting=true;
  const requestedAt=performance.now();
  originalStop('interrompido');
  if(serial!==cueSerial)return;
  try{
   const startingVolume=effectiveVolume();
   const data=await api('native-audio',{action:'play',trackId:id,deviceId:nativeOutput,volume:startingVolume});
   // A stale Play must never send a generic Stop: a newer cue may already
   // have started. The native request ticket prevents stale commits there.
   if(serial!==cueSerial)return;
   nativeCueTrack={...structuredClone(t)};
   globalThis.catarinaNativeCueActive=true;lastNativeVolume=startingVolume;
   engine.previewTrack=nativeCueTrack;
   engine.updateUI();
   await engine.event('inicio',t,'pre-escuta','WASAPI · '+data.device);
   const startMs=Math.round(performance.now()-requestedAt);
   globalThis.catarinaNativeCueStartMs=startMs;
   status('Pré-escuta integrada: '+data.device+' · início '+startMs+' ms · '+data.status);
  }catch(e){
   status('Pré-escuta pelo motor anterior: '+e.message);
   if(serial===cueSerial)return originalPlay(id,override,position);
  }finally{if(serial===cueSerial)cueStarting=false}
 };
 engine.stopPreview=function(action='interrompido'){
  ++cueSerial;
  const wasStarting=cueStarting;
  cueStarting=false;
  if(!nativeCueTrack){
   if(wasStarting){
    // A Stop during MP3 decoding must cancel the native startup now.
    api('native-audio',{action:'stop'}).catch(e=>status('Falha ao cancelar pré-escuta: '+e.message));
   }
   return originalStop(action);
  }
  const previous=nativeCueTrack;
  nativeCueTrack=null;
  silenceLevels();lastNativeVolume=-1;
  engine.previewTrack=null;
  api('native-audio',{action:'stop'}).catch(e=>status('Falha ao parar áudio WASAPI: '+e.message));
  engine.event(action,previous,'pre-escuta');
  engine.updateUI();
 };
 let cueLevelBusy=false;
 setInterval(async()=>{
  if(!nativeCueTrack||cueLevelBusy)return;
  const current=nativeCueTrack;
  cueLevelBusy=true;
  try{const response=await api('native-audio?levels=1');if(nativeCueTrack!==current)return;globalThis.catarinaNativeCueLevels={left:response.playing?Number(response.rmsLeft)||0:0,right:response.playing?Number(response.rmsRight)||0:0,at:performance.now()};globalThis.catarinaNativeCueSourceLevels={left:response.playing?Number(response.sourceRmsLeft)||0:0,right:response.playing?Number(response.sourceRmsRight)||0:0,at:performance.now()};globalThis.catarinaNativeCueActive=!!response.playing;globalThis.catarinaMixer?.updateMeters?.();if(!response.playing)engine.stopPreview('fim')}
  catch{if(nativeCueTrack===current)silenceLevels()}
  finally{cueLevelBusy=false}
 },55);
 const escaped=s=>String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
 const updateTracks=()=>{
  const search=get('nativeSearch').value.toLocaleLowerCase('pt-BR').trim();
  const tracks=(state?.tracks||[]).filter(t=>t.path&&/\.(mp3|wav)$/i.test(t.path)&&(!search||(t.title||'').toLocaleLowerCase('pt-BR').includes(search)||(t.artist||'').toLocaleLowerCase('pt-BR').includes(search))).slice(0,150);
  const previous=get('nativeTrack').value;
  get('nativeTrack').innerHTML=tracks.map(t=>`<option value="${escaped(t.id)}">${escaped(t.artist?`${t.artist} — ${t.title}`:t.title)}</option>`).join('');
  if(tracks.some(t=>t.id===previous))get('nativeTrack').value=previous;
 };
 const run=async fn=>{try{await fn()}catch(error){status('Erro: '+error.message)}};
 const refresh=()=>run(async()=>{
  const data=await api('native-audio');
  const old=get('nativeDevice').value;
  get('nativeDevice').innerHTML=data.devices.map(d=>`<option value="${d.index}">${d.index} · ${escaped(d.name)}</option>`).join('');
  if(data.devices.some(d=>String(d.index)===old))get('nativeDevice').value=old;
  status(data.playing?'Tocando: '+data.status+' · '+data.device:'WASAPI pronto. Selecione um MP3 e uma placa para testar.');
 });
 get('nativeSearch').addEventListener('input',updateTracks);
 get('nativeRefresh').addEventListener('click',refresh);
 get('nativePlay').addEventListener('click',()=>run(async()=>{
  if(!get('nativeTrack').value)throw Error('Selecione um arquivo MP3 cadastrado.');
  const data=await api('native-audio',{action:'play',trackId:get('nativeTrack').value,device:Number(get('nativeDevice').value)});
  status('Pré-escuta nativa: '+data.status+' · '+data.device);
 }));
 get('nativeSwitch').addEventListener('click',()=>run(async()=>{
  const data=await api('native-audio',{action:'switch',device:Number(get('nativeDevice').value)});
  status('Placa alterada sem parar a pré-escuta: '+data.device);
 }));
 get('nativeStop').addEventListener('click',()=>run(async()=>{
  if(nativeCueTrack)engine.stopPreview('interrompido');else await api('native-audio',{action:'stop'});status('Pré-escuta nativa parada.');
 }));
 document.querySelector('.nav[data-view="settings"]')?.addEventListener('click',()=>{updateTracks();refresh()});
})();
