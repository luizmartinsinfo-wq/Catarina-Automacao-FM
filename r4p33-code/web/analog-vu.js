'use strict';
/* Dois VUs com ponteiros de época: leitura RMS independente L/R da saída oficial. */
(()=>{
 const minDB=-36,maxDB=3,pivotX=80,pivotY=91;
 const angle=db=>-56+112*(Math.max(minDB,Math.min(maxDB,db))-minDB)/(maxDB-minDB);
 const point=(degrees,r)=>{const a=degrees*Math.PI/180;return {x:pivotX+Math.sin(a)*r,y:pivotY-Math.cos(a)*r}};
 const fixed=v=>Number(v).toFixed(2);
 const strips=['left','right'].map((name,i)=>{
  const host=document.querySelector(`[data-vu="${name}"]`);if(!host)return null;
  const lines=[];
  const arc=Array.from({length:51},(_,j)=>point(-56+j*112/50,62));
  lines.push(`<path class="vu-arc" d="${arc.map((p,j)=>`${j?'L':'M'}${fixed(p.x)} ${fixed(p.y)}`).join(' ')}"/>`);
  const hotArc=Array.from({length:14},(_,j)=>point(angle(0)+j*(56-angle(0))/13,62));
  lines.push(`<path class="vu-arc-hot" d="${hotArc.map((p,j)=>`${j?'L':'M'}${fixed(p.x)} ${fixed(p.y)}`).join(' ')}"/>`);
  for(const db of [-36,-30,-25,-20,-15,-10,-7,-5,-3,0,3]){
   const a=angle(db),a0=point(a,db%10===0||db===-36||db===3?58:60),a1=point(a,69);
   lines.push(`<line class="vu-tick ${db>=0?'hot':''}" x1="${fixed(a0.x)}" y1="${fixed(a0.y)}" x2="${fixed(a1.x)}" y2="${fixed(a1.y)}"/>`);
   if([-30,-20,-10,-5,0,3].includes(db)){
    const label=point(a,81);lines.push(`<text class="vu-label ${db>=0?'hot':''}" x="${fixed(label.x)}" y="${fixed(label.y)}">${db>0?'+'+db:db}</text>`);
   }
  }
  host.querySelector('.vu-scale').innerHTML=lines.join('');
  return {host,needle:host.querySelector('.vu-needle'),label:document.getElementById(i?'vuRightDB':'vuLeftDB'),level:minDB,index:i};
 });
 function update(engine){
  for(const s of strips){if(!s)continue;
   const analyser=engine?.ctx?.state==='running'&&!engine?.nativeOfficial?engine.stereoMeters?.[s.index]:null;
   let db=-100;
   const native=engine?.nativeOfficial?(window.catarinaOnAirNativeLevels?.(engine)||window.catarinaNativeOfficialLevels):null;
   if(native&&performance.now()-native.at<1100){const rms=s.index?native.right:native.left;if(rms>0.00001)db=20*Math.log10(rms)}
   if(analyser){analyser.node.getFloatTimeDomainData(analyser.data);let square=0;for(const sample of analyser.data)square+=sample*sample;const rms=Math.sqrt(square/analyser.data.length);if(rms>0.00001)db=20*Math.log10(rms)}
   const target=Math.max(minDB,Math.min(maxDB,db));
   // Ataque quase imediato e queda curta: evita o ponteiro "atrasado"
   // em relacao ao fader ou a musica que ja terminou.
   const response=target>s.level?.88:.58;
   s.level+=(target-s.level)*response;
   s.needle.style.transform=`rotate(${angle(s.level).toFixed(2)}deg)`;
   s.host.classList.toggle('has-signal',db>-48);
   s.host.setAttribute('aria-valuenow',String(Math.max(minDB,Math.round(db))));
   s.label.textContent=db<=-60?'−∞ dB':`${Math.max(-59,Math.min(3,Math.round(db)))} dB`;
  }
 }
 window.catarinaAnalogVU={update};
})();
