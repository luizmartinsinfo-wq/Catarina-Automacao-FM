'use strict';
// Floating chorus production editor. Music is decoded locally only when requested;
// the original media and the on-air deck are never changed by editing/exporting.
(function installChorusWaveform(){
 const dialog=$('chorusDialog'),form=$('chorusForm');if(!dialog||!form)return;
 const fields=form.querySelector('.form-row');
 const panel=document.createElement('section');panel.className='chorus-wave-panel';
 panel.innerHTML=`<div class="chorus-wave-head"><strong>FORMA DE ONDA · REFRÃO E REPRODUÇÃO</strong><span id="chorusWaveHint">Arraste no gráfico para marcar início e fim</span></div>
 <section class="chorus-audio-marks" aria-label="Marcação de início e fim da reprodução">
  <div class="chorus-audio-mark-title"><strong>✂ MARCAÇÕES DO ÁUDIO</strong><small>Marcadores vermelhos no gráfico · independentes do refrão amarelo</small></div>
  <div class="form-row chorus-audio-mark-inputs"><label>Início do áudio (segundos)<input id="chorusAudioIn" type="number" min="0" step="0.01" value="0"></label><label>Fim do áudio (0 = fim original)<input id="chorusAudioOut" type="number" min="0" step="0.01" value="0"></label></div>
  <div class="chorus-audio-mark-actions"><button type="button" id="chorusListenTrim">▶ Ouvir trecho da reprodução</button><button type="button" id="chorusSaveAudioMarks" class="primary">Salvar início e fim</button><button type="button" id="chorusResetAudioMarks">Restaurar início/fim</button></div>
  <small id="chorusAudioMarkStatus" role="status">Pegue e arraste diretamente as linhas ou os nomes vermelhos INÍCIO/FIM. Não precisa trocar de modo.</small>
 </section>
 <section class="chorus-audio-marks" aria-label="Ponto de transição independente"><div class="chorus-audio-mark-title"><strong>⇄ PONTO SEGUE · TRANSIÇÃO</strong><small>Marcador roxo, independente do IN, OUT e refrão</small></div><div class="form-row"><label>Começar transição aos (segundos da música; 0 = automático)<input id="chorusSegueAt" type="number" min="0" step="0.01" value="0"></label><button type="button" id="chorusSaveSegue">Salvar SEGUE</button></div><small id="chorusSegueStatus">Use o modo SEGUE no gráfico para escolher onde a próxima música começa.</small></section>
 <div class="chorus-marker-modes" role="group" aria-label="O que editar na forma de onda"><span>EDITAR NO GRÁFICO:</span><button type="button" id="chorusModeRefrain" aria-pressed="true">♫ Refrão · amarelo</button><button type="button" id="chorusModeAudio" aria-pressed="false">✂ Início / fim · vermelho</button><button type="button" id="chorusModeSegue" aria-pressed="false">⇄ SEGUE · roxo</button></div>
 <div class="v48-wave-tools"><button type="button" id="chorusZoomOut" aria-label="Diminuir zoom da onda">− Zoom</button><button type="button" id="chorusZoomIn" aria-label="Aumentar zoom da onda">＋ Zoom</button><button type="button" id="chorusZoomFit">Ajustar toda a música</button><output id="chorusZoomValue">100%</output><small>Ctrl + roda do mouse: zoom · Shift + roda: navegar no gráfico</small></div>
 <canvas id="chorusWave" height="160" role="img" aria-label="Forma de onda da música: marcadores amarelos para o refrão e marcadores vermelhos para início e fim da reprodução"></canvas>
 <div class="chorus-wave-times"><span id="chorusWaveIn">00:00</span><strong id="chorusWavePosition">00:00 / 00:00</strong><span id="chorusWaveOut">00:00</span></div>
 <input id="chorusSeek" aria-label="Avançar ou retroceder a pré-escuta da música" type="range" min="0" max="1" step="0.01" value="0">
 <div class="inline chorus-extra-buttons"><button type="button" id="chorusMarkEnd">⌖ Marcar fim aqui</button><button type="button" id="chorusExport">↓ Exportar refrão WAV</button></div>`;
 fields.after(panel);
 const canvas=$('chorusWave'),seek=$('chorusSeek'),hint=$('chorusWaveHint');
 let cache=null,pending=null,token=0,lastDraw=0,markMode='refrain',zoom=1,viewStart=0;
 const fmt=s=>{s=Math.max(0,Number(s)||0);return `${String(Math.floor(s/60)).padStart(2,'0')}:${String(Math.floor(s%60)).padStart(2,'0')}`};
 const clamp=(n,a,b)=>Math.max(a,Math.min(b,n));
 const wholeSecond=(value,max=Infinity)=>{const n=Number(String(value).replace(',','.'));if(!Number.isFinite(n)||n<0)throw Error('Marcação inválida: informe segundos positivos.');return Math.max(0,Math.min(Math.round(n),Number.isFinite(max)?Math.floor(max):Infinity));};
 const song=()=>track($('chorusTrack').value);
 const sleep=()=>new Promise(resolve=>setTimeout(resolve,0));
 function note(text){hint.textContent=text}
 function totalSeconds(){return cache?.buffer.duration||Number(song()?.duration)||0}
 function visibleRange(){const total=Math.max(.01,totalSeconds()),duration=total/zoom;viewStart=clamp(viewStart,0,total-duration);return {start:viewStart,duration,total}}
 function viewX(seconds,width){const view=visibleRange();return (seconds-view.start)/view.duration*width}
 function setZoom(value,anchor=.5){const old=visibleRange(),position=old.start+clamp(anchor,0,1)*old.duration;zoom=clamp(value,1,24);const view=visibleRange();viewStart=clamp(position-clamp(anchor,0,1)*view.duration,0,view.total-view.duration);$('chorusZoomValue').textContent=Math.round(zoom*100)+'%';redraw()}
 function audioBounds(){const total=totalSeconds(),start=clamp(Number($('chorusAudioIn').value)||0,0,Math.max(0,total-.05)),rawEnd=Number($('chorusAudioOut').value)||0,end=rawEnd?clamp(rawEnd,0,total):total;return {start,end,total}}
 function setAudioBounds(start,end){const total=totalSeconds();if(total<=.05)return;start=clamp(start,0,total-.05);end=clamp(end,start+.05,total);$('chorusAudioIn').value=start.toFixed(2);$('chorusAudioOut').value=(total-end<.015?'0':end.toFixed(2));$('chorusAudioMarkStatus').textContent='Prévia das marcações vermelhas. Clique em Salvar início e fim para aplicar na grade.';redraw()}
 function setMode(mode){markMode=['audio','segue'].includes(mode)?mode:'refrain';$('chorusModeRefrain').setAttribute('aria-pressed',String(markMode==='refrain'));$('chorusModeAudio').setAttribute('aria-pressed',String(markMode==='audio'));$('chorusModeSegue').setAttribute('aria-pressed',String(markMode==='segue'));canvas.classList.toggle('editing-audio',markMode==='audio');note(markMode==='audio'?'Arraste os marcadores vermelhos; clique na linha ou no nome INÍCIO/FIM.':markMode==='segue'?'Clique no gráfico para posicionar a transição roxa; salve SEGUE separadamente.':'Arraste o refrão amarelo ou pegue diretamente as linhas vermelhas para movê-las.');redraw()}
 function syncAudioMarkers(t){$('chorusAudioIn').value=Number(t?.edit?.in)||0;$('chorusAudioOut').value=Number(t?.edit?.out)||0;$('chorusSegueAt').value=Number(t?.edit?.segue)||0;$('chorusAudioMarkStatus').textContent=t?.edit?.in||t?.edit?.out?'Marcações salvas. Arraste as linhas vermelhas para reajustar; depois clique em Salvar início e fim.':'Pegue e arraste as linhas ou os nomes vermelhos INÍCIO/FIM. Não precisa trocar de modo.';redraw()}
 function markerDraft(){const t=song(),total=totalSeconds();if(!t)throw Error('Selecione uma música.');const rawStart=$('chorusAudioIn').value.trim(),rawEnd=$('chorusAudioOut').value.trim(),start=rawStart===''?0:wholeSecond(rawStart,Math.max(0,total-.05)),end=rawEnd===''?0:wholeSecond(rawEnd,total);if(!Number.isFinite(start)||!Number.isFinite(end)||start<0||end<0||(total>0&&(start>=total||end>total+.001))||(end>0&&end-start<.05)||(end===0&&total>0&&total-start<.05))throw Error('Confira início e fim: os pontos vermelhos devem estar dentro do áudio e deixar pelo menos 0,05 segundo.');const edit={...(t.edit||{}),gain:t.edit?.gain??1,in:start,out:end};if(edit.segue>0&&(edit.segue<=start||(end>0&&edit.segue>=end)))throw Error('A marca SEGUE está fora do trecho. Corrija a marcação no editor de áudio antes de salvar.');return {t,edit}}
 async function saveAudioMarkers(reset=false){if(reset){setAudioBounds(0,totalSeconds());$('chorusAudioOut').value='0'}const {t,edit}=markerDraft();await change('track',{id:t.id,title:t.title,artist:t.artist,kind:t.kind,duration:t.duration,code:t.code,edit});syncAudioMarkers(song());$('chorusAudioMarkStatus').textContent=reset?'Início e fim originais restaurados e salvos.':'Marcações vermelhas salvas para a reprodução na grade.';note('Os ajustes da reprodução foram salvos sem alterar o refrão nem o arquivo original.')}
 async function saveSegue(){const t=song();if(!t)throw Error('Escolha uma música para editar SEGUE.');const segue=wholeSecond($('chorusSegueAt').value||0,totalSeconds());$('chorusSegueAt').value=String(segue);const start=Number(t.edit?.in)||0,end=Number(t.edit?.out)||totalSeconds();if(!Number.isFinite(segue)||segue<0||(segue>0&&(segue<=start||segue>=end)))throw Error('SEGUE precisa estar entre o início e o fim salvos do áudio.');const edit={...(t.edit||{}),gain:t.edit?.gain??1,segue};await change('track',{id:t.id,title:t.title,artist:t.artist,kind:t.kind,duration:t.duration,code:t.code,edit});$('chorusSegueStatus').textContent=segue>0?'Transição independente salva em '+fmt(segue)+'.':'SEGUE automático restaurado.';redraw()}
 async function decode(t){
  if(!t)throw Error('Escolha uma música cadastrada.');
  if(cache?.id===t.id)return cache;
  const own=++token;cache=null;note('Lendo e desenhando a forma de onda…');
  const res=await fetch('/api/media/'+encodeURIComponent(t.id));
  if(!res.ok)throw Error('Não foi possível carregar o áudio para a forma de onda.');
  const bytes=await res.arrayBuffer();
  if(bytes.byteLength>100*1024*1024)throw Error('Arquivo acima de 100 MB. Use as marcações manuais.');
  const context=new (window.AudioContext||window.webkitAudioContext)();let buffer;
  try{buffer=await context.decodeAudioData(bytes)}finally{await context.close()}
  if(own!==token)throw Error('A seleção de música mudou durante a leitura.');
  const count=1800,peaks=new Float32Array(count),samples=buffer.getChannelData(0);
  for(let x=0;x<count;x++){
   const begin=Math.floor(x*samples.length/count),end=Math.min(samples.length,Math.floor((x+1)*samples.length/count));
   const step=Math.max(1,Math.floor((end-begin)/80));let peak=0;
   for(let i=begin;i<end;i+=step)peak=Math.max(peak,Math.abs(samples[i]));
   peaks[x]=peak;
  }
  cache={id:t.id,buffer,peaks};seek.max=buffer.duration.toFixed(2);note('Pegue as linhas VERMELHAS para arrastar início/fim; arraste no restante para marcar o refrão.');redraw();return cache;
 }
 function release(){token++;cache=null;zoom=1;viewStart=0;$('chorusZoomValue').textContent='100%'}
 async function loadSelected(){const t=song();release();redraw();if(!t){note('Escolha uma música para exibir a forma de onda.');return}try{await decode(t)}catch(error){note(error.message)}}
 function selection(){const endMax=cache?.buffer.duration||Number(song()?.duration)||0;let start=clamp(Number($('chorusStart').value)||0,0,Math.max(0,endMax-3)),length=clamp(Number($('chorusLength').value)||20,3,90);if(endMax)length=Math.min(length,Math.max(3,endMax-start));return {start,end:start+length,length}}
 function setSelection(start,end){if(!cache)return;const total=cache.buffer.duration;
  start=clamp(start,0,Math.max(0,total-3));end=clamp(end,start+3,Math.min(total,start+90));
  $('chorusStart').value=start.toFixed(2);$('chorusLength').value=(end-start).toFixed(2);redraw();
 }
 function redraw(){
  const rect=canvas.getBoundingClientRect();if(!rect.width||!rect.height)return;
  const pixelRatio=Math.min(2,window.devicePixelRatio||1),w=Math.max(1,Math.round(rect.width*pixelRatio)),h=Math.max(1,Math.round(rect.height*pixelRatio));
  if(canvas.width!==w||canvas.height!==h){canvas.width=w;canvas.height=h}
  const ctx=canvas.getContext('2d');if(!ctx)return;
  ctx.fillStyle='#081b26';ctx.fillRect(0,0,w,h);
  if(!cache){ctx.fillStyle='#a7bfcc';ctx.font=`${13*pixelRatio}px sans-serif`;ctx.fillText('Selecione uma música para carregar a forma de onda',15*pixelRatio,h/2);return}
  const peaks=cache.peaks,total=cache.buffer.duration,select=selection(),trim=audioBounds(),view=visibleRange();
  const x1=viewX(select.start,w),x2=viewX(select.end,w);
  if(song()?.kind==='music'){ctx.fillStyle='#1c544c';ctx.fillRect(x1,0,x2-x1,h)}
  const inX=viewX(trim.start,w),outX=viewX(trim.end,w);
  ctx.fillStyle='rgba(108, 20, 31, .5)';ctx.fillRect(0,0,inX,h);ctx.fillRect(outX,0,w-outX,h);
  ctx.strokeStyle='#345463';ctx.lineWidth=pixelRatio;ctx.beginPath();ctx.moveTo(0,h/2);ctx.lineTo(w,h/2);ctx.stroke();
  const step=view.duration>160?30:view.duration>70?10:view.duration>25?5:view.duration>7?1:.5;
  for(let sec=Math.ceil(view.start/step)*step;sec<=Math.min(total,view.start+view.duration);sec+=step){const x=viewX(sec,w);ctx.fillStyle='#89a9b5';ctx.font=`${10*pixelRatio}px sans-serif`;ctx.fillText(fmt(sec),x+3*pixelRatio,12*pixelRatio);ctx.fillStyle='#253e4c';ctx.fillRect(x,0,1*pixelRatio,h)}
  const count=Math.min(peaks.length,Math.round(w/1.7));ctx.strokeStyle='#61d8b8';ctx.lineWidth=Math.max(1,pixelRatio*.8);ctx.beginPath();
  for(let i=0;i<count;i++){const p=peaks[clamp(Math.floor((view.start+(i/count)*view.duration)/total*peaks.length),0,peaks.length-1)],x=i/count*w;const half=(p*.83+.035)*h*.47;ctx.moveTo(x,h/2-half);ctx.lineTo(x,h/2+half)}ctx.stroke();
  if(song()?.kind==='music'){ctx.strokeStyle='#ffd26d';ctx.lineWidth=3*pixelRatio;ctx.beginPath();ctx.moveTo(x1,0);ctx.lineTo(x1,h);ctx.moveTo(x2,0);ctx.lineTo(x2,h);ctx.stroke()}
  const segue=Number($('chorusSegueAt').value)||0;if(segue>0){const sx=viewX(segue,w);if(sx>=0&&sx<=w){ctx.strokeStyle='#bd8fff';ctx.lineWidth=3*pixelRatio;ctx.beginPath();ctx.moveTo(sx,0);ctx.lineTo(sx,h);ctx.stroke();ctx.fillStyle='#6e3a9e';ctx.fillRect(clamp(sx-30*pixelRatio,0,w-65*pixelRatio),h-23*pixelRatio,65*pixelRatio,19*pixelRatio);ctx.fillStyle='#fff';ctx.font=`bold ${10*pixelRatio}px sans-serif`;ctx.fillText('SEGUE '+fmt(segue),clamp(sx-26*pixelRatio,0,w-63*pixelRatio),h-9*pixelRatio)}}
  // Red boundary handles are independent of the yellow chorus selection.
  ctx.strokeStyle='#ff4f5f';ctx.lineWidth=3.5*pixelRatio;ctx.beginPath();const redStart=clamp(inX,2*pixelRatio,w-2*pixelRatio),redEnd=clamp(outX,2*pixelRatio,w-2*pixelRatio);ctx.moveTo(redStart,0);ctx.lineTo(redStart,h);ctx.moveTo(redEnd,0);ctx.lineTo(redEnd,h);ctx.stroke();
  // Wide red grips signal that the boundary can be picked up with the mouse.
  for(const x of [redStart,redEnd]){
   ctx.fillStyle='#ff5968';ctx.fillRect(x-9*pixelRatio,0,18*pixelRatio,17*pixelRatio);
   ctx.fillStyle='#fff7f8';ctx.font=`bold ${13*pixelRatio}px sans-serif`;ctx.fillText('↔',x-7*pixelRatio,13*pixelRatio);
  }
  const small=9*pixelRatio;ctx.font=`bold ${small}px sans-serif`;ctx.textBaseline='top';
  const firstLabel='INÍCIO '+fmt(trim.start),lastLabel='FIM '+fmt(trim.end),firstWidth=ctx.measureText(firstLabel).width,lastWidth=ctx.measureText(lastLabel).width;
  function redLabel(text,x,width){ctx.fillStyle='#682633';ctx.fillRect(x-3*pixelRatio,17*pixelRatio,width+6*pixelRatio,16*pixelRatio);ctx.fillStyle='#ffe7e9';ctx.fillText(text,x,19*pixelRatio)}
  redLabel(firstLabel,clamp(redStart+4*pixelRatio,3*pixelRatio,w-firstWidth-5*pixelRatio),firstWidth);
  redLabel(lastLabel,clamp(redEnd-lastWidth-5*pixelRatio,3*pixelRatio,w-lastWidth-5*pixelRatio),lastWidth);
  ctx.textBaseline='alphabetic';
  const active=song()?.id===engine.previewTrack?.id,position=active?engine.preview.currentTime:0;
  if(active&&Number.isFinite(position)){ctx.strokeStyle='#ff6d91';ctx.lineWidth=2*pixelRatio;ctx.beginPath();const x=viewX(position,w);ctx.moveTo(x,0);ctx.lineTo(x,h);ctx.stroke()}
  $('chorusWaveIn').textContent=fmt(select.start);$('chorusWaveOut').textContent=fmt(select.end);
  $('chorusWavePosition').textContent=fmt(position)+' / '+fmt(total);if(active&&Number.isFinite(position)&&!seek.matches(':active'))seek.value=clamp(position,0,total).toFixed(2);
 }
 function pointTime(e){const r=canvas.getBoundingClientRect(),view=visibleRange();return clamp(view.start+view.duration*clamp((e.clientX-r.left)/r.width,0,1),0,view.total)}
 function redMarkerHit(e){
  if(!cache)return null;
  const rect=canvas.getBoundingClientRect(),{start,end,total}=audioBounds();if(!rect.width||!total)return null;
  const x=e.clientX-rect.left,y=e.clientY-rect.top,begin=viewX(start,rect.width),finish=viewX(end,rect.width);
  const distIn=Math.abs(x-begin),distOut=Math.abs(x-finish),radius=16;
  if(Math.min(distIn,distOut)<=radius)return distIn<=distOut?'audio-in':'audio-out';
  // The red INÍCIO/FIM captions at the top work as grab handles too.
  if(y>=0&&y<=38&&x>=begin-7&&x<=begin+92)return 'audio-in';
  if(y>=0&&y<=38&&x>=finish-92&&x<=finish+7)return 'audio-out';
  return null;
 }
 canvas.addEventListener('pointerdown',e=>{
  if(!cache||e.button!==0)return;
  const pos=pointTime(e),bounds=audioBounds(),handle=redMarkerHit(e);
  if(!handle&&markMode==='segue'){pending={mode:'segue'};canvas.setPointerCapture(e.pointerId);$('chorusSegueAt').value=clamp(pos,bounds.start+.05,bounds.end-.05).toFixed(2);$('chorusSegueAt').dispatchEvent(new Event('input',{bubbles:true}));return}
  if(handle||markMode==='audio'){
   const edge=handle||(Math.abs(pos-bounds.start)<=Math.abs(pos-bounds.end)?'audio-in':'audio-out');
   pending={mode:edge,offset:handle?(edge==='audio-in'?bounds.start:bounds.end)-pos:0};canvas.setPointerCapture(e.pointerId);
   // Clicking a red line only grabs it. Its position changes when dragging;
   // clicking elsewhere in explicit red mode moves the nearer marker.
   if(!handle){if(edge==='audio-in')setAudioBounds(Math.min(pos,bounds.end-.05),bounds.end);else setAudioBounds(bounds.start,Math.max(pos,bounds.start+.05))}
   return;
  }
  const sel=selection(),tolerance=Math.max(1.5,cache.buffer.duration*.014);
  const mode=Math.abs(pos-sel.start)<tolerance?'start':Math.abs(pos-sel.end)<tolerance?'end':'range';
  pending={mode,origin:pos,start:sel.start,end:sel.end};canvas.setPointerCapture(e.pointerId);
  if(mode==='range')setSelection(Math.min(pos,cache.buffer.duration-3),Math.min(pos+3,cache.buffer.duration));
 });
 canvas.addEventListener('pointermove',e=>{
  if(!cache)return;
  if(!pending){const hit=redMarkerHit(e);canvas.style.cursor=hit||markMode==='audio'?'ew-resize':'crosshair';canvas.title=hit==='audio-in'?'ARRASTE a linha vermelha de INÍCIO':hit==='audio-out'?'ARRASTE a linha vermelha de FIM':'Arraste para selecionar o refrão';return}
  const t=pointTime(e),sel=selection();
  if(pending.mode==='segue'){const b=audioBounds();$('chorusSegueAt').value=clamp(t,b.start+.05,b.end-.05).toFixed(2);$('chorusSegueAt').dispatchEvent(new Event('input',{bubbles:true}));return}
  if(pending.mode==='audio-in'){const bounds=audioBounds();setAudioBounds(Math.min(t+pending.offset,bounds.end-.05),bounds.end)}
  else if(pending.mode==='audio-out'){const bounds=audioBounds();setAudioBounds(bounds.start,Math.max(t+pending.offset,bounds.start+.05))}
  else if(pending.mode==='start')setSelection(Math.min(t,pending.end-3),pending.end);
  else if(pending.mode==='end')setSelection(pending.start,Math.max(t,pending.start+3));
  else setSelection(Math.min(pending.origin,t),Math.max(pending.origin,t,Math.min(cache.buffer.duration,pending.origin+3)));
 });
 function finishPointer(){if(pending?.mode?.startsWith('audio-'))note('Marcador vermelho ajustado. Clique em Salvar início e fim para aplicar na grade.');pending=null}
 canvas.addEventListener('pointerup',finishPointer);canvas.addEventListener('pointercancel',finishPointer);
 // The production editor previews centiseconds while dragging, but stores
 // reliable whole-second markers. Normalize before browser step validation.
 function snapRefrain(){
   const total=totalSeconds(),max=Math.max(0,Math.floor(total));
   const start=wholeSecond($('chorusStart').value||0,Math.max(0,max-1));
   const length=Math.max(1,wholeSecond($('chorusLength').value||1,Math.max(1,max-start)));
   $('chorusStart').value=String(start);
   $('chorusLength').value=String(length);
 }
 for(const id of ['chorusStart','chorusLength','chorusAudioIn','chorusAudioOut','chorusSegueAt']) $(id).step='any';
 form.addEventListener('submit',snapRefrain,true);
 form.querySelector('button[type="submit"]')?.addEventListener('click',snapRefrain,true);
 $('chorusZoomIn').addEventListener('click',()=>setZoom(zoom*1.7));
 $('chorusZoomOut').addEventListener('click',()=>setZoom(zoom/1.7));
 $('chorusZoomFit').addEventListener('click',()=>{zoom=1;viewStart=0;$('chorusZoomValue').textContent='100%';redraw()});
 canvas.addEventListener('wheel',e=>{
  if(!e.ctrlKey&&!e.shiftKey)return;
  e.preventDefault();const r=canvas.getBoundingClientRect();
  if(e.shiftKey&&!e.ctrlKey){const v=visibleRange();viewStart=clamp(viewStart+(e.deltaY>0?1:-1)*v.duration*.12,0,v.total-v.duration);redraw()}
  else setZoom(zoom*(e.deltaY<0?1.35:1/1.35),clamp((e.clientX-r.left)/r.width,0,1));
 },{passive:false});
 for(const id of ['chorusStart','chorusLength','chorusAudioIn','chorusAudioOut','chorusSegueAt'])$(id).addEventListener('input',redraw);
 $('chorusModeRefrain').addEventListener('click',()=>setMode('refrain'));
 $('chorusModeAudio').addEventListener('click',()=>setMode('audio'));
 $('chorusModeSegue').addEventListener('click',()=>setMode('segue'));
 $('chorusSaveSegue').addEventListener('click',async()=>{try{await saveSegue()}catch(e){$('chorusSegueStatus').textContent=e.message;note(e.message)}});
 $('chorusSaveAudioMarks').addEventListener('click',async()=>{try{await saveAudioMarkers(false)}catch(e){$('chorusAudioMarkStatus').textContent=e.message;note(e.message)}});
 $('chorusResetAudioMarks').addEventListener('click',async()=>{try{await saveAudioMarkers(true)}catch(e){$('chorusAudioMarkStatus').textContent=e.message;note(e.message)}});
 $('chorusListenTrim').addEventListener('click',async()=>{try{const {t,edit}=markerDraft();await engine.playPreview(t.id,{edit});note('Ouvindo o trecho entre os marcadores vermelhos na PRÉ-ESCUTA.')}catch(e){note(e.message)}});
 seek.addEventListener('input',async()=>{
  const t=song();if(!t)return;
  if(engine.previewTrack?.id!==t.id){try{await engine.playPreview(t.id,{edit:{gain:1,in:0,out:0}})}catch(e){note(e.message);return}}
  engine.preview.currentTime=clamp(Number(seek.value),0,cache?.buffer.duration||Infinity);redraw();
 });
 $('chorusMarkEnd').addEventListener('click',()=>{
  if(!cache||engine.previewTrack?.id!==song()?.id){note('Ouça a música antes de marcar o fim.');return}
  setSelection(Number($('chorusStart').value),engine.preview.currentTime);note('Fim marcado na posição da pré-escuta.');
 });
 function exportWav(){if(!cache||cache.id!==song()?.id)throw Error('Carregue uma música antes de exportar.');
  const {buffer}=cache,{start,end}=selection(),rate=buffer.sampleRate,channels=Math.min(buffer.numberOfChannels,2);
  const first=Math.floor(start*rate),last=Math.min(buffer.length,Math.floor(end*rate)),frames=last-first;
  if(frames<rate)throw Error('Trecho curto demais.');
  const bytes=new ArrayBuffer(44+frames*channels*2),view=new DataView(bytes);let p=0;
  function str(s){for(let i=0;i<s.length;i++)view.setUint8(p++,s.charCodeAt(i))}
  function u32(n){view.setUint32(p,n,true);p+=4}
  function u16(n){view.setUint16(p,n,true);p+=2}
  str('RIFF');u32(bytes.byteLength-8);str('WAVEfmt ');u32(16);u16(1);u16(channels);u32(rate);u32(rate*channels*2);u16(channels*2);u16(16);str('data');u32(frames*channels*2);
  const data=Array.from({length:channels},(_,i)=>buffer.getChannelData(i));
  for(let i=first;i<last;i++)for(let c=0;c<channels;c++){const val=clamp(data[c][i],-1,1);view.setInt16(p,val<0?Math.round(val*32768):Math.round(val*32767),true);p+=2}
  const name=String(song().title||'musica').normalize('NFD').replace(/[\u0300-\u036f]/g,'').replace(/[^a-zA-Z0-9_-]+/g,'_').slice(0,70);
  const url=URL.createObjectURL(new Blob([bytes],{type:'audio/wav'}));const a=document.createElement('a');a.href=url;a.download=name+'_refrao.wav';document.body.append(a);a.click();a.remove();setTimeout(()=>URL.revokeObjectURL(url),2000);note('Trecho WAV exportado. O arquivo musical original continua intacto.');
 }
 $('chorusExport').addEventListener('click',()=>{try{exportWav()}catch(e){note(e.message)}});
 // A fingerprint based on coarse spectral shape is more robust than amplitude
 // alone: look for repeated *sequences* of colors/timbres and sustained energy.
 function fingerprints(buffer){
  const samples=buffer.getChannelData(0),rate=buffer.sampleRate,step=Math.max(1,Math.round(rate/3200)),hop=Math.round(rate*.5),bins=[85,125,190,280,420,630,950,1400];
  const max=Math.min(samples.length,rate*12*60),frames=[];let maxEnergy=0;
  for(let off=0;off<max;off+=hop){
   const len=Math.min(1024,Math.floor((max-off)/step));if(len<48)break;
   const vals=new Float32Array(len);let power=0;
   for(let i=0;i<len;i++){const v=samples[off+i*step]||0;vals[i]=v;power+=v*v}
   const rms=Math.sqrt(power/len);maxEnergy=Math.max(maxEnergy,rms);
   const freqRate=rate/step,features=new Float32Array(bins.length);
   for(let f=0;f<bins.length;f++){
    const omega=2*Math.PI*bins[f]/freqRate,coef=2*Math.cos(omega);let v0=0,v1=0,v2=0;
    for(let i=0;i<len;i++){v0=vals[i]+coef*v1-v2;v2=v1;v1=v0}
    features[f]=Math.sqrt(Math.max(0,v1*v1+v2*v2-coef*v1*v2))/len;
   }
   let norm=0;for(const v of features)norm+=v*v;norm=Math.sqrt(norm)+1e-9;
   for(let f=0;f<features.length;f++)features[f]/=norm;
   frames.push({rms,features});
  }
  return {frames,maxEnergy};
 }
 function analyze(buffer,requested){
  const half=2,range=Math.max(3,Math.min(90,requested||20,buffer.duration-1));
  // Compare a coherent musical phrase instead of requiring the whole selected
  // clip to repeat exactly. Bridges and short drops often differ between the
  // first and second chorus, although their melodic phrase is the same.
  const width=Math.max(6,Math.floor(Math.min(range,14)*half));
  const {frames,maxEnergy}=fingerprints(buffer),limit=frames.length-width;
  if(limit<2)throw Error('Música curta demais para análise automática.');
  const bands=frames[0].features.length,mean=new Float32Array(bands);
  for(const f of frames)for(let m=0;m<bands;m++)mean[m]+=f.features[m]/frames.length;
  // The raw spectral vectors of unrelated pop sections are often almost
  // identical. Compare their changes relative to this SONG's own timbre.
  function frameSimilarity(a,b){
   let raw=0,dot=0,na=0,nb=0;
   for(let m=0;m<bands;m++){
    raw+=a.features[m]*b.features[m];
    const va=a.features[m]-mean[m],vb=b.features[m]-mean[m];
    dot+=va*vb;na+=va*va;nb+=vb*vb;
   }
   const changed=na*nb>1e-8?Math.max(-1,Math.min(1,dot/Math.sqrt(na*nb))):0;
   const dynamics=1-Math.min(1,Math.abs(a.rms-b.rms)/(Math.max(a.rms,b.rms)+1e-4));
   return raw*.20+((changed+1)/2)*.65+dynamics*.15;
  }
  const firstAllowed=Math.min(Math.max(8,buffer.duration*.1),Math.max(0,buffer.duration-range));
  const lastAllowed=Math.max(firstAllowed,Math.min(buffer.duration-range,buffer.duration*.87-range));
  let best=0,score=-Infinity,bestRepeat=0,bestEnergy=0;
  for(let i=0;i<=limit;i+=2){
   const secs=i/half;if(secs<firstAllowed||secs>lastAllowed)continue;
   let energy=0;for(let k=0;k<width;k++)energy+=frames[i+k].rms;energy=energy/width/(maxEnergy+.000001);
   let repetition=0;
   for(let j=0;j<=limit;j+=4){if(Math.abs(j-i)<Math.max(width*1.7,48))continue;
    let similarity=0;
    for(let k=0;k<width;k+=2)similarity+=frameSimilarity(frames[i+k],frames[j+k]);
    repetition=Math.max(repetition,similarity/Math.ceil(width/2));
   }
   let leadEnergy=0,leadFrames=0;
   for(let k=Math.max(0,i-16);k<i;k++){leadEnergy+=frames[k].rms;leadFrames++}
   const lift=leadFrames?Math.max(-1,Math.min(1,(energy*maxEnergy-leadEnergy/leadFrames)/(maxEnergy+.000001))):0;
   // A chorus is usually both recognizably repeated and a sustained section;
   // its entry often lifts relative to the preceding verse/bridge.
   const value=repetition*.66+Math.min(1,energy)*.26+Math.max(0,lift)*.08-
    // Slight preference for the FIRST repeated refrain, before the outro.
    (secs/buffer.duration)*.015;
   if(value>score){score=value;best=secs;bestRepeat=repetition;bestEnergy=energy}
  }
  if(!Number.isFinite(score))throw Error('Não foi possível localizar um trecho musical repetido. Marque o refrão na forma de onda.');
  const confidence=Math.max(0,Math.min(1,(bestRepeat-.40)*1.6))*Math.max(0,Math.min(1,bestEnergy*2));
  return {start:Math.max(0,Math.min(best,buffer.duration-range)),length:range,confidence:Number(confidence.toFixed(2))};
 }
 async function suggest(t,seconds){await sleep();const item=await decode(t);await sleep();return analyze(item.buffer,seconds)}
 // Move the native dialog by its title bar; no interaction with the waveform is lost.
 const header=dialog.querySelector('.chorus-drag-title');let moving=null;
 header.addEventListener('pointerdown',e=>{
  if(e.button!==0||e.target.closest('button'))return;
  const bounds=dialog.getBoundingClientRect();dialog.style.margin='0';dialog.style.left=bounds.left+'px';dialog.style.top=bounds.top+'px';dialog.style.right='auto';dialog.style.bottom='auto';
  moving={x:e.clientX,y:e.clientY,left:bounds.left,top:bounds.top};header.setPointerCapture(e.pointerId);e.preventDefault();
 });
 header.addEventListener('pointermove',e=>{if(!moving)return;const left=clamp(moving.left+e.clientX-moving.x,0,Math.max(0,innerWidth-dialog.offsetWidth));const top=clamp(moving.top+e.clientY-moving.y,0,Math.max(0,innerHeight-65));dialog.style.left=left+'px';dialog.style.top=top+'px'});
 header.addEventListener('pointerup',()=>moving=null);header.addEventListener('pointercancel',()=>moving=null);
 $('chorusTrack').addEventListener('change',loadSelected);
 document.addEventListener('click',e=>{if(e.target.closest('#openChorusEditor'))setTimeout(loadSelected,0)});
 dialog.addEventListener('close',()=>{release();pending=null});
 window.addEventListener('resize',redraw);
 if(window.ResizeObserver)new ResizeObserver(redraw).observe(canvas);
 function frame(timestamp){if(dialog.open&&timestamp-lastDraw>100){lastDraw=timestamp;redraw()}requestAnimationFrame(frame)}requestAnimationFrame(frame);
 window.ChorusWaveform={suggest,redraw,release,loadSelected};
 Object.assign(window.ChorusWaveform,{syncAudioMarkers,setMode});
})();
