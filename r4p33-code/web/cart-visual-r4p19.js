'use strict';
// R4P19: decora somente os disparos; nao altera o motor, o LOOP nem as saidas.
// O desenho da onda e uma miniatura estilizada; a posicao de reproducao e real.
(function installCartVisuals(){
 if(typeof renderCarts!=='function')return;
 const originalRender=renderCarts;
 const glyphs={
  music:'<path d="M9 18V5l12-2v13"/><ellipse cx="6" cy="18" rx="3" ry="2"/><ellipse cx="18" cy="16" rx="3" ry="2"/>',
  microphone:'<rect x="9" y="2" width="6" height="12" rx="3"/><path d="M5 10a7 7 0 0 0 14 0M12 17v5M8 22h8"/>',
  megaphone:'<path d="M3 11v2a2 2 0 0 0 2 2h2l2 5h3l-2-5h2l8 4V5l-8 4H5a2 2 0 0 0-2 2Z"/>',
  clock:'<circle cx="12" cy="12" r="9"/><path d="M12 6v6l4 2"/>',
  headphones:'<path d="M3 14v-2a9 9 0 0 1 18 0v2M3 14h4v7H5a2 2 0 0 1-2-2v-5ZM21 14h-4v7h2a2 2 0 0 0 2-2v-5Z"/>',
  lightning:'<path d="m13 2-9 12h7l-1 8 10-13h-7l1-7Z"/>',
  vinyl:'<circle cx="12" cy="12" r="9"/><circle cx="12" cy="12" r="2"/><path d="M16 5a8 8 0 0 1 3 4M5 16a8 8 0 0 0 4 3"/>',
  wave:'<path d="M2 12h2l2-6 3 12 3-14 3 16 3-10 2 2h2"/>',
  jingle:'<path d="m12 2 2 7 7 3-7 2-2 8-3-8-7-2 7-3 3-7Z"/>',
  news:'<rect x="3" y="3" width="18" height="18" rx="2"/><path d="M7 7h5v5H7zM15 8h3M15 11h3M7 16h11"/>',
  radio:'<rect x="3" y="8" width="18" height="13" rx="2"/><path d="m5 8 13-5M7 12h8M7 16h5"/><circle cx="17" cy="16" r="2"/>',
  broadcast:'<circle cx="12" cy="12" r="2"/><path d="M8 8a6 6 0 0 0 0 8m8-8a6 6 0 0 1 0 8M5 5a10 10 0 0 0 0 14m14-14a10 10 0 0 1 0 14"/>',
  bell:'<path d="M18 8a6 6 0 0 0-12 0c0 7-3 7-3 9h18c0-2-3-2-3-9ZM10 21h4"/>',
  phone:'<path d="M4 3h4l2 5-2 2a17 17 0 0 0 6 6l2-2 5 2v4a2 2 0 0 1-2 2A17 17 0 0 1 2 5a2 2 0 0 1 2-2Z"/>',
  siren:'<path d="M4 15h16l-2-8a6 6 0 0 0-12 0l-2 8ZM3 19h18M12 2V1M3 6 1 4m20 2 2-2"/>',
  speaker:'<path d="M4 9h4l5-4v14l-5-4H4zM17 9a5 5 0 0 1 0 6M20 6a9 9 0 0 1 0 12"/>',
  guitar:'<path d="m14 4 6-2 2 2-2 6-4 1-2 4-3 5a5 5 0 0 1-7-7l5-3 4-2 1-4Z"/><circle cx="9" cy="15" r="2"/>',
  piano:'<rect x="2" y="5" width="20" height="14" rx="2"/><path d="M6 5v14m4-14v14m4-14v14m4-14v14M4 5v7h4V5m4 0v7h4V5"/>',
  drum:'<ellipse cx="12" cy="8" rx="9" ry="4"/><path d="M3 8v9a9 4 0 0 0 18 0V8M3 12l18 5M21 12 3 17"/>',
  cloud:'<path d="M19 19H7a5 5 0 0 1-1-10 7 7 0 0 1 13-1 5.5 5.5 0 0 1 0 11Z"/>',
  sun:'<circle cx="12" cy="12" r="4"/><path d="M12 2v2m0 16v2M4.93 4.93l1.41 1.41m11.32 11.32 1.41 1.41M2 12h2m16 0h2M4.93 19.07l1.41-1.41M17.66 6.34l1.41-1.41"/>',
  moon:'<path d="M20 15a8 8 0 0 1-11-11 9 9 0 1 0 11 11Z"/>',
  star:'<path d="m12 2 3.1 6.6 7.2 1-5.2 5.2 1.2 7.2-6.3-3.4-6.3 3.4 1.2-7.2-5.2-5.2 7.2-1Z"/>',
  heart:'<path d="M20.8 4.8a5.5 5.5 0 0 0-7.8 0L12 5.9l-1.1-1.1a5.5 5.5 0 0 0-7.8 7.8L12 21l8.8-8.4a5.5 5.5 0 0 0 0-7.8Z"/>',
  smile:'<circle cx="12" cy="12" r="9"/><path d="M8 14c2 3 6 3 8 0M8 9h.01M16 9h.01"/>',
  calendar:'<rect x="3" y="5" width="18" height="16" rx="2"/><path d="M7 2v6m10-6v6M3 10h18M8 15h3"/>',
  play:'<circle cx="12" cy="12" r="10"/><path d="m10 7 7 5-7 5Z"/>',
  repeat:'<path d="m17 2 4 4-4 4M3 11V8a2 2 0 0 1 2-2h16M7 22l-4-4 4-4m14-1v3a2 2 0 0 1-2 2H3"/>',
  sparkle:'<path d="m12 2 2.2 7.8L22 12l-7.8 2.2L12 22l-2.2-7.8L2 12l7.8-2.2L12 2ZM19 2v4m-2-2h4"/>',
  podcast:'<circle cx="12" cy="11" r="2"/><path d="M10 16h4l1 6H9l1-6ZM7 15a7 7 0 1 1 10 0M4 18a11 11 0 1 1 16 0"/>',
  timer:'<circle cx="12" cy="13" r="9"/><path d="M12 13l4-3M10 2h4M19 5l2-2"/>',
  film:'<rect x="3" y="4" width="18" height="16" rx="2"/><path d="M7 4v16M17 4v16M3 9h4m-4 6h4m10-6h4m-4 6h4"/>',
  folder:'<path d="M3 7a2 2 0 0 1 2-2h5l2 2h7a2 2 0 0 1 2 2v10a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2Z"/>',
  alert:'<path d="m12 2 10 19H2L12 2ZM12 9v5m0 4h.01"/>',
  flag:'<path d="M4 22V4m0 1c5-5 10 5 16 0v12c-6 5-11-5-16 0"/>',
  trophy:'<path d="M7 3h10v7a5 5 0 0 1-10 0V3ZM7 5H3v3a4 4 0 0 0 4 4m10-7h4v3a4 4 0 0 1-4 4M12 15v5m-5 2h10M8 20h8"/>',
  microphone2:'<path d="m18 2 4 4-4 4-4-4 4-4ZM14 6l-8 8a4 4 0 0 0 6 6l8-8M8 18l-3 3"/>',
  volume:'<path d="M3 9h4l5-4v14l-5-4H3zM16 9a4 4 0 0 1 0 6M19 6a8 8 0 0 1 0 12"/>',
  equalizer:'<path d="M4 4v16M12 4v16M20 4v16M1 9h6M9 15h6M17 8h6"/>',
  zap:'<path d="M4 12h6l2-9 2 18 2-9h4"/>'
 };
 const patterns=new Map();
 function iconFor(trackData,label,index){
  const value=String(label||'').normalize('NFD').replace(/[\u0300-\u036f]/g,'').toLowerCase();
  if(/hora|relogio/.test(value))return 'clock';
  if(/trilha|cama|fundo/.test(value))return 'wave';
  if(/boletim|noticia|jornal/.test(value))return 'news';
  if(/chamada|spot|comercial|anuncio/.test(value))return 'megaphone';
  if(/efeito|transicao|sinal/.test(value))return 'lightning';
  if(/locucao|voz|microfone/.test(value))return 'microphone';
  if(/jingle|vinheta|abertura/.test(value))return 'jingle';
  const kind=trackData?.kind||'';
  if(kind==='bed')return 'wave';
  if(kind==='news')return 'news';
  if(kind==='voice'||kind==='tts')return 'microphone';
  if(kind==='commercial')return 'megaphone';
  return ['music','vinyl','headphones'][index%3];
 }
 function waveform(key){
  if(patterns.has(key))return patterns.get(key);
  let seed=2166136261;
  for(const character of String(key))seed=Math.imul(seed^character.charCodeAt(0),16777619)>>>0;
  let path='';
  for(let i=0;i<44;i++){
   seed=(Math.imul(seed,1664525)+1013904223)>>>0;
   const height=5+(seed%17),x=(i*2.28+.8).toFixed(1),top=((26-height)/2).toFixed(1);
   path+=`M${x} ${top}v${height} `;
  }
  patterns.set(key,path);return path;
 }
 function svg(path){return `<svg viewBox="0 0 101 26" preserveAspectRatio="none" aria-hidden="true"><path d="${path}" fill="none" stroke="currentColor" stroke-linecap="round" stroke-width="1.4"/></svg>`}
 function iconSvg(kind){return `<svg viewBox="0 0 24 24" aria-hidden="true" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">${glyphs[kind]}</svg>`}
 window.catarinaCartIconSvg=kind=>glyphs[kind]?iconSvg(kind):'';
 function clock(seconds){
  const n=Math.max(0,Math.floor(Number(seconds)||0));
  return (n>=3600?String(Math.floor(n/3600)).padStart(2,'0')+':':'')+String(Math.floor(n%3600/60)).padStart(2,'0')+':'+String(n%60).padStart(2,'0');
 }
 function duration(t){return typeof trackDuration==='function'?trackDuration(t):Number(t?.duration)||0}
 function progressTime(elapsed,total){
  // Vinhetas muito curtas precisam mostrar decimos: 00:00 so muda 1 vez/s.
  if(total<10)return Math.min(total,Math.max(0,elapsed)).toFixed(1)+'/'+total.toFixed(1)+'s';
  return clock(elapsed)+' / '+clock(total);
 }
 function decorate(){
  if(!state)return;
  const buttons=document.querySelectorAll('#studioButtonsPane #carts .cart[data-cart]');
  for(const button of buttons){
   const index=Number(button.dataset.cart),id=cartTrackId(index),t=id?track(id):null;
   const opt=cartOption(index),name=opt.label||t?.title||'Botao vazio';
   if(!t)continue;
   const icon=glyphs[opt.icon]?opt.icon:iconFor(t,name,index),path=waveform(id),playing=cartPlaying(index,id);
   button.classList.toggle('cart-next-on',!!opt.next);
   const follow=opt.loop?'↻ LOOP':opt.next?(CART_FOLLOW_LABELS[opt.next]||'PRÓXIMO'):'';
   const stateLabel=playing?'▶ TOCANDO'+(follow?' · '+follow:''):'';
   button.classList.add('cart-visual');
   button.insertAdjacentHTML('beforeend',`<span class="cart-v-icon" data-icon="${icon}" aria-hidden="true">${iconSvg(icon)}</span><span class="cart-v-wave" aria-hidden="true"><span class="cart-v-wave-base">${svg(path)}</span><span class="cart-v-wave-fill">${svg(path)}</span></span><span class="cart-v-time" aria-hidden="true">${clock(duration(t))}</span><span class="cart-v-progress" aria-hidden="true"></span>${playing?'<span class="cart-v-status">'+stateLabel+'</span>':''}`);
   const loop=button.querySelector('.cart-loop-led');if(loop)loop.textContent='↻ LOOP';
  }
  updateProgress();
  if(engine.overlayTrack||window.catarinaCartPoly?.anyPlaying())startTicker();
 }
 function updateProgress(){
  // Several cart waveforms can advance concurrently, even across banks.
  const poly=window.catarinaCartPoly;
  if(poly?.anyPlaying())for(const button of document.querySelectorAll('#studioButtonsPane #carts .cart[data-cart]')){
   const p=poly.progress(Number(button.dataset.cart));if(!p)continue;
   const total=Math.max(.01,p.duration),pct=Math.min(100,Math.max(0,p.elapsed/total*100));
   const fill=button.querySelector('.cart-v-wave-fill'),bar=button.querySelector('.cart-v-progress'),label=button.querySelector('.cart-v-time');
   if(fill)fill.style.clipPath='inset(0 '+(100-pct).toFixed(2)+'% 0 0)';
   if(bar)bar.style.width=pct.toFixed(2)+'%';
   if(label)label.textContent=progressTime(p.elapsed,total);
   button.setAttribute('aria-valuenow',String(Math.round(pct)));
  }
  const index=engine?.overlayCart,t=engine?.overlayTrack,segment=engine?.overlaySegment,audio=engine?.overlay;
  if(index===null||index===undefined||!t)return;
  const button=document.querySelector(`#studioButtonsPane #carts .cart[data-cart="${index}"]`);
  if(!button||!button.classList.contains('cart-visual'))return;
  const native=globalThis.catarinaNativeCartProgress;
  // O WASAPI nao atualiza overlay.currentTime: seu relogio chega via
  // native-cart?levels=1. Nas vinhetas de 3 segundos, interpolar entre
  // consultas torna a barra fluida sem alterar a reproducao do audio.
  const nativeMatches=native&&native.trackId===t.id&&native.index===index;
  if(!nativeMatches&&(!segment||!audio))return;
  const total=nativeMatches?Math.max(.01,Number(native.duration)||duration(t)||.01):Math.max(.01,segment.end-segment.start);
  const elapsed=nativeMatches
   ?Math.min(total,Math.max(0,(Number(native.elapsed)||0)+(native.playing?Math.min(.15,Math.max(0,(performance.now()-native.at)/1000)):0)))
   :Math.min(total,Math.max(0,audio.currentTime-segment.start));
  const pct=Math.min(100,Math.max(0,elapsed/total*100));
  const fill=button.querySelector('.cart-v-wave-fill'),bar=button.querySelector('.cart-v-progress'),label=button.querySelector('.cart-v-time');
  if(fill)fill.style.clipPath='inset(0 '+(100-pct).toFixed(2)+'% 0 0)';
  if(bar)bar.style.width=pct.toFixed(2)+'%';
  if(label)label.textContent=progressTime(elapsed,total);
  button.setAttribute('aria-valuenow',String(Math.round(pct)));
 }
 let animation=0,last=0;
 function frame(now){
  animation=0;
  if(!engine?.overlayTrack&&!window.catarinaCartPoly?.anyPlaying())return;
  // 30 fps quando o clipe e curto; 11 fps bastam para audios longos.
  const native=globalThis.catarinaNativeCartProgress;
  const length=native&&native.trackId===engine.overlayTrack?.id&&native.index===engine.overlayCart
   ?Number(native.duration)||0:(engine.overlaySegment?.end||0)-(engine.overlaySegment?.start||0);
  if(now-last>=(length>0&&length<=6?33:90)){last=now;updateProgress()}
  animation=requestAnimationFrame(frame);
 }
 function startTicker(){if(!animation)animation=requestAnimationFrame(frame)}
 renderCarts=function(){originalRender();decorate()};
 if(typeof state!=='undefined'&&state)renderCarts();
})();
