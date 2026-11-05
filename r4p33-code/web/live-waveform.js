'use strict';
// Forma de onda verdadeira, calculada localmente a partir do arquivo que toca.
// A análise é assíncrona e não conecta nada ao roteamento de áudio do estúdio.
(() => {
 const panel=document.querySelector('.playout-panel');if(!panel||!window.OfflineAudioContext)return;
 const canvas=document.createElement('canvas');canvas.id='liveWaveCanvas';canvas.className='live-wave-backdrop';
 canvas.setAttribute('aria-hidden','true');panel.append(canvas);
 const ctx=canvas.getContext('2d',{alpha:true});if(!ctx)return;
 const cache=new Map();
 let currentID='',peaks=null,sourceDuration=0,controller=null,generation=0,lastDraw=0,lastWidth=0,lastHeight=0,loadState='idle';
 const clamp=(v,min=0,max=1)=>Math.min(max,Math.max(min,v));

 // Advisory cue for the graphical marker and WebAudio fallback. On WASAPI,
 // the PCM-based dBFS detector in Go is authoritative and returned in status.
 function trailingQuietLead(trackID,sourceEnd=0,sourceStart=0){
  const item=cache.get(trackID);if(!item?.peaks?.length||item.duration<4)return 0;
  const end=sourceEnd>0?Math.min(sourceEnd,item.duration):item.duration,start=Math.max(0,sourceStart||0);
  if(end-start<4)return 0;
  const count=item.peaks.length,endBin=Math.min(count,Math.ceil(end/item.duration*count));
  const firstBin=Math.max(Math.floor(start/item.duration*count),Math.floor(Math.max(0,end-12)/item.duration*count));
  const threshold=Math.pow(10,-34/20);let quietBins=0,audibleBoundary=false;
  for(let i=endBin-1;i>=firstBin;i--){
   if(item.peaks[i]>threshold){audibleBoundary=true;break}
   quietBins++;
  }
  const seconds=quietBins/count*item.duration;
  return audibleBoundary&&seconds>=.45&&seconds<end-start-1?Math.min(12,seconds+.2):0;
 }

 function resize(){
  const rect=canvas.getBoundingClientRect(),width=Math.max(1,Math.floor(rect.width)),height=Math.max(1,Math.floor(rect.height));
  if(width===lastWidth&&height===lastHeight)return false;
  lastWidth=width;lastHeight=height;
  const dpr=Math.min(2,window.devicePixelRatio||1);
  canvas.width=Math.max(1,Math.round(width*dpr));canvas.height=Math.max(1,Math.round(height*dpr));
  ctx.setTransform(dpr,0,0,dpr,0,0);return true;
 }
 function clear(){ctx.clearRect(0,0,lastWidth,lastHeight)}

 // Read-only indicators: the editing values come from the existing music
 // registration. The waveform, seek controls and sound engine are untouched.
 // Audio IN/OUT and SEGUE refer to source seconds; CARIMBO refers to seconds
 // since the beginning of the playable excerpt.
 function markerPlan(active){
  const t=active?.track;
  if(t?.kind!=='music')return [];
  const start=Number(t.edit?.in)||0;
  const end=Number(t.edit?.out)||Number(t.duration)||playbackEnd(active);
  const length=end-start;
  if(!Number.isFinite(length)||length<=0)return [];
  const markers=[],clamped=(seconds)=>clamp((seconds-start)/length);
  if(Number(t.edit?.in)>0)markers.push({type:'in',at:0,label:'IN'});
  if(Number(t.edit?.out)>0)markers.push({type:'out',at:1,label:'FIM'});
  const chorusStart=Number(t.chorus?.start),chorusLength=Number(t.chorus?.length);
  if(Number.isFinite(chorusStart)&&Number.isFinite(chorusLength)&&chorusLength>0&&chorusStart<end&&chorusStart+chorusLength>start){
   markers.push({type:'chorus',from:clamped(chorusStart),to:clamped(chorusStart+chorusLength),label:'REFRÃO'});
  }
  const stampAt=Number(t.stamp?.at),stampSource=t.stamp?.trackId&&typeof track==='function'?track(t.stamp.trackId):null;
  if(t.stamp?.trackId&&Number.isFinite(stampAt)&&stampAt>=0&&stampAt<length){
   const stampDuration=stampSource?trackDuration(stampSource):0;
   markers.push({type:'stamp',at:clamp(stampAt/length),to:clamp((stampAt+Math.max(0,stampDuration))/length),label:'CARIMBO'});
  }
  const savedSegue=Number(t.edit?.segue)||0;
  const upcoming=state?.queue?.[0],next=upcoming&&typeof entryTrack==='function'?entryTrack(upcoming):null;
  const native=window.catarinaNativeSegue;
  const nativeLead=engine.nativeOfficial&&native?.entryId===active.entry?.id?Number(native.leadSec)||0:0;
  const suggestedSegue=savedSegue>0?savedSegue:nativeLead>0?end-nativeLead:trackSegue(t,end,next);
  if(suggestedSegue>start&&suggestedSegue<end){
   const remaining=end-suggestedSegue;
   markers.push({type:'segue',at:clamped(suggestedSegue),label:'SEGUE '+remaining.toFixed(1).replace('.',',')+'s'});
  }
  const fadeIn=Number(t.edit?.fadeIn)||0,fadeOut=Number(t.edit?.fadeOut)||0;
  if(fadeIn>0)markers.push({type:'fadeIn',from:0,to:clamp(fadeIn/length),label:'FADE IN'});
  if(fadeOut>0)markers.push({type:'fadeOut',from:clamp((length-fadeOut)/length),to:1,label:'FADE OUT'});
  return markers;
 }

 function drawMarkers(active,left,w,h){
  const marks=markerPlan(active);if(!marks.length)return;
  const palette={in:'#e3a6a4',out:'#e3a6a4',segue:'#ba9fdf',chorus:'#dbc788',stamp:'#a5d5ce',fadeIn:'#a9c4d2',fadeOut:'#a9c4d2'};
  ctx.save();ctx.font='600 9px "Segoe UI",Arial,sans-serif';ctx.lineWidth=1;
  const chip=(title,x,y,color)=>{
   const width=ctx.measureText(title).width+9,height=14;
   x=clamp(x,left+width/2,left+w-width/2);
   ctx.fillStyle='rgba(21,27,33,.70)';ctx.fillRect(x-width/2,y-10,width,height);
   ctx.strokeStyle=color;ctx.globalAlpha=.44;ctx.strokeRect(x-width/2,y-10,width,height);ctx.globalAlpha=.80;
   ctx.fillStyle=color;ctx.textAlign='center';ctx.fillText(title,x,y);
  };
  for(const m of marks){
   const color=palette[m.type],x=left+w*(m.at??m.from??0);
   if(m.type==='chorus'||m.type==='fadeIn'||m.type==='fadeOut'){
    const x2=left+w*m.to,level=m.type==='chorus'?.81:.88;
    ctx.fillStyle=color;ctx.globalAlpha=m.type==='chorus'?.30:.17;
    ctx.fillRect(x,h*level,Math.max(2,x2-x),3);
    ctx.globalAlpha=.30;ctx.fillRect(x,h*(level-.06),1,h*.08);ctx.fillRect(x2,h*(level-.06),1,h*.08);
    ctx.globalAlpha=1;
    if(m.type==='chorus'&&x2-x>45)chip(m.label,(x+x2)/2,h*.78,color);
    continue;
   }
   if(m.type==='stamp'&&m.to>m.at){
    ctx.fillStyle=color;ctx.globalAlpha=.20;ctx.fillRect(x,h*.85,w*(m.to-m.at),3);ctx.globalAlpha=1;
   }
   ctx.setLineDash([2,5]);ctx.strokeStyle=color;ctx.globalAlpha=m.type==='in'||m.type==='out'?.38:.53;
   ctx.beginPath();ctx.moveTo(x,h*.31);ctx.lineTo(x,h*.73);ctx.stroke();ctx.setLineDash([]);ctx.globalAlpha=1;
   chip(m.label,x,m.type==='segue'||m.type==='stamp'?h*.73:h*.27,color);
  }
  ctx.restore();
 }

 async function decode(trackID,token){
  if(trackID.startsWith('@')){loadState='unavailable';return}
  const saved=cache.get(trackID);
  if(saved){peaks=saved.peaks;sourceDuration=saved.duration;loadState='ready';panel.classList.add('wave-ready');return}
  controller=new AbortController();
  try{
   const response=await fetch('/api/media/'+encodeURIComponent(trackID),{signal:controller.signal});
   if(!response.ok)throw Error('Áudio indisponível');
   const size=Number(response.headers.get('content-length'))||0;
   if(size>36*1024*1024)throw Error('Arquivo grande demais para analisar no player');
   const bytes=await response.arrayBuffer();
   if(bytes.byteLength>36*1024*1024)throw Error('Arquivo grande demais para analisar no player');
   const offline=new OfflineAudioContext(1,1,44100);
   const decoded=await offline.decodeAudioData(bytes);
   if(token!==generation)return;
   const data=decoded.getChannelData(0),columns=1600,values=new Float32Array(columns);
   for(let i=0;i<columns;i++){
    const from=Math.floor(i*data.length/columns),to=Math.max(from+1,Math.floor((i+1)*data.length/columns));
    const step=Math.max(1,Math.floor((to-from)/220));let peak=0;
    for(let pos=from;pos<to;pos+=step)peak=Math.max(peak,Math.abs(data[pos]||0));
    values[i]=peak;
   }
   cache.set(trackID,{peaks:values,duration:decoded.duration});
   if(cache.size>6)cache.delete(cache.keys().next().value);
   peaks=values;sourceDuration=decoded.duration;loadState='ready';
   panel.classList.add('wave-ready');draw(engine.active);
  }catch(error){
   if(token!==generation)return;
   loadState='unavailable';panel.classList.remove('wave-ready');
  }finally{if(token===generation)controller=null}
 }

 function draw(active){
  resize();clear();
  if(!active?.track||!peaks?.length||!lastWidth||!lastHeight)return;
  const left=16,right=lastWidth-16,w=Math.max(2,right-left),h=lastHeight;
  const y=h*.56,maxAmplitude=Math.min(h*.31,100);
  const length=playbackLength(active),smooth=engine.nativeOfficial?engine.nativeDisplayElapsed?.(active):null;
  const progress=length>0?clamp((smooth??playbackElapsed(active))/length):0;
  const sourceStart=engine.nativeOfficial?Number(active.track?.edit?.in)||0:playbackStart(active);
  const sourceEnd=engine.nativeOfficial?(Number(active.track?.edit?.out)||Number(active.track?.duration)||sourceDuration):playbackEnd(active);
  const start=clamp(sourceStart/sourceDuration),end=clamp(sourceEnd/sourceDuration);
  const n=Math.min(peaks.length,Math.max(90,Math.ceil(w/2.3)));

  // A área que já tocou ganha uma luz quente; a forma inteira continua visível.
  const playedX=left+w*progress;
  const gradient=ctx.createLinearGradient(left,0,right,0);
  gradient.addColorStop(0,'rgba(255,135,59,0.09)');gradient.addColorStop(progress,'rgba(255,165,88,0.075)');
  gradient.addColorStop(1,'rgba(242,116,60,0.00)');
  ctx.fillStyle=gradient;ctx.fillRect(left,h*.14,Math.max(0,playedX-left),h*.7);

  ctx.lineCap='round';ctx.lineWidth=Math.max(1,Math.min(2.2,w/n*.75));
  for(let i=0;i<n;i++){
   const fraction=i/(n-1),sourceIndex=Math.min(peaks.length-1,Math.floor((start+(end-start)*fraction)*peaks.length));
   const amplitude=(Math.pow(peaks[sourceIndex],.65)*.88+.035)*maxAmplitude;
   const x=left+w*fraction;
   ctx.strokeStyle=fraction<=progress?'rgba(255,187,118,0.87)':'rgba(226,126,70,0.43)';
   ctx.beginPath();ctx.moveTo(x,y-amplitude);ctx.lineTo(x,y+amplitude);ctx.stroke();
  }
  ctx.strokeStyle='rgba(255,183,117,0.3)';ctx.lineWidth=1;
  ctx.beginPath();ctx.moveTo(left,y);ctx.lineTo(right,y);ctx.stroke();
  ctx.shadowColor='#ff923d';ctx.shadowBlur=14;ctx.strokeStyle='#ffd08e';ctx.lineWidth=2.2;
  ctx.beginPath();ctx.moveTo(playedX,h*.15);ctx.lineTo(playedX,h*.84);ctx.stroke();ctx.shadowBlur=0;
  ctx.fillStyle='#ffcb91';ctx.beginPath();ctx.arc(playedX,y,3,0,Math.PI*2);ctx.fill();
  drawMarkers(active,left,w,h);
 }
 function update(active){
  const id=active?.track?.id||'';
  if(id!==currentID){
   currentID=id;generation++;controller?.abort();controller=null;peaks=null;sourceDuration=0;
   panel.classList.remove('wave-ready');loadState=id?'loading':'idle';
   if(id)decode(id,generation);
  }
  const now=performance.now();const resized=canvas.clientWidth!==lastWidth||canvas.clientHeight!==lastHeight;
  if(now-lastDraw>=85||resized){lastDraw=now;draw(active)}
 }
 const originalFrame=engine.frame.bind(engine);
 engine.frame=function(){originalFrame();update(this.active)};
 window.catarinaLiveWave={canvas,cache,get state(){return loadState},get peaks(){return peaks},update,draw,markerPlan,trailingQuietLead};
})();
