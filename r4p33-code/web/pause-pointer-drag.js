'use strict';
// The quick PAUSA tool lives inside a draggable studio-panel title bar.
// Browser-native HTML drag can lose that gesture to panel manipulation.
// This pointer implementation owns the gesture and inserts at the visual gap.
(function installQuickPausePointerDrag(){
 const button=$('queueQuickPause'),list=$('queue');
 if(!button||!list)return;
 button.draggable=false;
 button.title='Clique para inserir após a seleção ou segure e solte entre os áudios da fila';
 let gesture=null,ghost=null,scrollFrame=0,submitting=false,suppressClickUntil=0;
 const queueRows=()=>[...list.querySelectorAll('.queue-item[data-entry]')];
 const within=(p,r)=>p.x>=r.left&&p.x<=r.right&&p.y>=r.top&&p.y<=r.bottom;
 // Returns null outside the list, the entry to insert before, or '' to append.
 function targetAt(x,y){
  if(!within({x,y},list.getBoundingClientRect()))return null;
  for(const row of queueRows()){
   const r=row.getBoundingClientRect();
   if(y<r.top+r.height/2)return row.dataset.entry;
  }
  return '';
 }
 function clearMarker(){list.classList.remove('pause-drop-active','pause-drop-empty');for(const row of list.querySelectorAll('.queue-item[data-entry]'))row.classList.remove('pause-drop-before','pause-drop-last')}
 function showMarker(anchor){
  clearMarker();if(anchor===null)return;
  list.classList.add('pause-drop-active');const rows=queueRows();
  if(!rows.length){list.classList.add('pause-drop-empty');return}
  const dest=anchor?rows.find(row=>row.dataset.entry===anchor):rows.at(-1);
  dest?.classList.add(anchor?'pause-drop-before':'pause-drop-last');
 }
 function removeGhost(){ghost?.remove();ghost=null}
 function cancel(){
  const active=gesture;gesture=null;cancelAnimationFrame(scrollFrame);scrollFrame=0;
  if(active?.source?.hasPointerCapture?.(active.id))active.source.releasePointerCapture(active.id);
  document.body.classList.remove('quick-pause-dragging');button.classList.remove('is-dragging');
  removeGhost();clearMarker();
 }
 function preview(x,y){
  if(!gesture?.moving)return;
  gesture.x=x;gesture.y=y;ghost.style.left=(x+16)+'px';ghost.style.top=(y+14)+'px';
  const anchor=targetAt(x,y);gesture.anchor=anchor;showMarker(anchor);
  ghost.classList.toggle('is-valid',anchor!==null);
  ghost.textContent=anchor===null?'☝ Ⅱ PAUSA · arraste até a lista':'☝ Ⅱ PAUSA · solte para inserir';
 }
 function autoscroll(){
  scrollFrame=0;if(!gesture?.moving)return;
  const rect=list.getBoundingClientRect(),p={x:gesture.x,y:gesture.y};
  if(p.x>=rect.left&&p.x<=rect.right&&p.y>=rect.top&&p.y<=rect.bottom){
   const edge=Math.min(58,rect.height*.2),before=list.scrollTop;
   if(p.y<rect.top+edge)list.scrollTop-=Math.max(4,(rect.top+edge-p.y)*.24);
   else if(p.y>rect.bottom-edge)list.scrollTop+=Math.max(4,(p.y-rect.bottom+edge)*.24);
   if(list.scrollTop!==before)preview(p.x,p.y);
  }
  scrollFrame=requestAnimationFrame(autoscroll);
 }
 function onPointerDown(e){
  if(submitting||e.button!==0||e.isPrimary===false)return;
  e.stopPropagation();
  gesture={id:e.pointerId,source:e.currentTarget,startX:e.clientX,startY:e.clientY,x:e.clientX,y:e.clientY,moving:false,anchor:null};
  try{gesture.source.setPointerCapture(e.pointerId)}catch{}
 }
 button.addEventListener('pointerdown',onPointerDown);
 function onPointerMove(e){
  if(!gesture||gesture.id!==e.pointerId)return;
  e.preventDefault();e.stopPropagation();
  if(!gesture.moving){
   if(Math.hypot(e.clientX-gesture.startX,e.clientY-gesture.startY)<6)return;
   gesture.moving=true;gesture.source.classList.add('is-dragging');document.body.classList.add('quick-pause-dragging');
   ghost=document.createElement('div');ghost.className='pause-pointer-ghost';ghost.setAttribute('aria-hidden','true');document.body.append(ghost);
   scrollFrame=requestAnimationFrame(autoscroll);
  }
  preview(e.clientX,e.clientY);
 }
 button.addEventListener('pointermove',onPointerMove);
 document.addEventListener('pointermove',e=>{if(gesture&&e.target!==gesture.source)onPointerMove(e)});
 async function onPointerUp(e){
  if(!gesture||gesture.id!==e.pointerId)return;
  e.preventDefault();e.stopPropagation();
  const moved=gesture.moving,anchor=moved?targetAt(e.clientX,e.clientY):null;
  if(moved)suppressClickUntil=Date.now()+800;
  cancel();if(anchor===null)return;
  window.lastAudioDropAt=Date.now();submitting=true;
  try{
   await change('queue',{action:'add',trackIds:['@PAUSA'],beforeId:anchor});
   toast('PAUSA inserida exatamente na posição em que você soltou.');
  }catch(error){toast('Não foi possível inserir a PAUSA: '+error.message,true)}
  finally{submitting=false}
 }
 button.addEventListener('pointerup',onPointerUp);
 document.addEventListener('pointerup',e=>{if(gesture&&e.target!==gesture.source)onPointerUp(e)});
 button.addEventListener('pointercancel',cancel);
 button.addEventListener('lostpointercapture',()=>{if(gesture)cancel()});
 // A release after dragging the + PAUSA button can synthesize a click.
 // Consume just that click so it never also inserts at the previous selection.
 document.addEventListener('click',e=>{
  if(Date.now()<suppressClickUntil&&e.target.closest?.('#queueQuickPause')){
   e.preventDefault();e.stopImmediatePropagation();suppressClickUntil=0;
  }
 },true);
 document.addEventListener('keydown',e=>{if(e.key==='Escape'&&gesture){e.preventDefault();cancel()}});
 window.addEventListener('blur',cancel);
 // Expose the drop-position calculation for a regression test without
 // depending on any selected queue item.
 window.quickPauseTargetAt=targetAt;
})();
