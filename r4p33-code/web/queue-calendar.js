'use strict';
// Consultar é seguro durante o programa; voltar a tocar um bloco passado é
// uma operação separada, explícita, permitida somente com o áudio parado.
(() => {
 const controls=document.querySelector('.queue-panel .txt-window-controls');
 const box=document.getElementById('queue');
 if(!controls||!box)return;

 for(const id of ['studioPlanHours','textPlanHours']){
  const select=document.getElementById(id);
  if(!select)continue;
  for(const hours of [48,72]){
   if(!select.querySelector(`option[value="${hours}"]`))select.add(new Option(`${hours} horas`,String(hours)));
  }
 }

 const open=document.createElement('button');
 open.type='button';open.id='queueCalendarOpen';open.textContent='▦ Buscar data/hora';
 open.title='Consultar a grade em outra data e horário, sem afetar o áudio no ar';
 open.setAttribute('aria-expanded','false');open.setAttribute('aria-controls','queueCalendarPopover');
 controls.appendChild(open);

 const returnButton=document.createElement('button');
 returnButton.type='button';returnButton.id='queueCalendarReturn';returnButton.hidden=true;
 returnButton.textContent='↩ Voltar ao ar';
 returnButton.title='Voltar a centralizar o áudio tocando agora';
 controls.appendChild(returnButton);

 const popover=document.createElement('div');
 popover.id='queueCalendarPopover';popover.className='queue-calendar-popover';popover.hidden=true;
 popover.innerHTML=`
  <form id="queueCalendarForm">
   <div class="queue-calendar-heading"><strong>▦ Buscar na programação</strong><button type="button" id="queueCalendarClose" aria-label="Fechar calendário">×</button></div>
   <div class="queue-calendar-fields">
    <label>Data<input type="date" id="queueCalendarDate" required></label>
    <label>Hora<input type="time" id="queueCalendarTime" value="14:00" required step="60"></label>
   </div>
   <div class="queue-calendar-shortcuts"><button type="button" id="queueCalendarYesterday">Ontem</button><button type="button" id="queueCalendarToday">Hoje</button><button type="button" id="queueCalendarTomorrow">Amanhã</button></div>
   <button type="submit" class="queue-calendar-go">Ir para a grade ↗</button>
   <small id="queueCalendarStatus" role="status" aria-live="polite">Você pode consultar horários anteriores ou futuros sem interromper a rádio.</small>
   <div id="queueCalendarHistory" class="queue-calendar-history"></div>
  </form>`;
 document.body.appendChild(popover);
 const dateInput=popover.querySelector('#queueCalendarDate');
 const timeInput=popover.querySelector('#queueCalendarTime');
 const status=popover.querySelector('#queueCalendarStatus');
 const historyBox=popover.querySelector('#queueCalendarHistory');
 let selected=null;
 let historyBlocks=[];
 let historyIndex=-1;

 function dayValue(date){return `${date.getFullYear()}-${String(date.getMonth()+1).padStart(2,'0')}-${String(date.getDate()).padStart(2,'0')}`}
 function relativeDay(days){const date=new Date();date.setDate(date.getDate()+days);return dayValue(date)}
 function clockValue(date){return date.toLocaleTimeString('pt-BR',{hour:'2-digit',minute:'2-digit'})}
 function position(){
  if(popover.hidden)return;
  const rect=open.getBoundingClientRect(),width=Math.min(344,window.innerWidth-20);
  const left=Math.max(10,Math.min(window.innerWidth-width-10,rect.right-width));
  popover.style.width=width+'px';popover.style.left=left+'px';
  const height=popover.offsetHeight;
  const below=window.innerHeight-rect.bottom;
  popover.style.top=Math.max(8,below>=height+8?rect.bottom+6:rect.top-height-6)+'px';
 }
 function show(){
  if(!dateInput.value)dateInput.value=relativeDay(0);
  if(!timeInput.dataset.initialized){timeInput.value=clockValue(new Date());timeInput.dataset.initialized='true'}
  dateInput.min=relativeDay(-7);dateInput.max=relativeDay(3);
  status.textContent='Você pode consultar horários anteriores ou futuros sem interromper a rádio.';
  status.classList.remove('queue-calendar-warning');
  popover.hidden=false;open.setAttribute('aria-expanded','true');position();dateInput.focus();
 }
 function hide(){popover.hidden=true;open.setAttribute('aria-expanded','false')}

 function available(){
  const rows=[];
  const queuedByID=new Map((state?.queue||[]).map(entry=>[entry.id,entry]));
  for(const element of box.querySelectorAll('.queue-item[data-entry]')){
   const entry=queuedByID.get(element.dataset.entry);
   if(!entry?.scheduledAt)continue;
   const at=new Date(entry.scheduledAt);
   if(!Number.isNaN(at.getTime()))rows.push({element,at,kind:'queue',id:entry.id});
  }
  for(const element of box.querySelectorAll('.planned-block')){
   const index=Number(element.querySelector('[data-plan-edit]')?.dataset.planEdit);
   const block=Number.isInteger(index)?txtPlanWindow?.blocks?.[index]:null;
   if(!block?.at)continue;
   const audioRows=[...element.querySelectorAll('.planned-code-row[data-playlist-time]')];
   if(audioRows.length){
    audioRows.forEach((audio,i)=>{
     const at=new Date(Number(audio.dataset.playlistTime));
     if(!Number.isNaN(at.getTime()))rows.push({element:audio,at,kind:'plan-item',id:`${block.source}|${block.at}|${i}`});
    });
    continue;
   }
   const at=new Date(block.at);
   if(!Number.isNaN(at.getTime()))rows.push({element,at,kind:'plan',id:block.source+'|'+block.at});
  }
  return rows;
 }
 function markSelected(){
  box.querySelectorAll('.queue-calendar-hit').forEach(element=>element.classList.remove('queue-calendar-hit'));
  if(!selected)return;
  const found=available().find(row=>row.kind===selected.kind&&row.id===selected.id);
  found?.element.classList.add('queue-calendar-hit');
 }

 function scrollToAvailable(day,time){
  const target=new Date(`${day}T${time}:00`);
  const candidates=available().filter(row=>dayValue(row.at)===day).sort((a,b)=>a.at-b.at);
  if(!candidates.length)return false;
  const chosen=candidates.find(row=>row.at>=target)||candidates[candidates.length-1];
  selected={kind:chosen.kind,id:chosen.id};
  queueCalendarInspecting=true;
  browsePlayed=true;queueLastUserBrowse=Date.now();
  cancelAnimationFrame(queueScrollFrame);queueScrollFrame=0;
  programmaticScrollUntil=Date.now()+400;
  markSelected();
  const item=chosen.element.getBoundingClientRect();
  const last=box.lastElementChild;
  const below=last?Math.max(0,last.getBoundingClientRect().bottom-item.bottom):0;
  queueTrailingSpace=Math.max(26,Math.ceil(box.clientHeight-item.height-below+16));
  box.style.setProperty('--queue-trailing-space',queueTrailingSpace+'px');
  box.scrollTop=Math.max(0,box.scrollTop+item.top-box.getBoundingClientRect().top-10);
  returnButton.hidden=false;
  return true;
 }

 function stopped(){return leaseReady&&!state?.pauseHold&&engine.mode==='stopped'&&!engine.busy&&!engine.transportBusy&&!engine.active?.track}
 function renderHistory(){
  historyBox.replaceChildren();
  if(historyIndex<0)return;
  const from=Math.max(0,Math.min(historyBlocks.length-5,historyIndex-2));
  historyBlocks.slice(from,from+5).forEach((block,offset)=>{
   const i=from+offset,at=new Date(block.at),row=document.createElement('button');
   row.type='button';row.className='queue-calendar-history-item'+(historyIndex===i?' is-selected':'');
   const time=document.createElement('strong');time.textContent=`${clockValue(at)} · ${block.kind==='commercial'?'COMERCIAL':'MUSICAL'}`;
   const label=document.createElement('span');label.textContent=block.programName||block.name||block.source;
   row.append(time,label);row.addEventListener('click',()=>{historyIndex=i;renderHistory();scrollToAvailable(dayValue(at),clockValue(at))});
   historyBox.append(row);
  });
  const selectedBlock=historyBlocks[historyIndex];
  const play=document.createElement('button');play.type='button';play.className='queue-calendar-history-play';
  play.textContent=stopped()?'▶ Começar por este bloco':'■ Pare o áudio para começar daqui';play.disabled=!stopped();
  play.title=stopped()?'Iniciar no bloco escolhido sem alterar o TXT':'A consulta funciona no ar, mas voltar para tocar exige reprodução parada';
  play.addEventListener('click',()=>startFromHistory(selectedBlock));historyBox.append(play);
  position();
 }
 async function startFromHistory(block){
  if(!stopped()){
   status.textContent='Pare a reprodução oficial antes de retornar a um bloco anterior.';
   status.classList.add('queue-calendar-warning');return;
  }
  const at=new Date(block.at),label=`${block.kind==='commercial'?'comercial':'musical'} das ${clockValue(at)}`;
  if(!await appConfirm(`Começar no bloco ${label}, de ${at.toLocaleDateString('pt-BR')}?\n\nOs blocos anteriores a ele serão ignorados nesta execução. A GRADE e o MAPA originais não serão alterados.`,{title:'Iniciar em outro bloco',confirmLabel:'Iniciar aqui'}))return;
  const operation=async()=>{await api('plan-block/operate',{action:'start',scheduleId:block.scheduleId,at:block.at,source:block.source});await refresh();await refreshPlanWindow()};
  try{
   if(typeof engine.nativeWithQueueEdit==='function')await engine.nativeWithQueueEdit(operation);else await operation();
   selected=null;hide();selectedQueueID='';scrollToProgram(true,true);await engine.playPause();
   toast('Programação retomada no bloco '+label+'.');
  }catch(error){status.textContent=error.message;status.classList.add('queue-calendar-warning')}
 }
 async function seek(day,time){
  const target=new Date(`${day}T${time}:00`);
  if(Number.isNaN(target.getTime())){status.textContent='Confira a data e a hora escolhidas.';status.classList.add('queue-calendar-warning');return false}
  historyBox.replaceChildren();historyIndex=-1;historyBlocks=[];
  status.textContent='Buscando o MAPA e a GRADE desta data…';position();
  try{
   const view=await api(`plan-day?date=${encodeURIComponent(day)}`);
   historyBlocks=(view.blocks||[]).filter(block=>!block.removed&&!block.disabled).sort((a,b)=>a.at.localeCompare(b.at)||(a.source==='MAPA'?-1:1));
   if(historyBlocks.length){
    historyIndex=historyBlocks.findIndex(block=>new Date(block.at)>=target);
    if(historyIndex<0)historyIndex=historyBlocks.length-1;
    const chosen=historyBlocks[historyIndex],at=new Date(chosen.at);
    scrollToAvailable(dayValue(at),clockValue(at));
    status.textContent=`Blocos encontrados em ${at.toLocaleDateString('pt-BR')}. Selecione o horário desejado abaixo. Consultar não altera o áudio no ar.`;
    status.classList.remove('queue-calendar-warning');renderHistory();return true;
   }
   if(scrollToAvailable(day,time)){
    status.textContent='Posição localizada na grade carregada. O áudio no ar não mudou.';
    return true;
   }
   status.textContent='Não há blocos de GRADE/MAPA cadastrados nesta data. Confira os arquivos TXT.';
   status.classList.add('queue-calendar-warning');return false;
  }catch(error){status.textContent=error.message;status.classList.add('queue-calendar-warning');return false}
 }

 open.addEventListener('click',()=>popover.hidden?show():hide());
 popover.querySelector('#queueCalendarClose').addEventListener('click',hide);
 popover.querySelector('#queueCalendarYesterday').addEventListener('click',()=>{dateInput.value=relativeDay(-1);dateInput.focus()});
 popover.querySelector('#queueCalendarToday').addEventListener('click',()=>{dateInput.value=relativeDay(0);dateInput.focus()});
 popover.querySelector('#queueCalendarTomorrow').addEventListener('click',()=>{dateInput.value=relativeDay(1);dateInput.focus()});
 popover.querySelector('#queueCalendarForm').addEventListener('submit',async event=>{
  event.preventDefault();status.classList.remove('queue-calendar-warning');await seek(dateInput.value,timeInput.value);
 });
 returnButton.addEventListener('click',()=>scrollToProgram(true,true));
 document.addEventListener('click',event=>{if(!popover.hidden&&!popover.contains(event.target)&&event.target!==open)hide()});
 document.addEventListener('keydown',event=>{if(event.key==='Escape'&&!popover.hidden)hide()});
 window.addEventListener('resize',position);
 window.addEventListener('scroll',position,true);
 window.catarinaCalendarLeave=()=>{selected=null;returnButton.hidden=true;markSelected()};
 window.catarinaCalendarAfterRender=markSelected;
 window.catarinaQueueCalendar={seek,available,show,hide};
})();
