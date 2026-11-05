/* R4P26: leitura de 24 horas como uma playlist de consulta.
 * Nunca chama comandos de reproducao nem reorganiza a fila oficial. */
(() => {
 'use strict';
 const list=document.getElementById('queue');
 const panel=list?.closest('.queue-panel');
 if(!list||!panel)return;
 const bar=document.createElement('div');
 bar.id='gradePlaylistNav';
 bar.className='grade-playlist-nav';
 bar.innerHTML='<label title="Consultar a playlist das próximas 24 horas">◷ <select id="gradePlaylistHour" aria-label="Ir para uma hora nas proximas 24 horas"><option value="">Ir para horário…</option></select></label><button type="button" id="gradePlaylistNow" title="Voltar ao áudio em execução (atalho T)">↩</button><button type="button" id="gradePlaylistLoad24" hidden title="Carregar no minimo 24 horas de GRADE e MAPA">24h</button><span id="gradePlaylistStatus" role="status" aria-live="polite"></span>';
 // O seletor deve ocupar o espaco de uma barra JA existente, jamais criar
 // outra linha acima da playlist (cada pixel vertical importa no estudio).
 const toolbar=panel.querySelector('.txt-window-controls')||panel.querySelector('.queue-head-actions');
 toolbar.append(bar);
 panel.classList.add('grade-playlist-mode');
 const hourSelect=bar.querySelector('#gradePlaylistHour');
 const nowButton=bar.querySelector('#gradePlaylistNow');
 const loadButton=bar.querySelector('#gradePlaylistLoad24');
 const status=bar.querySelector('#gradePlaylistStatus');
 let optionsHour=-1;
 function clock(date){return date.toLocaleTimeString('pt-BR',{hour:'2-digit',minute:'2-digit'})}
 function day(date){return date.toLocaleDateString('pt-BR',{day:'2-digit',month:'2-digit'})}
 function fillHours(){
  const now=new Date(),currentHour=Math.floor(now.getTime()/3600000);
  if(currentHour===optionsHour)return;
  optionsHour=currentHour;
  hourSelect.replaceChildren(new Option('Escolha o horário…',''));
  for(let h=1;h<=24;h++){
   const date=new Date(now.getFullYear(),now.getMonth(),now.getDate(),now.getHours()+h);
   hourSelect.add(new Option(`${day(date)} · ${clock(date)}`,date.toISOString()));
  }
 }
 function updateAvailability(){
  const hours=Number(typeof txtPlanWindow!=='undefined'?txtPlanWindow?.hours||24:24);
  loadButton.hidden=hours>=24;
  const planned=list.querySelectorAll('.planned-code-row:not(.planned-code-discarded)').length;
  const audible=list.querySelectorAll('.planned-cue-button:not(:disabled)').length;
  status.textContent=hours<24?`Carregado: ${hours}h · use Carregar 24h`:`${planned} áudios futuros · ${audible} disponíveis na pré-escuta`;
  bar.title=status.textContent;
 }
 function restoreNow(){
  hourSelect.value='';
  if(typeof window.catarinaCalendarLeave==='function')window.catarinaCalendarLeave();
  if(typeof queueCalendarInspecting!=='undefined')queueCalendarInspecting=false;
  if(typeof browsePlayed!=='undefined')browsePlayed=false;
  if(typeof scrollToProgram==='function')scrollToProgram(true,true);
  status.textContent='Acompanhando a programação no ar';
 }
 function jumpToHour(iso){
  if(!iso)return;
  const target=Date.parse(iso);
  if(!Number.isFinite(target))return;
  // Ir para o audio mais proximo do horario consultado. O calendario antigo
  // conhecia apenas o inicio dos blocos e nao os itens dentro deles.
  const future=[...list.querySelectorAll('.planned-code-row[data-playlist-time],.queue-item[data-playlist-time]')]
   .map(element=>({element,at:new Date(Number(element.dataset.playlistTime))}))
   .filter(entry=>Number.isFinite(entry.at.getTime()))
   .sort((a,b)=>a.at-b.at);
  const chosen=future.find(item=>item.at.getTime()>=target)||future.at(-1);
  if(!chosen){status.textContent='Nenhum áudio futuro carregado: confira os arquivos de GRADE/MAPA.';return}
  if(typeof queueCalendarInspecting!=='undefined')queueCalendarInspecting=true;
  if(typeof browsePlayed!=='undefined')browsePlayed=true;
  if(typeof queueLastUserBrowse!=='undefined')queueLastUserBrowse=Date.now();
  if(typeof queueScrollFrame!=='undefined'){
   cancelAnimationFrame(queueScrollFrame);queueScrollFrame=0;
  }
  if(typeof programmaticScrollUntil!=='undefined')programmaticScrollUntil=Date.now()+500;
  const row=chosen.element,rect=row.getBoundingClientRect(),viewport=list.getBoundingClientRect();
  list.scrollTop=Math.max(0,list.scrollTop+rect.top-viewport.top-7);
  const chosenClock=new Date(chosen.at);
  status.textContent=`Consulta: ${day(chosenClock)} às ${clock(chosenClock)} · AR não alterado`;
 }
 function decorateTimes(){
  for(const row of list.querySelectorAll('.planned-code-row')){
   const caption=row.querySelector('.planned-item-time')?.textContent||'';
   const match=caption.match(/(?:Previsto:\s*)[≈ ]*(\d{2}:\d{2})/);
   let span=row.querySelector('.grade-playlist-clock');
   if(!span){span=document.createElement('span');span.className='grade-playlist-clock';row.prepend(span)}
   span.textContent=caption.includes('DESATIVADO')||caption.includes('FORA DA EXECUÇÃO')?'—':match?.[1]||'≈ --:--';
   span.title=caption||'Horário estimado ainda não disponível';
  }
  // The live queue uses the same clock column as the future GRADE/MAPA.
  for(const row of list.querySelectorAll('.queue-item[data-entry]')){
   const caption=row.querySelector('.queue-eta')?.textContent||'';
   const match=caption.match(/(?:≈|≥)\s*(\d{2}:\d{2})/);
   let span=row.querySelector('.grade-playlist-clock');
   if(!span){span=document.createElement('span');span.className='grade-playlist-clock';row.prepend(span)}
   span.textContent=match?.[1]||'—';
   span.title=caption||'Aguardando reprodução ou comando manual';
  }
 }
 hourSelect.addEventListener('change',()=>jumpToHour(hourSelect.value));
 // Rolagem comum não é consulta de calendário. O operador pode escolher
 // retorno em 3–30 s ou "Só na troca"; somente DESATIVADO fixa a posição.
 // A busca explícita por horário acima continua protegida até T/Voltar.
 for(const type of ['wheel','touchstart'])list.addEventListener(type,()=>{
  if(typeof browsePlayed!=='undefined')browsePlayed=true;
  if(typeof queueAutoCenterArmed!=='undefined')queueAutoCenterArmed=typeof queueCenterDelay==='function'&&queueCenterDelay()>0;
  if(typeof queueLastUserBrowse!=='undefined')queueLastUserBrowse=Date.now();
 },{passive:true});
 nowButton.addEventListener('click',restoreNow);
 loadButton.addEventListener('click',()=>{
  const input=document.getElementById('studioPlanHours');
  if(!input)return;
  input.value='24';input.dispatchEvent(new Event('change',{bubbles:true}));
  status.textContent='Carregando 24 horas da programação…';
 });
 const previousRender=window.renderProgramQueue;
 if(typeof previousRender==='function')window.renderProgramQueue=function(...args){
  const result=previousRender.apply(this,args);
  decorateTimes();updateAvailability();return result;
 };
 fillHours();updateAvailability();decorateTimes();
 setInterval(fillHours,60000);
 // Recalculate only text labels; preserve every row and the operator's scroll.
 setInterval(()=>{
  if(typeof state==='undefined'||!state||!list.isConnected)return;
  if(typeof decorateQueueTimes==='function')decorateQueueTimes(true);
  decorateTimes();updateAvailability();
 },30000);
})();
