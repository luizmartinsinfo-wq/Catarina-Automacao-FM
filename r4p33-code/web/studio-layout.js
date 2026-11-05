'use strict';
const STUDIO_MODULES={player:{selector:'.playout-panel',name:'Reprodução',minW:280,minH:220},mixer:{selector:'#mixerPanel',name:'Mesa de áudio',minW:280,minH:250},queue:{selector:'.queue-panel',name:'Programação',minW:250,minH:300},files:{selector:'#explorerStudioMount',name:'Pastas e áudios',minW:280,minH:340},carts:{selector:'.cart-panel',name:'Comandos, botões e trilha',minW:220,minH:280}};
const LAYOUT_LOCK_SVG=locked=>`<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" aria-hidden="true"><rect x="5" y="10" width="14" height="11" rx="2"/><path d="${locked?'M8 10V7a4 4 0 0 1 8 0v3':'M8 10V7a4 4 0 0 1 7.8-1.3'}"/><path d="M12 14v3"/></svg>`;
const LAYOUT_GRIP_SVG='<svg viewBox="0 0 18 18" fill="currentColor" aria-hidden="true"><circle cx="6" cy="4" r="1.3"/><circle cx="12" cy="4" r="1.3"/><circle cx="6" cy="9" r="1.3"/><circle cx="12" cy="9" r="1.3"/><circle cx="6" cy="14" r="1.3"/><circle cx="12" cy="14" r="1.3"/></svg>';
class StudioPanelLayout {
 constructor(){this.installed=false;this.layout=null;this.elements={};this.serverRevision=0;this.pending=[];this.saving=false;this.error=null;this.gesture=null;this.keyboardTimer=null;this.lastWidth=0;this.lastHeight=0;this.resizeQueued=false}
 install(){
  this.canvas=$('studioCanvas');
  for(const [id,spec]of Object.entries(STUDIO_MODULES)){
   const el=this.canvas.querySelector(spec.selector),content=id==='files'?$('explorerPanel'):el,head=content.querySelector('.panel-head');this.elements[id]=el;el.dataset.module=id;el.classList.add('module-panel');
   const body=document.createElement('div');body.className='module-body';for(const child of [...content.children])if(child!==head)body.appendChild(child);content.appendChild(body);
   // Decks A/B agora aparecem no topo da reprodução, antes do nome e dos
   // controles. Preservamos os elementos e os IDs usados pelo motor de áudio.
   if(id==='player'){const decks=body.querySelector('.decks');if(decks)body.prepend(decks)}
   head.dataset.layoutHandle=id;head.classList.add('module-title');const grip=document.createElement('button');grip.type='button';grip.className='module-grip';grip.dataset.layoutHandle=id;grip.innerHTML=LAYOUT_GRIP_SVG;grip.setAttribute('aria-label','Mover painel '+spec.name);grip.setAttribute('aria-describedby','studioLayoutHelp');grip.title='Arraste para mover. Setas movem; Alt + setas redimensionam; Shift ajusta 1 pixel.';head.prepend(grip);
   for(const direction of ['n','s','e','w','ne','nw','se','sw']){const handle=document.createElement('div');handle.className='module-resize resize-'+direction;handle.dataset.layoutResize=direction;handle.dataset.moduleId=id;handle.setAttribute('aria-hidden','true');el.appendChild(handle)}
  }
  this.canvas.addEventListener('pointerdown',e=>this.pointerDown(e));this.canvas.addEventListener('pointermove',e=>this.pointerMove(e));this.canvas.addEventListener('pointerup',e=>this.pointerEnd(e));this.canvas.addEventListener('pointercancel',e=>this.pointerEnd(e,true));this.canvas.addEventListener('lostpointercapture',e=>this.pointerEnd(e,true));
  this.canvas.addEventListener('keydown',e=>this.keyDown(e));this.canvas.addEventListener('dragstart',e=>{if(e.target.closest('[data-layout-handle],.module-resize'))e.preventDefault()});
  document.addEventListener('keydown',e=>{if(e.key==='Escape'&&this.gesture){e.preventDefault();this.endGesture(true)}});window.addEventListener('blur',()=>this.endGesture(false));
  $('studioLayoutLock').addEventListener('click',()=>this.inStudio(()=>this.toggleLock()));$('studioLayoutFit').addEventListener('click',()=>this.inStudio(()=>this.fit()));$('studioLayoutReset').addEventListener('click',()=>this.inStudio(()=>this.reset()));$('studioLayoutRetry').addEventListener('click',()=>this.retry());
  // ResizeObserver roda antes do paint. Redimensionar os proprios paineis
  // dentro dele pode provocar ciclos de layout e congelar os controles.
  // Agrupe alteracoes em um unico frame, fora do callback do observer.
  this.observer=new ResizeObserver(()=>{
   if(this.resizeQueued||!this.layout)return;
   this.resizeQueued=true;
   requestAnimationFrame(()=>{
    this.resizeQueued=false;
    const width=this.canvas.clientWidth,height=this.canvas.clientHeight;
    if(width<280||(width===this.lastWidth&&height===this.lastHeight))return;
    if(this.gesture)this.endGesture(false);
    this.apply();
   });
  });this.observer.observe(this.canvas);this.installed=true;
 }
 sync(value){
  if(!this.installed)this.install();if(this.gesture||this.saving||this.pending.length||this.keyboardTimer||this.error)return;
  const incoming=value||{revision:0,locked:true,width:0,panels:[]};if(!this.layout||incoming.revision!==this.serverRevision){this.layout=structuredClone(incoming);this.serverRevision=incoming.revision;
   // A saved four-panel layout remains intact; add the new audio module below it.
   // The five-panel geometry is committed only after the operator unlocks/saves.
   if(this.layout.panels.length===4){const w=this.layout.width,old=this.layout.panels;const width=Math.min(w,500),y=Math.min(10000-360,Math.max(...old.map(p=>p.y+p.height))+16);old.push({id:'mixer',x:w-width,y,width,height:360,z:4})}
   this.apply()}
 }
 width(){return Math.max(280,this.canvas.clientWidth)}
 height(){return Math.max(180,this.canvas.clientHeight||0)}
 minHeight(id){return Math.min(STUDIO_MODULES[id].minH,Math.max(86,Math.floor(this.height()*.16)))}
 minWidth(id){return Math.min(STUDIO_MODULES[id].minW,Math.max(175,Math.floor(this.width()*.25)))}
 // Adaptacao visual de layouts antigos altos, sem regravar a configuracao salva.
 viewportPreset(){
  const w=this.width(),h=this.height(),gap=Math.max(4,Math.min(10,Math.floor(h*.012)));
  const cell=(id,x,y,width,height,z)=>({id,x,y,width,height,z});
  if(w>=990){
   const top=Math.max(110,Math.round((h-gap)*.35)),bottom=h-top-gap;
   const player=Math.round((w-gap)*.66),usable=w-gap*2,queue=Math.round(usable*.35),files=Math.round(usable*.4);
   return [cell('player',0,0,player,top,0),cell('mixer',player+gap,0,w-player-gap,top,1),
    cell('queue',0,top+gap,queue,bottom,2),cell('files',queue+gap,top+gap,files,bottom,3),
    cell('carts',queue+files+gap*2,top+gap,usable-queue-files,bottom,4)];
  }
  if(w>=640){
   const available=h-gap*2,top=Math.round(available*.29),middle=Math.round(available*.43),last=available-top-middle;
   const left=Math.round((w-gap)*.56),queue=Math.round((w-gap)*.46);
   return [cell('player',0,0,left,top,0),cell('mixer',left+gap,0,w-left-gap,top,1),
    cell('queue',0,top+gap,queue,middle,2),cell('files',queue+gap,top+gap,w-queue-gap,middle,3),
    cell('carts',0,top+middle+gap*2,w,last,4)];
  }
  const row=Math.floor((h-gap*4)/5),ids=['player','mixer','queue','files','carts'];
  return ids.map((id,z)=>cell(id,0,z*(row+gap),w,z===4?h-z*(row+gap):row,z));
 }
 geometry(){
  const w=this.width(),h=this.height();if(!this.layout?.panels.length)return [];
  const scale=w/this.layout.width;
  const rects=this.layout.panels.map(p=>{const width=Math.min(w,Math.max(this.minWidth(p.id),Math.round(p.width*scale)));return {...p,width,x:Math.max(0,Math.min(w-width,Math.round(p.x*scale)))}});
  return rects.length!==Object.keys(STUDIO_MODULES).length||rects.some(p=>p.y<0||p.y+p.height>h||p.height>h)?this.viewportPreset():rects;
 }
 capture(){
  const bounds=this.canvas.getBoundingClientRect(),width=this.width(),height=this.height();return Object.entries(STUDIO_MODULES).map(([id],z)=>{const r=this.elements[id].getBoundingClientRect(),w=Math.min(width,Math.max(this.minWidth(id),Math.round(r.width))),h=Math.min(height,Math.max(this.minHeight(id),Math.round(r.height)));return {id,x:Math.max(0,Math.min(width-w,Math.round(r.left-bounds.left))),y:Math.max(0,Math.min(height-h,Math.round(r.top-bounds.top))),width:w,height:h,z}});
 }
 localize(){this.layout={...this.layout,width:this.width(),height:this.height(),panels:this.layout.panels.length?this.geometry():this.capture()}}
 apply(){
  if(!this.layout)return;const custom=this.layout.panels.length>0;this.canvas.classList.toggle('layout-custom',custom);this.canvas.classList.toggle('layout-editing',!this.layout.locked);this.canvas.dataset.locked=String(this.layout.locked);
  if(this.canvas.clientWidth>=280){this.lastWidth=this.canvas.clientWidth;this.lastHeight=this.canvas.clientHeight;if(custom){const rects=this.geometry();for(const p of rects){const el=this.elements[p.id];Object.assign(el.style,{left:p.x+'px',top:p.y+'px',width:p.width+'px',height:p.height+'px',zIndex:String(p.z+1)})}}else{for(const el of Object.values(this.elements))for(const prop of ['left','top','width','height','z-index'])el.style.removeProperty(prop)}this.canvas.style.removeProperty('height')}
  for(const el of Object.values(this.elements)){const grip=el.querySelector('.module-grip');if(grip)grip.disabled=this.layout.locked}
  this.updateStatus();
 }
 updateStatus(){
  if(!this.layout)return;const locked=this.layout.locked;$('studioLayoutLockIcon').innerHTML=LAYOUT_LOCK_SVG(locked);$('studioLayoutLockLabel').textContent=locked?'Painéis travados':'Travar todos os painéis';$('studioLayoutLock').setAttribute('aria-pressed',String(locked));$('studioLayoutLock').classList.toggle('unlocked',!locked);$('studioLayoutFit').disabled=locked;
  $('studioLayoutHelp').textContent=locked?'Destrave o cadeado para mover e redimensionar os painéis.':'Arraste pelo título e redimensione pelas bordas ou cantos. Setas movem; Alt + setas redimensionam. Ajustes salvos automaticamente.';
  const status=$('studioLayoutStatus');status.textContent=this.error?this.error.message:this.saving||this.pending.length||this.keyboardTimer?'Salvando ajustes…':locked?'Posições protegidas · salvo':'Ajustes salvos';status.classList.toggle('layout-error',!!this.error);$('studioLayoutRetry').hidden=!this.error;$('studioLayoutRetry').textContent=this.error?.conflict?'Recarregar layout':'Tentar salvar';
 }
 raise(id){const ordered=[...this.layout.panels].sort((a,b)=>a.z-b.z).filter(p=>p.id!==id);ordered.push(this.layout.panels.find(p=>p.id===id));ordered.forEach((p,z)=>p.z=z)}
 async inStudio(action){try{if(currentView!=='studio'){await showView('studio');await new Promise(requestAnimationFrame)}action()}catch(e){toast(e.message,true)}}
 toggleLock(){
  this.endGesture(false);this.flushKeyboard();if(this.layout.locked){this.localize();this.layout.locked=false;this.apply();this.enqueue('unlock')}else{this.layout.locked=true;this.apply();this.enqueue('lock')}
 }
 fit(){
  if(this.layout.locked)return;this.endGesture(false);this.flushKeyboard();
  this.layout={...this.layout,width:this.width(),height:this.height(),panels:this.viewportPreset()};this.apply();this.enqueue('save');
 }
 reset(){
  this.endGesture(true);clearTimeout(this.keyboardTimer);this.keyboardTimer=null;this.layout={revision:this.serverRevision,locked:true,width:0,height:0,panels:[]};this.apply();this.enqueue('reset');
 }
 pointerDown(e){
  if(this.layout.locked||e.button!==0||!e.isPrimary||this.gesture)return;
  // The queue toolbar has its own interactions, including the PAUSA drag.
  // Never capture these pointers to move the entire studio panel.
  if(e.target.closest('.queue-head-actions,[data-drag-command]'))return;
  const resize=e.target.closest('[data-layout-resize]'),title=e.target.closest('[data-layout-handle]');if(!resize&&!title)return;
  if(!resize&&e.target.closest('button,input,select,textarea,a,label')&&!e.target.closest('.module-grip'))return;
  const id=resize?.dataset.moduleId||title.dataset.layoutHandle;if(!STUDIO_MODULES[id])return;e.preventDefault();this.flushKeyboard();this.localize();const before=structuredClone(this.layout);this.raise(id);this.gesture={id,direction:resize?.dataset.layoutResize||'',pointerId:e.pointerId,startX:e.clientX,startY:e.clientY,scrollY:window.scrollY,rect:{...this.layout.panels.find(p=>p.id===id)},before,moved:false};this.canvas.setPointerCapture(e.pointerId);document.body.classList.add('moving-module');this.elements[id].classList.add('module-active');this.apply();
 }
 pointerMove(e){
  const g=this.gesture;if(!g||g.pointerId!==e.pointerId)return;e.preventDefault();const dx=Math.round(e.clientX-g.startX),dy=Math.round(e.clientY-g.startY+window.scrollY-g.scrollY);if(Math.abs(dx)+Math.abs(dy)>2)g.moved=true;const p=this.layout.panels.find(p=>p.id===g.id),o=g.rect,d=g.direction,w=this.layout.width,h=this.height(),minW=this.minWidth(g.id),minH=this.minHeight(g.id);
  if(!d){p.x=Math.max(0,Math.min(w-o.width,o.x+dx));p.y=Math.max(0,Math.min(h-o.height,o.y+dy))}
  else{
   if(d.includes('e'))p.width=Math.max(minW,Math.min(w-o.x,o.width+dx));
   if(d.includes('s'))p.height=Math.max(minH,Math.min(h-o.y,o.height+dy));
   if(d.includes('w')){p.x=Math.max(0,Math.min(o.x+o.width-minW,o.x+dx));p.width=o.x+o.width-p.x}
   if(d.includes('n')){p.y=Math.max(0,Math.min(o.y+o.height-minH,o.y+dy));p.height=o.y+o.height-p.y}
  };this.apply();
 }
 pointerEnd(e,cancel=false){if(this.gesture?.pointerId===e.pointerId)this.endGesture(cancel)}
 endGesture(cancel=false){
  const g=this.gesture;if(!g)return;this.gesture=null;if(cancel)this.layout=g.before;this.elements[g.id].classList.remove('module-active');document.body.classList.remove('moving-module');if(this.canvas.hasPointerCapture(g.pointerId))this.canvas.releasePointerCapture(g.pointerId);this.apply();if(!cancel)this.enqueue('save');
 }
 keyDown(e){
  const grip=e.target.closest('.module-grip');if(!grip||this.layout.locked||!['ArrowLeft','ArrowRight','ArrowUp','ArrowDown'].includes(e.key))return;e.preventDefault();e.stopPropagation();this.localize();const id=grip.dataset.layoutHandle,p=this.layout.panels.find(p=>p.id===id),step=e.shiftKey?1:10;this.raise(id);
  if(e.altKey){if(e.key==='ArrowLeft')p.width=Math.max(this.minWidth(id),p.width-step);if(e.key==='ArrowRight')p.width=Math.min(this.layout.width-p.x,p.width+step);if(e.key==='ArrowUp')p.height=Math.max(this.minHeight(id),p.height-step);if(e.key==='ArrowDown')p.height=Math.min(this.height()-p.y,p.height+step)}
  else{if(e.key==='ArrowLeft')p.x=Math.max(0,p.x-step);if(e.key==='ArrowRight')p.x=Math.min(this.layout.width-p.width,p.x+step);if(e.key==='ArrowUp')p.y=Math.max(0,p.y-step);if(e.key==='ArrowDown')p.y=Math.min(this.height()-p.height,p.y+step)}
  this.apply();clearTimeout(this.keyboardTimer);this.keyboardTimer=setTimeout(()=>{this.keyboardTimer=null;this.enqueue('save')},400);this.updateStatus();
 }
 flushKeyboard(){if(this.keyboardTimer){clearTimeout(this.keyboardTimer);this.keyboardTimer=null;this.enqueue('save')}}
 enqueue(action){
  const item={action,layout:structuredClone(this.layout)};if(action==='save'&&this.pending.at(-1)?.action==='save')this.pending[this.pending.length-1]=item;else this.pending.push(item);this.updateStatus();this.saveNext();
 }
 async saveNext(){
  if(this.saving||this.error||!this.pending.length)return;this.saving=true;this.updateStatus();const item=this.pending[0];
  try{const result=await api('studio-layout',{...item,expectedRevision:this.serverRevision},{keepalive:true});this.serverRevision=result.layout.revision;this.layout.revision=this.serverRevision;this.pending.shift();state.studioLayout=structuredClone(result.layout)}
  catch(e){
   this.error={message:e.message,conflict:e.status===409};
   // Nao bloqueie os cliques nem os arrastes por falha de persistencia.
   // Os ajustes locais continuam disponiveis; o operador pode tentar salvar
   // novamente, sem encerrar o programa e sem perder a transmissao.
   const sidebar=$('studioLayoutSidebar');if(sidebar)sidebar.open=true;
   toast('Posições ainda não salvas: '+e.message+'. Confira Painéis do Estúdio.',true);
  }
  finally{this.saving=false;this.updateStatus();if(this.pending.length&&!this.error)this.saveNext()}
 }
 async retry(){
  if(!this.error)return;if(this.error.conflict){try{const result=await api('state');this.pending=[];this.error=null;this.layout=null;this.sync(result.state.studioLayout);toast('Layout recarregado. Você pode destravar e ajustar novamente.')}catch(e){this.error={message:e.message,conflict:true};this.updateStatus()}}else{this.error=null;this.saveNext()}
 }
 viewChanged(view){if(view==='studio')requestAnimationFrame(()=>this.apply());else this.endGesture(false)}
}
const studioLayout=new StudioPanelLayout();
