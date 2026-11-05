'use strict';
/* Medidores L/R fixos na barra do estúdio; modelos, cores e sensibilidade nos Ajustes. */
(()=>{
 const host=document.getElementById('mainStereoVU'),player=document.querySelector('.playout-panel'),seek=player?.querySelector('.seek');
 if(!host||!player||!seek)return;
 const key='catarina.vu.options.v42',previousKey='catarina.vu.options.v40',defaults={position:'topbar',model:'retro',palette:'amber',sensitivity:13,locked:true};
 const allowed={model:['retro','dark','led'],palette:['amber','green','blue','red']};
 let prefs;try{const saved=localStorage.getItem(key),older=saved?null:JSON.parse(localStorage.getItem(previousKey)||'{}');prefs={...defaults,...(saved?JSON.parse(saved):older||{})}}catch(_){prefs={...defaults}}
 for(const [k,values] of Object.entries(allowed))if(!values.includes(prefs[k]))prefs[k]=defaults[k];
 // Positions saved by previous versions never dislodge the on-air VU.
 prefs.position='topbar';prefs.locked=true;
 prefs.sensitivity=Math.max(0,Math.min(24,Number(prefs.sensitivity)||0));
 const controls=document.createElement('div');controls.className='player-controls-row';controls.id='playerControlsRow';
 const transport=player.querySelector('.transport');transport.before(controls);controls.append(transport);
 const dockTop=document.createElement('div');dockTop.id='vuTopbarDock';dockTop.className='vu-topbar-dock';
 const topbar=document.querySelector('.topbar');if(topbar)topbar.insertBefore(dockTop,topbar.querySelector('.live-timers'));
 if(!topbar)player.append(dockTop);
 const strips=[...host.querySelectorAll('.analog-vu')].map((el,i)=>{
  const led=document.createElement('div');led.className='vu-led';led.innerHTML='<span class="vu-led-fill"></span>';
  el.querySelector('.vu-dial').after(led);
  return {el,index:i,needle:el.querySelector('.vu-needle'),bar:led.firstElementChild,level:-36,label:el.querySelector('.vu-foot strong')};
 });
 function save(){try{localStorage.setItem(key,JSON.stringify(prefs))}catch(_){}}
 function position(){
  host.dataset.model=prefs.model;host.dataset.palette=prefs.palette;
  host.classList.remove('vu-free','vu-locked');
  dockTop.append(host);host.style.removeProperty('left');host.style.removeProperty('top');
  document.querySelectorAll('[data-vu-setting]').forEach(el=>el.value=prefs[el.dataset.vuSetting]);
 }
 const panel=document.createElement('article');panel.className='panel vu-settings-panel';
 panel.innerHTML='<div class="panel-head"><div><span class="eyebrow">REPRODUÇÃO PRINCIPAL · L/R</span><h2>Estilo dos medidores de áudio</h2></div></div><div class="form-stack"><p>Os medidores ficam fixos ao lado de ESTÚDIO, na barra superior. Personalize apenas o modelo, a cor e a sensibilidade.</p><div class="form-row"><label>Modelo<select data-vu-setting="model"><option value="retro">Retrô · ponteiros clássicos</option><option value="dark">Ponteiros · grafite moderno</option><option value="led">Barras digitais LED</option></select></label><label>Cor<select data-vu-setting="palette"><option value="amber">Âmbar</option><option value="green">Verde</option><option value="blue">Azul</option><option value="red">Vermelho</option></select></label></div><label>Sensibilidade dos ponteiros <strong id="vuSensitivityText">13 dB</strong><input data-vu-setting="sensitivity" type="range" min="0" max="24" step="1"></label><div class="inline"><button type="button" id="vuRestore">Restaurar visual</button><small>Preferências salvas neste computador.</small></div></div>';
 document.querySelector('#view-settings .settings-grid')?.append(panel);
 function apply(k,v){if(k!=='sensitivity'&&!allowed[k]?.includes(v))return;prefs[k]=k==='sensitivity'?Math.max(0,Math.min(24,Number(v)||0)):v;save();position();document.getElementById('vuSensitivityText').textContent=prefs.sensitivity+' dB'}
 panel.addEventListener('input',e=>{if(e.target.dataset.vuSetting)apply(e.target.dataset.vuSetting,e.target.value)});
 panel.querySelector('#vuRestore').addEventListener('click',()=>{prefs={...defaults};save();position();document.getElementById('vuSensitivityText').textContent='13 dB'});
 function update(audioEngine){
  for(const s of strips){
   const metre=audioEngine?.ctx?.state==='running'&&!audioEngine?.nativeOfficial?audioEngine.stereoMeters?.[s.index]:null;let db=-100;
   const native=audioEngine?.nativeOfficial?(window.catarinaOnAirNativeLevels?.(audioEngine)||window.catarinaNativeOfficialLevels):null;
   if(native&&performance.now()-native.at<1100){const rms=s.index?native.right:native.left;if(rms>0.00001)db=20*Math.log10(rms)}
   if(metre){metre.node.getFloatTimeDomainData(metre.data);let power=0,peak=0;
    for(const sample of metre.data){power+=sample*sample;peak=Math.max(peak,Math.abs(sample))}
    const rms=Math.sqrt(power/metre.data.length);
    if(rms>.00001||peak>.00001)db=Math.max(20*Math.log10(Math.max(.00001,rms)),20*Math.log10(Math.max(.00001,peak))-7);
   }
   const target=Math.max(-36,Math.min(3,db+prefs.sensitivity));s.level+=(target-s.level)*(target>s.level?.75:.26);
   s.needle.style.transform=`rotate(${(-56+112*(s.level+36)/39).toFixed(2)}deg)`;
   s.bar.style.width=Math.max(0,Math.min(100,100*(s.level+36)/39))+'%';
   s.el.classList.toggle('has-signal',db>-48);s.el.setAttribute('aria-valuenow',String(Math.max(-36,Math.round(db))));
   s.label.textContent=db<=-60?'−∞ dB':`${Math.max(-59,Math.min(3,Math.round(db)))} dB`;
  }
 }
 // The legacy 100 ms timer also calls update; our 33 FPS refresh reveals
 // transient beats without manufacturing movement while sound is silent.
 window.catarinaAnalogVU.update=update;
 let prev=0;function tick(now){if(now-prev>29){prev=now;update(typeof engine!=='undefined'?engine:null)}requestAnimationFrame(tick)}
 position();document.getElementById('vuSensitivityText').textContent=prefs.sensitivity+' dB';requestAnimationFrame(tick);
 window.catarinaAnalogVU.position=position;window.catarinaAnalogVU.preferences=()=>({...prefs});
})();
