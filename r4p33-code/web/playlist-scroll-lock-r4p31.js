/* R4P31: uma unica restauracao FINAL da rolagem da playlist.
 * O TXT pode ser reescrito e os blocos reconstruídos sem puxar o operador
 * de volta ao inicio da fila ou a outro horario futuro. */
(() => {
 'use strict';
 const list=document.getElementById('queue');
 if(!list||typeof window.renderProgramQueue!=='function')return;

 let operatorBrowsing=false;
 let gestureEpoch=0;
 let renderEpoch=0;
 const previousRender=window.renderProgramQueue;
 const previousCenter=window.scrollToProgram;

 function activelyBrowsing(){
  return operatorBrowsing||
   (typeof browsePlayed!=='undefined'&&browsePlayed)||
   (typeof queueCalendarInspecting!=='undefined'&&queueCalendarInspecting)||
   (typeof queueCenterDelay==='function'&&queueCenterDelay()<0);
 }
 function markManual(){
  operatorBrowsing=true;
  gestureEpoch++;
  if(typeof browsePlayed!=='undefined')browsePlayed=true;
  if(typeof queueLastUserBrowse!=='undefined')queueLastUserBrowse=Date.now();
  if(typeof queueScrollFrame!=='undefined'&&queueScrollFrame){
   cancelAnimationFrame(queueScrollFrame);queueScrollFrame=0;
  }
 }
 ['wheel','touchstart','pointerdown'].forEach(type=>{
  list.addEventListener(type,markManual,{passive:true,capture:true});
 });

 // Use o bloco futuro como ancorável, mesmo que a primeira faixa da tela
 // tenha mudado de ordem dentro do TXT. O horario do bloco e seu source sao
 // estaveis; o indice numerico da linha nao é.
 function anchorElementFrom(hit){
  if(!hit||!list.contains(hit))return null;
  return hit.closest?.('.planned-block[data-plan-key],.queue-lateral-group[data-queue-lateral-group],.current-program-item[data-playing-entry],.queue-item[data-entry],.played-item[data-played-key]')||null;
 }
 function anchorID(element){
  if(element?.dataset?.planKey)return {kind:'plan',id:element.dataset.planKey};
  if(element?.dataset?.queueLateralGroup)return {kind:'group',id:element.dataset.queueLateralGroup};
  if(element?.dataset?.playingEntry)return {kind:'playing',id:element.dataset.playingEntry};
  if(element?.dataset?.entry)return {kind:'entry',id:element.dataset.entry};
  if(element?.dataset?.playedKey)return {kind:'played',id:element.dataset.playedKey};
  return null;
 }
 function capture(){
  if(!activelyBrowsing()||!list.clientHeight)return null;
  const rect=list.getBoundingClientRect();
  const yPositions=[rect.top+Math.min(30,rect.height*.12),rect.top+rect.height*.4,rect.top+rect.height*.72];
  const x=rect.left+Math.min(rect.width*.55,Math.max(20,rect.width-24));
  let element=null;
  for(const y of yPositions){
   element=anchorElementFrom(document.elementFromPoint?.(x,y));
   if(element)break;
  }
  // Fallback para janelas estreitas, cabeçalhos sticky e tooltips ativos.
  if(!element){
   for(const row of list.querySelectorAll('.planned-block[data-plan-key],.queue-lateral-group[data-queue-lateral-group],.queue-item[data-entry]')){
    const rowRect=row.getBoundingClientRect();
    if(rowRect.bottom>rect.top+2&&rowRect.top<rect.bottom-2){element=row;break}
   }
  }
  const identity=anchorID(element);
  return {identity,offset:element?element.getBoundingClientRect().top-rect.top:0,scrollTop:list.scrollTop};
 }
 function findAnchor(identity){
  if(!identity)return null;
  const lookup={plan:['.planned-block[data-plan-key]','planKey'],group:['.queue-lateral-group[data-queue-lateral-group]','queueLateralGroup'],playing:['.current-program-item[data-playing-entry]','playingEntry'],entry:['.queue-item[data-entry]','entry'],played:['.played-item[data-played-key]','playedKey']}[identity.kind];
  if(!lookup)return null;
  for(const element of list.querySelectorAll(lookup[0])){
   if(element.dataset[lookup[1]]===identity.id)return element;
  }
  return null;
 }
 function restore(snapshot){
  if(!snapshot)return;
  const target=findAnchor(snapshot.identity);
  const delta=target?target.getBoundingClientRect().top-list.getBoundingClientRect().top-snapshot.offset:0;
  const desired=target?list.scrollTop+delta:snapshot.scrollTop;
  const clamped=Math.min(Math.max(0,desired),Math.max(0,list.scrollHeight-list.clientHeight));
  if(Math.abs(list.scrollTop-clamped)>1){
   if(typeof programmaticScrollUntil!=='undefined')programmaticScrollUntil=Date.now()+450;
   list.scrollTop=clamped;
  }
 }

 // Desativa a restauracao antiga (intermediaria) antes do primeiro redraw.
 window.catarinaFinalQueueScrollController=true;
 window.renderProgramQueue=function(...args){
  const before=capture(),gesture=gestureEpoch,epoch=++renderEpoch;
  const result=previousRender.apply(this,args);
  if(before&&activelyBrowsing()){
   restore(before);
   // O navegador pode terminar ajustes de dimensao no frame seguinte.
   // Nao disputar com um novo gesto ou outro redraw do operador.
   requestAnimationFrame(()=>{
    if(epoch===renderEpoch&&gesture===gestureEpoch&&activelyBrowsing()&&list.isConnected)restore(before);
   });
  }
  return result;
 };
 if(typeof previousCenter==='function')window.scrollToProgram=function(force=false,operatorRequested=false){
  if(operatorRequested){operatorBrowsing=false;gestureEpoch++}
  return previousCenter.apply(this,arguments);
 };
 window.catarinaPlaylistScrollR4P31={capture,restore,activelyBrowsing};
})();
