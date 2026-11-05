'use strict';
// Seven independent strips: WASAPI meters read the PCM of each native channel,
// while WebAudio strips read their own analysers. Never reuse the button or
// headphone signal as a measure of the on-air program.
(function installLiveMixer(){
 const panel=$('liveMixer');if(!panel)return;
 const channels=[
  {id:'master',key:'master',label:'AR',note:'Mestre da saída principal',level:'meter',out:'masterLabel',meter:'official'},
  {id:'mixGrade',key:'gradeVolume',label:'GRADE',note:'Músicas, falas, vinhetas',level:'mixGradeLevel',out:'mixGradeValue',meter:'grade'},
  {id:'mixButtons',key:'buttonsVolume',label:'BOTÕES',note:'Disparos rápidos',level:'mixButtonsLevel',out:'mixButtonsValue',meter:'buttons'},
  {id:'mixCue',key:'cueVolume',label:'PRÉ-ESCUTA',note:'Fone / monitor',level:'mixCueLevel',out:'mixCueValue',meter:'cue'},
  {id:'mixAux',key:'auxVolume',label:'AUXILIAR',note:'Canal independente',level:'mixAuxLevel',out:'mixAuxValue',meter:'aux'},
  {id:'mixVoice',key:'voiceVolume',label:'VOZ / TTS',note:'Locuções e notícias',level:'mixVoiceLevel',out:'mixVoiceValue',meter:'voice'},
  {id:'mixBed',key:'bed',label:'TRILHA',note:'Fundo da locução',level:'mixBedLevel',out:'mixBedValue',meter:'bed'}
 ];
 const outputDefaults={official:'AR',buttons:'BOTÕES',cue:'PRÉ-ESCUTA',aux:'AUXILIAR'};
 const channelLabel=c=>state?.settings?.outputLabels?.[c.meter]?.trim()||outputDefaults[c.meter]||c.label;
 const muted=Object.create(null);for(const c of channels)muted[c.meter]=false;
 panel.innerHTML=`<div class="live-mixer-grid">${channels.map(c=>`
  <section class="live-mixer-strip" data-channel="${c.meter}">
   <div class="live-mixer-strip-heading"><strong data-mixer-name="${c.meter}">${c.label}</strong><output id="${c.out}">—</output></div>
   <div class="mixer-meter" title="Nível do sinal de áudio — indicador, não altera o volume"><div id="${c.level}" class="mixer-meter-bar"></div></div>
   <div class="mixer-fader-wrap" title="Arraste para ajustar o volume"><input id="${c.id}" type="range" min="0" max="100" step="1" aria-label="Volume ${c.label}"></div>
   <div class="mixer-strip-bottom"><button type="button" id="mute${c.meter}" class="mixer-mute" aria-label="Silenciar ${c.label}" aria-pressed="false">MUTE</button><small>${c.note}</small></div>
  </section>`).join('')}</div>
  <div class="live-mixer-foot"><div class="grade-fade-controls"><button type="button" id="mixGradeFade" class="grade-fade-button" aria-pressed="false">↘ FADE GRADE</button><label>Duração <select id="mixFadeSeconds" aria-label="Duração do fade da grade"><option value="1">1 s</option><option value="2">2 s</option><option value="3">3 s</option><option value="5">5 s</option><option value="8">8 s</option></select></label></div>
   <details class="mixer-options"><summary title="Ajustar os faders e verificar placas" aria-label="Mais opções da mesa de áudio">⚙</summary><div class="mixer-options-body"><label class="mixer-orientation-label">Faders <select id="mixerOrientation" aria-label="Orientação dos faders"><option value="horizontal">Horizontais</option><option value="vertical">Verticais</option></select></label><button type="button" id="mixDetect" title="Verificar placas sem interromper o áudio">↻ Verificar placas</button><small class="mixer-foot-note">O mestre AR controla o que sai na placa OFICIAL. BOTÕES, PRÉ-ESCUTA e AUXILIAR em outras placas permanecem independentes. Cada medidor individual mostra o sinal antes do volume AR; o VU superior mostra o áudio enviado ao ar.</small><div class="mixer-route-details"><strong>Destinos e estado das placas de som</strong><div id="mixDeviceStatus" class="live-mixer-devices" role="status" aria-live="polite"></div><p id="mixDeviceWarning" class="live-mixer-warning" hidden></p></div></div></details>
  </div>`;
 const orientation=$('mixerOrientation');
 try{orientation.value=localStorage.getItem('catarina-mixer-orientation')==='vertical'?'vertical':'horizontal'}catch{orientation.value='horizontal'}
 orientation.title='Escolha faders horizontais ou verticais. O painel ajusta a altura sem alterar sua escolha.';
 panel.dataset.orientation=orientation.value;
 orientation.addEventListener('change',()=>{panel.dataset.orientation=orientation.value;try{localStorage.setItem('catarina-mixer-orientation',orientation.value)}catch{}});
 const fadeSelect=$('mixFadeSeconds');try{fadeSelect.value=['1','2','3','5','8'].includes(localStorage.getItem('catarina.gradeFade.seconds'))?localStorage.getItem('catarina.gradeFade.seconds'):'2'}catch{fadeSelect.value='2'}
 engine.gradeFadeSeconds=Number(fadeSelect.value);
 fadeSelect.addEventListener('change',()=>{engine.gradeFadeSeconds=Number(fadeSelect.value);try{localStorage.setItem('catarina.gradeFade.seconds',fadeSelect.value)}catch{}});
 $('mixGradeFade').addEventListener('click',()=>{
  if(!state||(!engine.nativeOfficial&&!engine.ctx)||engine.nativeOfficial&&engine.mode==='stopped'){
   toast('Inicie uma reprodução para usar o fade da grade.');return;
  }
  if(engine.nativeOfficial)engine.nativeGradeFade();else engine.fadeGrade();
  renderMixer();
 });
 // Muting is an operator's temporary action; it never overwrites persisted fader positions.
 window.catarinaMixer={gainFactor:name=>muted[name]?0:1,render:()=>renderMixer(),updateMeters(){
  const sound=engine.mixerMeters||{},voice=engine.decks||[];
  function getLevel(analyser,data){if(!analyser||!data)return 0;analyser.getByteTimeDomainData(data);let sum=0;for(const n of data){const v=(n-128)/128;sum+=v*v}return Math.min(100,Math.sqrt(sum/data.length)*210)}
  function nativeLevel(levels){
   if(!levels||performance.now()-levels.at>950)return 0;
   return Math.min(100,Math.hypot(levels.left||0,levels.right||0)/Math.SQRT2*210);
  }
  function signal(meter){
   if(engine.nativeOfficial){
    if(meter==='official')return nativeLevel(window.catarinaOnAirNativeLevels?.(engine)||window.catarinaNativeOfficialLevels);
    if(meter==='grade'){
     // Fonte WASAPI = PCM antes do volume. O VU da GRADE deve seguir tanto
     // seu fader/MUTE quanto o FADE GRADE, mas NAO o mestre AR.
     // Assim, baixar AR a zero nao apaga o VU da GRADE; o fade sim.
     const s=state?.settings||{},fade=engine.nativeGradeFactor?.()??(engine.gradeFaded?0:1);
     const voice=['voice','news'].includes(engine.active?.track?.kind)?(s.voiceVolume??1)*(window.catarinaMixer?.gainFactor('voice')??1):1;
     const gain=Math.max(0,Math.min(1,(s.gradeVolume??1)*fade*(window.catarinaMixer?.gainFactor('grade')??1)*voice));
     return nativeLevel(window.catarinaNativeOfficialSourceLevels||window.catarinaNativeOfficialLevels)*gain;
    }
    if(meter==='voice')return ['voice','news'].includes(engine.active?.track?.kind)?nativeLevel(window.catarinaNativeOfficialSourceLevels||window.catarinaNativeOfficialLevels):0;
   }
   if(meter==='buttons'&&window.catarinaNativeButtonsActive)return nativeLevel(window.catarinaNativeButtonsSourceLevels||window.catarinaNativeButtonsLevels);
   if(meter==='aux'&&window.catarinaNativeAuxActive)return nativeLevel(window.catarinaNativeAuxSourceLevels||window.catarinaNativeAuxLevels);
   // A pre-escuta mede o sinal APOS seu fader: em 0% o medidor zera.
   // SourceLevels representa o PCM antes do volume e nao serve para este VU.
   if(meter==='cue'&&window.catarinaNativeCueActive)return nativeLevel(window.catarinaNativeCueLevels);
   if(!engine.ctx)return 0;
   if(meter==='official')return getLevel(engine.analyser,engine.meterData);
   if(meter==='grade')return getLevel(engine.gradeMeter,engine.gradeMeterData);
   if(meter==='voice')return Math.max(0,...voice.filter(d=>d.track&&['voice','news'].includes(d.track.kind)).map(d=>getLevel(d.voiceMeter,d.voiceMeterData)));
   const info=sound[meter];return info?getLevel(info.node,info.data):0;
  }
  for(const c of channels){const el=$(c.level);if(!el)continue;const level=signal(c.meter),width=level.toFixed(1)+'%',glow=Math.min(1,level/55).toFixed(2);
   // A amplitude ja vem medida do PCM. Nao suavize artificialmente: o
   // medidor deve responder no instante da amostra, independente do fade.
   if(el.style.width!==width)el.style.width=width;
   if(el.style.getPropertyValue('--meter-glow')!==glow)el.style.setProperty('--meter-glow',glow);
   el.parentElement.classList.toggle('has-signal',level>1.2)}
 }};
 let saving=Promise.resolve();
 function destinationFor(name,key){
  const route={official:'Official',buttons:'Buttons',cue:'Cue',aux:'Aux'}[name];
  const native=name==='official'?engine.nativeOfficial:(state.settings[name==='buttons'?'buttonsEngine':name==='cue'?'cueEngine':'auxEngine']||'wasapi')==='wasapi';
  const nativeID=state.settings['wasapi'+route+'Device'];
  return native&&nativeID?{id:nativeID,native:true}:{id:state.settings[key]||'',native:false};
 }
 function statusFor(name,key){
  const destination=destinationFor(name,key),id=destination.id,list=detectedOutputs||[],bus=engine.router?.buses[name];
  if(destination.native)return {label:'WASAPI · saída física configurada',state:'ativa'};
  if(!id)return {label:'Padrão do Windows',state:'padrao'};
  const device=list.find(d=>d.deviceId===id);
  if(!device)return list.length?{label:'Placa configurada não encontrada',state:'ausente'}:{label:'Identificação pendente · verificar placas',state:'padrao'};
  return {label:device.label||'Saída identificada',state:bus?.id===id&&!bus.audio.paused?'ativa':'disponivel'};
 }
 function renderMixer(){
  if(!state)return;
  for(const c of channels){const input=$(c.id),label=channelLabel(c),percent=Math.round((state.settings[c.key]??1)*100);if(document.activeElement!==input)input.value=String(percent);input.style.setProperty('--fader-fill',input.value+'%');input.title='Volume '+label+': '+input.value+'%';input.setAttribute('aria-label','Volume '+label);$(c.out).textContent=input.value+'%';const strip=input.closest('.live-mixer-strip'),heading=strip.querySelector?.('[data-mixer-name]');if(heading)heading.textContent=label;strip.classList.toggle('muted-channel',muted[c.meter]);const b=$('mute'+c.meter);b.setAttribute('aria-label','Silenciar '+label);b.setAttribute('aria-pressed',String(muted[c.meter]));b.textContent=muted[c.meter]?'MUTADO':'MUTE'}
  const fade=$('mixGradeFade');fade.textContent=engine.gradeFaded?'↗ VOLTAR GRADE':'↘ FADE GRADE';fade.setAttribute('aria-pressed',String(engine.gradeFaded));
  const rows=[['official','officialDevice'],['buttons','buttonsDevice'],['cue','cueDevice'],['aux','auxDevice']].map(([name,key])=>{
   const status=statusFor(name,key),el=document.createElement('div');el.className='live-mixer-device '+status.state;
   const dot=document.createElement('span');dot.className='mixer-led';dot.setAttribute('aria-hidden','true');
   const label=document.createElement('strong');label.textContent=state.settings.outputLabels?.[name]?.trim()||outputDefaults[name];
   const desc=document.createElement('small');desc.textContent=status.label;
   el.append(dot,label,desc);return el;
  });
  $('mixDeviceStatus').replaceChildren(...rows);
  const official=destinationFor('official','officialDevice'),cue=destinationFor('cue','cueDevice');
  const same=official.native===cue.native&&official.id===cue.id;
  const warning=$('mixDeviceWarning');warning.hidden=!same;
  warning.textContent=same?'⚠ '+(state.settings.outputLabels?.official?.trim()||'AR')+' e '+(state.settings.outputLabels?.cue?.trim()||'PRÉ-ESCUTA')+' usam o mesmo destino ('+(official.id?'placa selecionada':'padrão do Windows')+'). A pré-escuta pode ser transmitida! Para usar o fone Bluetooth, selecione-o em Ajustes → Saídas de áudio.':'';
 }
 async function save(){
  if(!state)return;const snapshot={...state.settings};
  saving=saving.catch(()=>{}).then(async()=>{try{await api('settings',snapshot)}catch(error){toast('Não foi possível salvar os volumes: '+error.message,true)}});
  await saving;
 }
 for(const c of channels){
  const input=$(c.id);input.addEventListener('input',()=>{if(!state)return;state.settings[c.key]=Number(input.value)/100;input.style.setProperty('--fader-fill',input.value+'%');input.title='Volume '+channelLabel(c)+': '+input.value+'%';$(c.out).textContent=input.value+'%';engine.applySettings();engine.nativeSyncVolume?.();window.catarinaNativeCartSyncVolume?.();window.catarinaNativeCueSyncVolume?.()});
  input.addEventListener('change',save);
  $('mute'+c.meter).addEventListener('click',()=>{muted[c.meter]=!muted[c.meter];renderMixer();engine.applySettings();engine.nativeSyncVolume?.();window.catarinaNativeCartSyncVolume?.();window.catarinaNativeCueSyncVolume?.()});
 }
 // A orientacao e uma escolha do operador. Em paineis baixos, reduza a
 // altura dos cursores; nunca volte silenciosamente ao modo horizontal.
 const mixerOwner=panel.closest('.mixer-panel');
 const setOrientation=value=>{if(panel.dataset.orientation!==value)panel.dataset.orientation=value};
 const clearFaderHeight=()=>{if(panel.style.getPropertyValue('--mixer-fader-height'))panel.style.removeProperty('--mixer-fader-height')};
 const resizeMixer=()=>{
  const owner=mixerOwner,custom=!!panel.closest('.studio-canvas.layout-custom'),body=owner?.querySelector('.module-body');
  const density=!custom?'normal':body?.clientHeight<300?'ultra':body?.clientHeight<390?'compact':'normal';
  if(owner&&owner.dataset.density!==density)owner.dataset.density=density;
  if(orientation.value!=='vertical'){setOrientation('horizontal');clearFaderHeight();return}
  setOrientation('vertical');
  if(!custom||!body){clearFaderHeight();return}
  // Leia as colunas da grade JA vertical. Antes se lia a grade horizontal
  // (2 colunas), calculava-se 3 linhas e o seletor parecia quebrado.
  const grid=panel.querySelector('.live-mixer-grid');
  const cols=getComputedStyle(grid).gridTemplateColumns.split(' ').filter(Boolean).length;
  const rows=Math.max(1,Math.ceil(channels.length/Math.max(1,cols)));
  const usable=body.clientHeight-20-(panel.querySelector('.live-mixer-foot')?.offsetHeight||0)-30;
  const faderHeight=Math.floor(usable/rows)-66;
  // Em modulos muito baixos, a area interna pode rolar sem recortar os
  // comandos ou mudar a orientacao definida pelo locutor.
  const nextHeight=Math.max(72,Math.min(160,faderHeight))+'px';
  if(panel.style.getPropertyValue('--mixer-fader-height')!==nextHeight)panel.style.setProperty('--mixer-fader-height',nextHeight);
 };
 // Um unico observer no contorno fixo do modulo. Nao observe o proprio
 // conteudo que muda a orientacao/altura dos faders: isso criava realimentacao
 // de resize e podia bloquear a interface quando os paineis se ajustavam.
 let mixerResizeQueued=false;
 const queueMixerResize=()=>{
  if(mixerResizeQueued)return;
  mixerResizeQueued=true;
  requestAnimationFrame(()=>{mixerResizeQueued=false;resizeMixer()});
 };
 if(mixerOwner)new ResizeObserver(queueMixerResize).observe(mixerOwner);
 orientation.addEventListener('change',queueMixerResize);resizeMixer();
 $('mixDetect').addEventListener('click',async()=>{
  const button=$('mixDetect');button.disabled=true;
  try{await detectOutputs();renderMixer();toast('Placas identificadas. Confira os destinos na mesa de volumes.')}catch(error){toast('Falha ao identificar placas: '+error.message,true)}finally{button.disabled=false}
 });
 const renderAllBefore=renderAll;renderAll=function(){renderAllBefore();renderMixer()};
 const renderOutputsBefore=renderOutputSelectors;renderOutputSelectors=function(){renderOutputsBefore();renderMixer()};
 navigator.mediaDevices?.addEventListener?.('devicechange',()=>{detectOutputs().then(renderMixer).catch(()=>renderMixer())});
 setInterval(async()=>{
  if(!state||!['studio','settings'].includes(currentView))return;
  if(engine.router)await engine.router.checkDevices();
  try{await detectOutputs()}catch{renderMixer()}
 },15000);
 if(state)renderMixer();
})();
