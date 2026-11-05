'use strict';
// Informações discretas do acervo: duração opcional e histórico/agenda da
// música selecionada. Nenhum arquivo é importado ou modificado nesta leitura.
(function(){
 let showDuration=true;
 try{showDuration=localStorage.getItem('catarina.explorer.showDuration')!=='0'}catch{}
 let knownState=null,byPath=new Map(),observer=null,running=0;
 const durationCache=new Map(),waiting=new Set(),jobs=[];
 const pathKey=p=>String(p||'').replaceAll('\\','/').toLowerCase();
 const key=f=>pathKey(f.path)+'|'+f.bytes+'|'+f.modified;
 function findTrack(file){
  if(!state)return null;
  if(knownState!==state){knownState=state;byPath=new Map((state.tracks||[]).map(t=>[pathKey(t.path),t]))}
  return byPath.get(pathKey(file.path))||null;
 }
 function seconds(file){
  const t=findTrack(file);
  if(t&&Number(t.duration)>0&&typeof trackDuration==='function')return trackDuration(t);
  const result=durationCache.get(key(file));
  if(!result||result<=0)return 0;
  return t&&typeof trackDuration==='function'?trackDuration({...t,duration:result}):result;
 }
 function caption(file){
  if(!showDuration)return '';
  const sec=seconds(file);
  if(!sec)return '--:--';
  const rounded=Math.max(1,Math.round(sec));
  return rounded>=3600?String(Math.floor(rounded/3600)).padStart(2,'0')+':'+String(Math.floor(rounded%3600/60)).padStart(2,'0')+':'+String(rounded%60).padStart(2,'0'):String(Math.floor(rounded/60)).padStart(2,'0')+':'+String(rounded%60).padStart(2,'0');
 }
 function refreshCaptions(){
  const files=new Map(visibleFiles().map(f=>[f.path,f]));
  const searching=!!$('explorerSearch').value.trim();
  for(const el of $('explorerItems').querySelectorAll('.audio-file[data-file]')){
   const f=files.get(el.dataset.file),small=el.querySelector('.file-duration');
   if(!f||!small)continue;
   small.textContent=(searching?folderName(parentFolder(f.path))+' · ':'')+caption(f);
   small.hidden=!showDuration&&!searching;
  }
 }
 async function probe(file){
  return new Promise(resolve=>{
   const audio=new Audio();let finished=false;
   function close(value){
    if(finished)return;finished=true;clearTimeout(timeout);
    audio.onloadedmetadata=null;audio.ondurationchange=null;audio.onerror=null;
    audio.removeAttribute('src');audio.load();resolve(value);
   }
   const timeout=setTimeout(()=>close(0),12000);
   const ready=()=>{if(Number.isFinite(audio.duration)&&audio.duration>0)close(audio.duration)};
   audio.onloadedmetadata=ready;audio.ondurationchange=ready;
   audio.onerror=()=>close(0);
   audio.preload='metadata';
   audio.src='/api/files/audio-preview?path='+encodeURIComponent(file.path);
   audio.load();
  });
 }
 function drain(){
  while(showDuration&&running<2&&jobs.length){
   const f=jobs.shift(),id=key(f);running++;
   probe(f).then(value=>{durationCache.set(id,value);refreshCaptions()}).finally(()=>{running--;waiting.delete(id);drain()});
  }
 }
 function enqueue(file){
  if(!showDuration||!file||file.directory||seconds(file)>0)return;
  const id=key(file);if(durationCache.has(id)||waiting.has(id))return;
  waiting.add(id);jobs.push(file);drain();
 }
 function afterRender(){
  const button=$('explorerDurationToggle');
  button.setAttribute('aria-pressed',String(showDuration));
  button.title=showDuration?'Ocultar duração dos áudios':'Mostrar duração dos áudios';
  if(observer)observer.disconnect();
  for(const job of jobs)waiting.delete(key(job));
  jobs.length=0;refreshCaptions();updateStatus();
  if(!showDuration)return;
  const files=new Map(visibleFiles().map(f=>[f.path,f]));
  if('IntersectionObserver' in window){
   const newObserver=new IntersectionObserver(entries=>{for(const entry of entries)if(entry.isIntersecting){
    const file=files.get(entry.target.dataset.file);if(file)enqueue(file);
    newObserver.unobserve(entry.target);
   }},{root:$('explorerItems'),rootMargin:'100px'});
   observer=newObserver;
   for(const el of $('explorerItems').querySelectorAll('.audio-file[data-file]'))observer.observe(el);
  }else for(const file of visibleFiles().slice(0,40))enqueue(file);
 }
 function toggle(){
  showDuration=!showDuration;
  try{localStorage.setItem('catarina.explorer.showDuration',showDuration?'1':'0')}catch{}
  renderExplorer();
 }
 function clock(at){
  const date=new Date(at);
  if(Number.isNaN(date.getTime()))return '';
  const hour=date.toLocaleTimeString('pt-BR',{hour:'2-digit',minute:'2-digit'});
  return date.toDateString()===new Date().toDateString()?hour:date.toLocaleDateString('pt-BR',{day:'2-digit',month:'2-digit'})+' '+hour;
 }
 function relative(at){
  const minutes=Math.round((new Date(at).getTime()-Date.now())/60000);
  if(minutes<0)return '';
  if(minutes<2)return 'agora';
  if(minutes<60)return 'em ~'+minutes+' min';
  const hours=Math.floor(minutes/60),rest=minutes%60;
  return 'em ~'+hours+'h'+(rest?' '+rest+'min':'');
 }
 function prospective(id){
  const results=[];
  if(!id||!state)return results;
  const timeline=typeof queueTimeline==='function'?queueTimeline(engine,state):null;
  for(const [i,e] of (state.queue||[]).entries()){
   if((e.selectedTrackId||e.trackId)!==id)continue;
   const row=timeline?.rows?.[i];
   if(e.scheduledAt&&new Date(e.scheduledAt).getTime()>Date.now()){
    results.push({at:new Date(e.scheduledAt).getTime(),label:'Na fila · bloco '+clock(e.scheduledAt)});
   }else if(engine.mode==='playing'&&engine.automatic&&!state.pauseHold&&row&&!row.blocked&&!row.manual&&!row.missing){
    const at=Date.now()+row.seconds*1000;
    results.push({at,label:'Na fila · previsão ≈ '+clock(at)});
   }else results.push({at:Infinity,label:'Na fila · horário depende do PLAY'});
  }
  if(typeof txtPlanWindow!=='undefined')for(const block of txtPlanWindow.blocks||[]){
   if(block.kind==='commercial'||block.source==='MAPA')continue;
   for(const [i,ref] of (block.trackIds||[]).entries()){
    const resolved=block.chosenTrackIds?.[i]||ref;
    if(resolved!==id)continue;
    const at=new Date(block.at).getTime();if(!Number.isFinite(at)||at<Date.now()-60000)continue;
    results.push({at,label:'Programada · bloco das '+clock(at)+(relative(at)?' ('+relative(at)+')':'')});
   }
  }
  return results.sort((a,b)=>a.at-b.at);
 }
 function updateStatus(){
  const footer=$('explorerMusicStatus');if(!footer)return;
  const selected=visibleFiles().filter(f=>!f.directory&&explorer.selected.has(f.path));
  if(selected.length!==1){footer.hidden=true;footer.textContent='';return}
  const f=selected[0],t=findTrack(f);
  if(t&&t.kind!=='music'){footer.hidden=true;footer.textContent='';return}
  if(!t&&$('explorerKind').value!=='music'){footer.hidden=true;footer.textContent='';return}
  const lines=[];
  if(engine.active?.track?.id===t?.id)lines.push('● Tocando agora');
  const recent=(state?.played||[]).filter(r=>r.kind==='music'&&r.trackId&&r.trackId===t?.id).sort((a,b)=>new Date(b.startedAt)-new Date(a.startedAt))[0];
  if(recent){
   const status=recent.status==='interrompido'?'Interrompida':recent.status==='erro'?'Falha na execução':'Tocou';
   lines.push(status+' · '+clock(recent.startedAt));
  }
  const upcoming=prospective(t?.id)[0];if(upcoming)lines.push(upcoming.label);
  footer.hidden=false;
  footer.textContent=lines.length?lines.join('   ·   '):'Sem execução recente ou programação confirmada para esta música';
  footer.title=footer.textContent;
 }
 setInterval(()=>{if(!$('explorerMusicStatus')?.hidden)updateStatus()},15000);
 const priorRenderAll=renderAll;
 renderAll=function(){priorRenderAll();updateStatus()};
 window.catarinaExplorerMusic={caption,afterRender,toggle,updateStatus};
})();
