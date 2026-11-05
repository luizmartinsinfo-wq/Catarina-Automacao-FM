'use strict';
// R4P28: silently prepare the current bank's WASAPI cart files in the
// background. Never start an audio device or change the AR/cue transports.
(() => {
 if(typeof cartTrackId!=='function'||typeof api!=='function')return;
 const ready=new Map();
 const failures=new Map();
 let preparing=false;
 const RETRY_MS=30000;

 function candidate(index){
  const id=cartTrackId(index),audio=id&&track(id);
  if(!audio?.path||String(id).startsWith('@')||['missing','reading','pause'].includes(audio.kind))return null;
  const cfg=state?.settings||{},route=cartOption(index).outputDevice||'';
  if(route==='@windows'||route&&route!=='@aux')return null;
  if(route==='@aux'){
   if(cfg.auxEngine!=='wasapi'||!cfg.wasapiAuxDevice)return null;
   return {index,id,path:audio.path,endpoint:'native-aux'};
  }
  if((cfg.buttonsEngine||'wasapi')!=='wasapi'||!cfg.wasapiButtonsDevice)return null;
  return {index,id,path:audio.path,endpoint:'native-cart'};
 }

 async function prepareOne(){
  if(preparing||!state||typeof leaseReady==='undefined'||!leaseReady)return;
  const bank=typeof activeCartBank==='number'?activeCartBank:0;
  // Prepare only the currently visible bank; there is no reason to evict
  // its music by filling the limited cache with the other bank's files.
  for(let index=bank*12;index<bank*12+12;index++){
   const cart=candidate(index);
   if(!cart)continue;
   const key=cart.endpoint+'|'+cart.id+'|'+cart.path;
   if(ready.has(key)||(failures.get(key)||0)>Date.now()-RETRY_MS)continue;
   preparing=true;
   try{
    // Native warmup only decodes into a dedicated cart cache. It does not
    // enumerate/select a sound device and is independent of the on-air bus.
    await api(cart.endpoint+'?slot='+cart.index,{action:'warmup',trackId:cart.id});
    ready.set(key,Date.now());
    failures.delete(key);
   }catch(error){
    failures.set(key,Date.now());
    console.warn('Preparo de botão indisponível; PLAY seguirá normalmente:',error.message);
   }finally{preparing=false}
   return; // One decode per cycle, never a burst of 12 simultaneous decodes.
  }
 }

 // Make diagnostics observable without changing the production interface.
 window.catarinaCartWarmup={readyCount:()=>ready.size,prepareOne};
 setTimeout(prepareOne,1100);
 setInterval(prepareOne,2300);
})();
