'use strict';
// Weekly show names are display metadata, never playback commands. The
// existing queue, MAPA and GRADE remain the only sources of executable audio.
const PROGRAM_GUIDE_DAYS=['Dom','Seg','Ter','Qua','Qui','Sex','Sáb'];
const PROGRAM_GUIDE_DATE_FORMAT={hour:'2-digit',minute:'2-digit'};

function setupProgramGuide(){
 const top=$('timerSchedule')?.closest('.live-timers');
 if(top&&!$('timerProgram')){
  const card=document.createElement('div');card.className='timer-card timer-program';
  card.innerHTML='<span>PRÓX. PROGRAMA</span><strong id="timerProgram">--:--</strong><small id="timerProgramNote">Cadastre os horários</small>';
  top.append(card);
 }
 const parent=$('textPlanForm')?.closest('.text-plan-panel');
 if(parent&&!$('programGuidePanel')){
  const panel=document.createElement('section');panel.id='programGuidePanel';panel.className='program-guide-panel';
  panel.innerHTML='<div class="program-guide-heading"><div><span class="eyebrow">GRADE SEMANAL · NOME DOS PROGRAMAS</span><h3>Programas por dia e horário</h3></div><button id="newProgramGuide" type="button">＋ Cadastrar programa</button></div><p class="muted">Use o horário-base e os dias da semana. Esta lista identifica o programa no painel superior e não altera, adianta ou interrompe a programação. O horário previsto acompanha os blocos e comerciais já carregados.</p><div id="programGuideList" class="program-guide-list"></div><p class="program-guide-txt-note">Também pode escrever no TXT da GRADE ou MAPA, ao fim de uma linha: <code>14:00 HC, VHT, MUSICA # PROGRAMA: Chega Mais</code>. O comentário dá nome ao programa nesse dia; os códigos continuam funcionando normalmente.</p>';
  parent.insertBefore(panel,parent.querySelector('.plan-help'));
 }
 if(!$('programGuideDialog')){
  const dialog=document.createElement('dialog');dialog.id='programGuideDialog';dialog.className='wide-dialog';
  dialog.innerHTML='<form id="programGuideForm" class="form-stack"><div class="dialog-head"><h2 id="programGuideDialogTitle">Cadastrar programa</h2><button type="button" id="programGuideCancel">×</button></div><input id="programGuideID" type="hidden"><div class="form-row"><label>Nome do programa<input id="programGuideName" maxlength="120" required placeholder="Ex.: Chega Mais"></label><label>Horário-base<input id="programGuideAt" type="time" required value="14:00"></label></div><fieldset><legend>Dias em que o programa vai ao ar</legend><div class="days" id="programGuideDays"></div></fieldset><label class="check-row"><input id="programGuideEnabled" type="checkbox" checked> Exibir este programa na grade</label><p class="muted">A previsão de início será calculada a partir da fila atual. Se ainda não houver duração disponível, será exibido o horário-base, identificado como estimativa.</p><div class="inline"><button class="primary" type="submit">Salvar programa</button><button type="button" id="programGuideCancelBottom">Cancelar</button></div></form>';
  document.body.append(dialog);
 }
}

function renderProgramGuide(){
 setupProgramGuide();
 const el=$('programGuideList');if(!el||!state)return;
 const items=[...(state.settings.programGuide||[])].sort((a,b)=>a.at.localeCompare(b.at)||a.name.localeCompare(b.name,'pt-BR'));
 el.innerHTML=items.length?items.map(p=>`<div class="program-guide-item ${p.enabled?'':'program-guide-inactive'}"><strong class="program-guide-at">${esc(p.at)}</strong><div class="program-guide-label"><strong>${esc(p.name)}</strong><small>${p.days.map(d=>PROGRAM_GUIDE_DAYS[d]).join(' · ')}${p.enabled?'':' · Oculto'}</small></div><div class="program-guide-actions"><button type="button" data-guide-edit="${esc(p.id)}">Editar</button><button type="button" class="danger" data-guide-delete="${esc(p.id)}">Excluir</button></div></div>`).join(''):'<p class="muted">Nenhum programa semanal cadastrado. Use “Cadastrar programa” ou inclua <code># PROGRAMA:</code> nas linhas do TXT.</p>';
}

function openProgramGuide(id=''){
 setupProgramGuide();const p=(state.settings.programGuide||[]).find(x=>x.id===id);
 $('programGuideDialogTitle').textContent=p?'Editar horário do programa':'Cadastrar programa semanal';
 $('programGuideID').value=p?.id||'';$('programGuideName').value=p?.name||'';$('programGuideAt').value=p?.at||'14:00';$('programGuideEnabled').checked=p?.enabled??true;
 const days=p?.days||[1,2,3,4,5];
 $('programGuideDays').innerHTML=PROGRAM_GUIDE_DAYS.map((day,d)=>`<label><input type="checkbox" value="${d}" ${days.includes(d)?'checked':''}>${day}</label>`).join('');
 $('programGuideDialog').showModal();
}

function programScheduleKey(at){const dt=new Date(at);if(!Number.isFinite(dt.getTime()))return '';return `${dt.getFullYear()}-${String(dt.getMonth()+1).padStart(2,'0')}-${String(dt.getDate()).padStart(2,'0')}T${String(dt.getHours()).padStart(2,'0')}:${String(dt.getMinutes()).padStart(2,'0')}`}
function sameProgramMoment(a,b){return programScheduleKey(a)===programScheduleKey(b)}

function nextProgramCandidates(now){
 const options=new Map(),cutoff=now.getTime()-90*60000;
 function offer(when,name,source,priority=1){
  const date=new Date(when),ms=date.getTime(),value=String(name||'').trim();
  if(!Number.isFinite(ms)||ms<cutoff||ms>now.getTime()+8*86400000||!value)return;
  const key=programScheduleKey(date),existing=options.get(key);
  if(!existing||priority>=existing.priority)options.set(key,{at:date,name:value,source,priority});
 }
 for(const p of state.settings.programGuide||[]){
  if(!p.enabled||!/^\d\d:\d\d$/.test(p.at))continue;
  const [h,m]=p.at.split(':').map(Number);
  for(let d=-1;d<=7;d++){
   const date=new Date(now.getFullYear(),now.getMonth(),now.getDate()+d,h,m);
   if((p.days||[]).includes(date.getDay()))offer(date,p.name,'Cadastro semanal');
  }
 }
 // Comments in MAPA have precedence over the weekly guide. GRADE comments
 // have precedence over MAPA at the same minute, since they identify music.
 for(const block of [...(txtPlanWindow.blocks||[])].sort((a,b)=>(a.source==='MAPA'?0:1)-(b.source==='MAPA'?0:1))){
  if(!block.disabled&&!block.removed&&block.programName)offer(block.at,block.programName,'TXT '+block.source,block.source==='GRADE'?3:2);
 }
 for(const en of [...state.queue,...(engine.active?.entry?[engine.active.entry]:[])]){
  if(en.programName&&en.scheduledAt)offer(en.scheduledAt,en.programName,'TXT na fila',en.blockKind==='commercial'?2:3);
 }
 return [...options.values()].sort((a,b)=>a.at-b.at);
}

function estimateProgramStart(slot,line,e,now){
 const planned=slot.at.getTime();
 const rows=line.rows.filter(r=>r.entry.blockKind==='musical'&&sameProgramMoment(r.entry.scheduledAt,slot.at));
 const first=rows[0];
 const active=e.active?.entry;
 if(active?.blockKind==='musical'&&sameProgramMoment(active.scheduledAt,slot.at)&&e.mode!=='stopped')return {started:true};
 if(first){
  if(e.mode==='playing'&&e.automatic&&!state.pauseHold&&!first.blocked&&!first.manual&&first.missing===0&&Number.isFinite(first.seconds)){
   const when=new Date(now.getTime()+Math.max(0,first.seconds)*1000);
   return {time:when,confirmed:true,detail:'Previsão pela fila atual'};
  }
  return {time:slot.at,confirmed:false,detail:state.pauseHold||first.blocked?'Aguardando PLAY para calcular':first.manual?'Aguardando avanço da trilha':first.missing?'Duração de áudio ainda desconhecida':'Fila parada ou em operação manual'};
 }
 return {time:slot.at,confirmed:false,detail:'Horário-base · sem bloco musical calculado'};
}

function updateProgramGuideTimer(e,line){
 const el=$('timerProgram');if(!el||!state)return;
 const now=new Date();let selected=null,result=null;
 for(const slot of nextProgramCandidates(now)){
  const estimate=estimateProgramStart(slot,line,e,now);
  if(estimate.started)continue;
  // A recent hour remains visible while its commercial is playing. Once
  // its start should already have passed and no musical block is queued,
  // move on rather than showing an outdated countdown indefinitely.
  if(slot.at.getTime()<now.getTime()-25*60000&&!estimate.confirmed)continue;
  selected=slot;result=estimate;break;
 }
 if(!selected){timerValue('timerProgram','--:--','Sem próximo programa cadastrado');return}
 const value=result.time.toLocaleTimeString('pt-BR',PROGRAM_GUIDE_DATE_FORMAT);
 const secs=Math.max(0,(result.time.getTime()-now.getTime())/1000);
 const note=selected.name+(result.confirmed?' · em '+timerText(secs):' · horário-base');
 const planned=selected.at.toLocaleString('pt-BR',{weekday:'short',day:'2-digit',month:'2-digit',hour:'2-digit',minute:'2-digit'});
 timerValue('timerProgram',value,note,`${selected.name} · agendado: ${planned} · ${result.detail}. O horário exato depende da execução real.`);
 el.closest('.timer-card')?.classList.toggle('program-estimated',!result.confirmed);
}

document.addEventListener('click',async e=>{
 const b=e.target.closest('button');if(!b)return;
 if(b.id==='newProgramGuide'){openProgramGuide();return}
 if(b.id==='programGuideCancel'||b.id==='programGuideCancelBottom'){$('programGuideDialog').close();return}
 if(b.dataset.guideEdit){openProgramGuide(b.dataset.guideEdit);return}
 if(b.dataset.guideDelete){
  const p=(state.settings.programGuide||[]).find(x=>x.id===b.dataset.guideDelete);if(!p||!await appConfirm('Excluir o horário de “'+p.name+'”? Não altera o TXT nem os áudios.',{title:'Excluir horário',danger:true,confirmLabel:'Excluir'}))return;
  try{await busy(b,async()=>{await change('settings',{...state.settings,programGuide:(state.settings.programGuide||[]).filter(x=>x.id!==p.id)});renderProgramGuide();toast('Horário do programa removido. A programação musical não mudou.')})}catch(err){toast(err.message,true)}
 }
});

document.addEventListener('submit',async e=>{
 if(e.target.id!=='programGuideForm')return;
 e.preventDefault();
 const name=$('programGuideName').value.trim(),at=$('programGuideAt').value,days=[...$('programGuideDays').querySelectorAll('input:checked')].map(el=>Number(el.value));
 if(!days.length){toast('Marque pelo menos 1 dia da semana.',true);return}
 const id=$('programGuideID').value||'pg-'+(crypto.randomUUID?.()||Date.now().toString(36));
 const item={id,name,at,days,enabled:$('programGuideEnabled').checked};
 const slots=(state.settings.programGuide||[]).filter(p=>p.id!==id).concat(item);
 try{await busy(e.submitter,async()=>{await change('settings',{...state.settings,programGuide:slots});$('programGuideDialog').close();renderProgramGuide();toast('Programa semanal salvo. O painel superior mostra a previsão de entrada.')})}catch(err){toast(err.message,true)}
});

// The document and the other scripts are ready before init() runs.
setupProgramGuide();
