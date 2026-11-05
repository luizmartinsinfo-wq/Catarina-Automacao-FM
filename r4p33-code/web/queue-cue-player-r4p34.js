'use strict';
// R4P34: pré-escuta compacta no estilo Playlist Digital.
// Usa exclusivamente o bus CUE do Catarina: nunca altera o áudio oficial.
(() => {
 const queue=document.getElementById('queue');
 const bar=document.querySelector('.queue-cue-bar');
 if(!queue||!bar)return;
 queue.before(bar);
 bar.classList.add('catarina-cue-player');
 bar.setAttribute('aria-label','Player independente de pré-escuta da grade');
 bar.innerHTML=[
  '<div class="cue-player-heading"><span>◖ PRÉ-ESCUTA</span><strong id="queueCueTitle">Selecione um áudio da grade</strong></div>',
  '<div class="cue-player-line" role="group" aria-label="Comandos de pré-escuta">',
  '<button type="button" id="queueCuePlay" class="cue-player-play" title="Play: ouvir o áudio selecionado" aria-label="Ouvir o áudio completo">▶</button>',
  '<button type="button" id="queueCueChorus" class="cue-player-chorus" title="Escutar refrão salvo no editor de áudio" aria-label="Escutar o refrão marcado">▷</button>',
  '<button type="button" id="queueCueStop" class="cue-player-stop" title="Stop: parar só a pré-escuta" aria-label="Parar pré-escuta">■</button>',
  '<label class="cue-player-progress"><span>CUE</span><input id="queueCueSeek" type="range" min="0" max="1" step="0.1" value="0" disabled aria-label="Corredor do áudio: avançar ou voltar na pré-escuta"><output id="queueCueTime">00:00 / 00:00</output></label>',
  '</div>'
 ].join('');

 const $cue=id=>document.getElementById(id);
 const play=$cue('queueCuePlay'),chorus=$cue('queueCueChorus'),stop=$cue('queueCueStop');
 const seek=$cue('queueCueSeek'),time=$cue('queueCueTime'),title=$cue('queueCueTitle');
 let lastTrackID='',scrubbing=false;
 const finite=n=>Number.isFinite(Number(n))?Number(n):0;
 const stamp=seconds=>{
  const s=Math.max(0,Math.floor(finite(seconds))),h=Math.floor(s/3600),m=Math.floor(s%3600/60),r=s%60;
  return h?String(h).padStart(2,'0')+':'+String(m).padStart(2,'0')+':'+String(r).padStart(2,'0'):
   String(m).padStart(2,'0')+':'+String(r).padStart(2,'0');
 };
 const playable=t=>!!(t?.id&&t.path&&!String(t.id).startsWith('@')&&!['missing','reading','pause'].includes(t.kind));
 const chorusBounds=t=>{
  if(!playable(t)||t.kind!=='music')return null;
  const start=finite(t.chorus?.start),length=finite(t.chorus?.length);
  if(!t.chorus||start<0||length<3||length>90)return null;
  return {start,end:start+length};
 };
 function selectedTrack(){
  const planned=typeof selectedPlanInfo==='function'?selectedPlanInfo():null;
  if(planned){
   const b=planned.block,i=planned.position;
   if(b.disabled||b.removed||Array.isArray(b.playIndices)&&!b.playIndices.includes(i))return null;
   const resolved=entryTrack({trackId:b.trackIds?.[i],selectedTrackId:b.chosenTrackIds?.[i]});
   const item=track(resolved?.id);
   return playable(item)?item:null;
  }
  const en=typeof selectedEntry==='function'?selectedEntry():null;
  if(!en)return null;
  const resolved=entryTrack(en),item=track(resolved?.id);
  return playable(item)?item:null;
 }
 function selectedOrRecent(){
  const selected=selectedTrack();
  if(selected)return selected;
  const active=typeof engine!=='undefined'?engine.previewTrack:null;
  if(playable(active))return track(active.id)||active;
  const prior=lastTrackID&&track(lastTrackID);
  return playable(prior)?prior:null;
 }
 async function listen(refrain=false){
  const t=selectedOrRecent();
  if(!t)throw new Error('Selecione uma música ou comercial na grade para ouvir.');
  if(refrain){
   const bounds=chorusBounds(t);
   if(!bounds)throw new Error('Este áudio não tem refrão marcado. Abra o editor da música e salve o início e a duração do refrão.');
   // O MediaSegment usa IN/OUT do próprio CUE e encerra ao fim do refrão.
   // As marcações de reprodução do áudio original não são alteradas.
   await engine.playPreview(t.id,{isChorus:true,edit:{...(t.edit||{}),in:bounds.start,out:bounds.end}});
  }else{
   // O Play sempre começa de novo, inclusive se o mesmo áudio já está no CUE.
   if(engine.previewTrack?.id===t.id)engine.stopPreview('interrompido');
   await engine.playPreview(t.id);
  }
  lastTrackID=t.id;
  render();
 }
 function bounds(){
  const media=engine.preview,segment=engine.previewSegment;
  const raw=finite(media?.duration)||finite(engine.previewTrack?.duration);
  const start=Math.max(0,finite(segment?.start));
  const end=Number.isFinite(segment?.end)&&segment.end>start?segment.end:raw;
  return {start,end:Math.max(start,end)};
 }
 function render(){
  if(typeof engine==='undefined')return;
  const active=playable(engine.previewTrack)?engine.previewTrack:null;
  if(active)lastTrackID=active.id;
  const target=selectedOrRecent(),trackLabel=active||target;
  play.disabled=!target;
  chorus.disabled=!chorusBounds(target);
  stop.disabled=!active;
  bar.classList.toggle('cue-is-playing',!!active&&!engine.preview?.paused);
  const label=trackLabel?(trackLabel.artist?trackLabel.artist+' — ':'')+(trackLabel.title||trackLabel.code||'Áudio'):'Selecione um áudio da grade';
  title.textContent=active?'◖ '+label:label;
  title.title=label;
  const range=active?bounds():{start:0,end:0};
  const enabled=!!active&&range.end>range.start+.05;
  seek.disabled=!enabled;
  seek.min=String(range.start);
  seek.max=String(enabled?range.end:1);
  const current=enabled?Math.max(range.start,Math.min(range.end,finite(engine.preview?.currentTime))):0;
  if(!scrubbing)seek.value=String(current);
  time.textContent=stamp(scrubbing?seek.value:current)+' / '+stamp(range.end);
  seek.setAttribute('aria-valuetext',stamp(current)+' de '+stamp(range.end));
 }
 document.addEventListener('click',async event=>{
  const button=event.target.closest?.('#queueCuePlay,#queueCueChorus');
  if(!button)return;
  try{await busy(button,()=>listen(button.id==='queueCueChorus'))}
  catch(error){toast(error.message,true)}
  finally{render()}
 });
 seek.addEventListener('pointerdown',()=>{scrubbing=true});
 seek.addEventListener('pointerup',()=>{scrubbing=false;render()});
 seek.addEventListener('blur',()=>{scrubbing=false;render()});
 seek.addEventListener('input',()=>{
  if(seek.disabled||!engine.previewTrack||!engine.preview)return;
  const range=bounds(),position=Math.min(range.end-.01,Math.max(range.start,finite(seek.value)));
  if(Number.isFinite(position)&&position>=0){
   try{engine.preview.currentTime=position}catch(error){toast('Não foi possível avançar neste áudio.',true)}
  }
  time.textContent=stamp(position)+' / '+stamp(range.end);
 });
 // Atualiza cursor, duração e disponibilidade sem redesenhar a playlist.
 const ticker=setInterval(render,180);
 window.addEventListener('pagehide',()=>clearInterval(ticker),{once:true});
 render();
 window.catarinaQueueCuePlayer={render,stamp,chorusBounds};
})();
