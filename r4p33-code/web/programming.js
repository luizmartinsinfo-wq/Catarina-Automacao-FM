'use strict';
let upcomingInfo={ready:false,next:null,error:''},upcomingBusy=false,upcomingLast=0;
let browsePlayed=false,programmaticScrollUntil=0,lastProgramEntry='',lastPlayedEntry='',queueScrollFrame=0,queueTrailingSpace=26;
let queueScrollRestoring=false,queueAutoCenterArmed=false,queueDragInProgress=false;
// A inspeção de um horário futuro não deve ser interrompida pela centralização automática.
let queueCalendarInspecting=false;
let approachingEntry='';
let queueLastUserBrowse=0;
const queueCenterDelays=[-1,0,3,5,10,20,30];
function queueCenterDelay(){try{const stored=localStorage.getItem('catarina.queue.centerDelay');if(stored===null)return 0;const saved=Number(stored);return queueCenterDelays.includes(saved)?saved:0}catch{return 0}}
function setQueueCenterDelay(seconds){
 const delay=queueCenterDelays.includes(Number(seconds))?Number(seconds):0;
 try{localStorage.setItem('catarina.queue.centerDelay',String(delay))}catch{}
 if(delay<0){cancelAnimationFrame(queueScrollFrame);queueScrollFrame=0;queueAutoCenterArmed=false;browsePlayed=true}
 else if(browsePlayed){queueAutoCenterArmed=delay>0;queueLastUserBrowse=Date.now()}
 return delay;
}
// Só a edição ou o arraste em andamento suspendem o retorno configurado.
// Seleção e mouse parado sobre a grade não são um bloqueio permanente.
function queueOperatorInspecting(){
 return queueDragInProgress||!!document.querySelector?.('dialog[open]');
}
function shouldCenterOnTrackChange(entryChanged,current,mode){
 return !!(entryChanged&&current&&mode==='playing'&&browsePlayed&&queueCenterDelay()===0&&!queueCalendarInspecting&&!queueOperatorInspecting());
}
function followProgramPosition(e){
 if(queueCalendarInspecting||queueCenterDelay()<0)return;
 if(!browsePlayed||e.mode!=='playing'||!e.active?.track||currentView!=='studio')return;
 if(queueOperatorInspecting())return;
 // O temporizador volta ao áudio após a última interação, mesmo com
 // uma linha selecionada. Rolagem sintética não deve rearmá-lo.
 const delay=queueCenterDelay();if(delay>0&&queueAutoCenterArmed&&queueLastUserBrowse&&Date.now()-queueLastUserBrowse>=delay*1000){queueAutoCenterArmed=false;scrollToProgram(true,true)}
}
const txtCollapsedBlocks=new Set();
let lastFutureDOMKey='';
function timerText(seconds){if(!Number.isFinite(seconds))return '--:--';seconds=Math.max(0,Math.ceil(seconds));const h=Math.floor(seconds/3600),m=Math.floor((seconds%3600)/60),s=seconds%60;return (h?String(h).padStart(2,'0')+':':'')+String(m).padStart(2,'0')+':'+String(s).padStart(2,'0')}
async function refreshUpcoming(force=false){if(upcomingBusy||(!force&&Date.now()-upcomingLast<10000))return;upcomingBusy=true;try{const result=await api('upcoming');upcomingInfo={ready:true,next:result.next,error:result.textError||''};upcomingLast=Date.now()}catch(e){upcomingInfo={ready:false,next:null,error:e.message}}finally{upcomingBusy=false;if(state)updateTopTimers(engine)}}
function queueTimeline(e,st){
 const active=e.active?.track&&!playbackDone(e.active)?e.active:null,remaining=active&&Number.isFinite(active.audio.duration)?playbackRemaining(active):0;
 let manual=!!active?.segment?.loop;let cursor=remaining,missing=active&&!Number.isFinite(active.audio.duration)?1:0,previousTrack=active?.track,previousDuration=remaining,blocked=false;
 const reserved=e.nativeOfficial?window.catarinaNativeOfficialPending:null;
 const items=reserved?.entry?[reserved.entry,...st.queue]:st.queue;
 const rows=[];for(const item of items){const t=item.id===reserved?.entry?.id?reserved.track:entryTrack(item);if(e.automatic&&!blocked&&!manual&&previousTrack&&t&&item.trackId!=='@HC')cursor=Math.max(0,cursor-Math.min(transitionOverlap(previousTrack,t),previousDuration));rows.push({entry:item,track:t,seconds:cursor,missing,blocked,manual});if(item.trackId==='@PAUSA'||t?.kind==='reading'){blocked=true;previousTrack=null;continue};const length=trackDuration(t);if(programLoop(t))manual=true;cursor+=length;if(!length)missing++;previousDuration=length;previousTrack=t}
 return {active,remaining,rows,looping:!!active?.segment?.loop};
}
function timerValue(id,value,detail,title=''){const el=$(id);if(!el)return;if(el.textContent!==value)el.textContent=value;const note=$(id+'Note');if(note&&note.textContent!==detail)note.textContent=detail;if(title)el.parentElement.title=title}
function estimate(row,e){if(!row)return {value:'SEM BLOCO',note:''};if(e.mode==='held'||state.pauseHold)return {value:'APÓS PLAY',note:'Programação em PAUSA'};if(row.blocked)return {value:'APÓS PAUSA',note:'Depende do PLAY do operador'};if(row.manual)return {value:'APÓS AVANÇO',note:'Trilha em LOOP · avance para continuar'};const pending=e.mode!=='playing'||!e.automatic;return {value:(row.missing?'≥ ':'')+timerText(row.seconds),note:row.missing?`${row.missing} duração(ões) a calcular${pending?' · após PLAY':''}`:pending?(e.automatic?'Tempo de fila · após PLAY':'Depende do avanço do operador'):'Estimativa da fila atual'}}
function updateTopTimers(e){
 if(!state)return;const line=queueTimeline(e,state),hold=e.mode==='held'||state.pauseHold,active=line.active;
 if(active)timerValue('timerCurrent',timerText(playbackElapsed(active)),`${e.mode==='paused'?'Pausado · ':''}${line.looping?'LOOP · até avançar':'restam '+timerText(line.remaining)}`);else timerValue('timerCurrent',hold?'PAUSA':'--:--',hold?'Aguardando PLAY do operador':'Nenhum áudio em execução');
 const first=line.rows[0];if(hold)timerValue('timerNext','APÓS PLAY','Aguardando o operador');else if(line.looping&&first)timerValue('timerNext','APÓS AVANÇO','Trilha em LOOP · use Próximo');else if(first?.entry.trackId==='@PAUSA')timerValue('timerNext','APÓS PAUSA','PAUSA antes do próximo áudio');else if(first){const item=estimate(first,e);timerValue('timerNext',item.value,item.note,codedTitle(first.track))}else timerValue('timerNext','--:--','Sem próximo áudio programado');
 const pause=line.rows.find(r=>r.entry.trackId==='@PAUSA');if(hold)timerValue('timerPause','EM PAUSA','Somente PLAY libera a programação');else if(pause){const item=estimate(pause,e);timerValue('timerPause',item.value,item.note)}else timerValue('timerPause','SEM PAUSA','Nenhum comando PAUSA na fila');
 const block=line.rows.find(r=>r.entry.blockId&&r.entry.blockId!==active?.entry?.blockId);if(block){const item=estimate(block,e);timerValue('timerBlock',item.value,block.entry.blockName||item.note,`${block.entry.blockName||'Bloco'} · ${item.note}`)}else timerValue('timerBlock','SEM BLOCO','Nenhum bloco seguinte na fila');
 if(upcomingInfo.next){const item=upcomingInfo.next,seconds=(new Date(item.at).getTime()-Date.now())/1000;timerValue('timerSchedule',timerText(seconds),new Date(item.at).toLocaleTimeString('pt-BR',{hour:'2-digit',minute:'2-digit'})+' · '+item.name,(item.hardStart?'Horário rígido':'Próxima troca após o horário')+' · '+item.source)}else timerValue('timerSchedule',upcomingInfo.ready?'SEM HORÁRIO':'--:--',upcomingInfo.error?'Agenda indisponível':'Nenhum agendamento futuro');
 if(typeof updateProgramGuideTimer==='function')updateProgramGuideTimer(e,line);
 document.querySelector('.live-timers')?.classList.toggle('on-hold',!!hold);
}
function playedStatus(status){return {fim:'TOCOU',transicao:'TRANSIÇÃO',interrompido:'INTERROMPIDO',erro:'FALHA', 'sem-fim':'TÉRMINO NÃO CONFIRMADO'}[status]||'EXECUTADO'}
function scrollToProgram(force=false,operatorRequested=false){
 // `force` is also used by automatic track changes. It must never override
 // the DJ's explicit "DESATIVADO" preference. Only the operator's manual
 // CENTRALIZAR action (or its T shortcut) may bypass that preference.
 if(queueCenterDelay()<0&&!operatorRequested)return;
 // A consulta por calendário exige volta explícita. Em navegação comum,
 // o retorno automático configurado usa a mesma centralização manual.
 if((browsePlayed||queueCalendarInspecting)&&!operatorRequested)return;
 if(queueCalendarInspecting&&!force)return;
 if(queueCalendarInspecting&&force){queueCalendarInspecting=false;window.catarinaCalendarLeave?.()}
 if(browsePlayed&&!force)return;
 cancelAnimationFrame(queueScrollFrame);queueScrollFrame=0;
 const box=$('queue'),anchor=$('programAnchor');if(!box||!anchor||!box.clientHeight)return;
 // O áudio em execução fica no TOPO visível. O histórico permanece no DOM,
 // imediatamente acima: basta rolar para cima para conferir o que já tocou.
 box.style.setProperty('--queue-leading-space','12px');
 const target=box.querySelector('.current-program-item,.program-hold')||anchor;
 const item=target.getBoundingClientRect(),list=box.getBoundingClientRect();
 // Reserva apenas o mínimo abaixo para que o último áudio possa chegar ao
 // topo, mesmo quando não existe programação suficiente depois dele.
 const last=box.lastElementChild,below=last?Math.max(0,last.getBoundingClientRect().bottom-item.bottom):0;
 const bottomSpace=Math.max(26,Math.ceil(box.clientHeight-item.height-below+12));
 queueTrailingSpace=bottomSpace;
 box.style.setProperty('--queue-trailing-space',bottomSpace+'px');
 programmaticScrollUntil=Date.now()+500;browsePlayed=false;queueAutoCenterArmed=false;
 box.scrollTop=Math.max(0,box.scrollTop+item.top-list.top-6);
}
function followApproachingChange(e){if(queueCalendarInspecting||queueCenterDelay()<0||browsePlayed)return;const d=e.active;if(!d?.track||d.segment?.loop||!d.entry||e.mode!=='playing'||!e.automatic||d.audio.paused||playbackDone(d)||d.logged)return;const remaining=playbackRemaining(d),lead=Math.max(5,transitionOverlap(d.track,entryTrack(state.queue[0]))+2);if(Number.isFinite(remaining)&&remaining>0&&remaining<=lead&&approachingEntry!==d.entry.id){approachingEntry=d.entry.id;scrollToProgram(true)}}
function renderProgramQueue(){
 const box=$('queue'),oldScroll=box.scrollTop,records=state.played||[],current=engine.active?.track&&!playbackDone(engine.active)&&['playing','paused'].includes(engine.mode)?engine.active:null,entryKey=current?.entry?.id||((state.pauseHold||engine.mode==='held')?'hold':'idle');
 // A projeção de 24h costuma ter centenas de blocos. Reutilize os mesmos
 // elementos enquanto o TXT não mudar: a fila no ar pode atualizar sem
 // destruir/recriar milhares de linhas que o operador está consultando.
 const futureEnabled=!!(state.settings.textPlanEnabled||state.settings.mapPlanEnabled);
 const futureDOMKey=futureEnabled?lastPlanWindowPaint+'|'+[...txtCollapsedBlocks].sort().join('|'):'';
 const oldFutureHead=box.querySelector('.planned-heading');
 const reuseFuture=!!(futureEnabled&&oldFutureHead&&futureDOMKey===lastFutureDOMKey);
 window.catarinaFutureDOMReused=reuseFuture;
 // The list is repainted often while audio plays. Retain the same visible
 // track at the same screen position, not merely the old pixel scrollTop.
 const viewport=box.getBoundingClientRect();
 const pinned=(browsePlayed||queueCenterDelay()<0)?[...box.querySelectorAll('.queue-item[data-entry],.current-program-item[data-playing-entry]')].map(row=>({row,rect:row.getBoundingClientRect()})).find(item=>item.rect.bottom>viewport.top+3&&item.rect.top<viewport.bottom):null;
 const scrollAnchor=pinned?{id:pinned.row.dataset.entry||pinned.row.dataset.playingEntry,offset:pinned.rect.top-viewport.top}:null;
 const nativeReserved=engine.nativeOfficial?window.catarinaNativeOfficialPending:null;
 const displayQueue=visibleQueueEntries();
 normalizeQueueSelection();$('queueCount').textContent=displayQueue.length;
 let html=records.length?`<div class="played-heading">JÁ TOCOU <span>${records.length} / 50</span><button type="button" id="clearPlayed" title="Limpar somente os itens já tocados da tela; mantém o histórico de operações">✕ Limpar já tocou</button></div>`:'';
 html+=records.map(r=>`<div class="played-item block-kind-${esc(r.blockKind||(r.kind==='commercial'?'commercial':'musical'))}" data-played-key="${esc(r.entryId||r.trackId)}" aria-disabled="true" title="${esc(codedTitle(r))} · ${esc(r.artist||'')} · ${esc(playedStatus(r.status))}"><span class="played-mark">✓</span><div class="queue-info"><strong>${esc(codedTitle(r))}</strong><small>${esc(r.artist||r.source||'')}${r.startedAt?' · '+esc(new Date(r.startedAt).toLocaleTimeString('pt-BR',{hour:'2-digit',minute:'2-digit'})):''}</small></div>${track(r.trackId)?`<button type="button" class="queue-cue-button" data-played-cue="${esc(r.trackId)}" title="Ouvir novamente na saída PRÉ-ESCUTA">◖ Ouvir</button>`:''}<span class="played-status">${esc(playedStatus(r.status))}</span></div>`).join('');
 html+='<div id="programAnchor"></div>';
 if(current){
  const bedLoop=loopingBedOnAir(current);
  html+=`<div class="current-program-item block-kind-${entryBlockKind(current.entry,current.track)}${queueSelectionClass(current.entry.id)}${bedLoop?' current-bed-loop':''}" data-playing-entry="${esc(current.entry.id)}" tabindex="0" aria-current="true"><span class="current-indicator">▶</span><div class="queue-info"><span class="on-air-label ${engine.mode==='paused'?'on-air-paused':''}">${engine.mode==='paused'?'Ⅱ PAUSADO':'● TOCANDO AGORA'}</span>${bedLoop?`<span class="bed-loop-badge" title="Esta trilha repete continuamente até o operador usar Próximo"><svg viewBox="0 0 24 24" aria-hidden="true"><path d="m17 2 4 4-4 4M3 11V9a3 3 0 0 1 3-3h15M7 22l-4-4 4-4M21 13v2a3 3 0 0 1-3 3H3" fill="none" stroke="currentColor" stroke-width="2.4" stroke-linecap="round" stroke-linejoin="round"/></svg> TRILHA EM LOOP · ${engine.mode==='paused'?'PAUSADA':'REPETINDO'}</span>`:''}<strong>${esc(codedTitle(current.track))}</strong><small>${current.segment.loop?'↻ LOOP · ':''}${esc(current.entry.source||kinds[current.track.kind]||'Áudio local')}</small></div><button type="button" class="queue-cue-button" data-playing-cue="${esc(current.track.id)}" title="Ouvir na saída de pré-escuta, sem afetar o ar">◖ Ouvir</button></div>`;
 }
 else if(state.pauseHold||engine.mode==='held')html+=isOnAirReading(state.holdEntry)?'<div class="program-hold"><strong>✎ LEITURA AO VIVO</strong><small>Janela do texto aberta · aguardando o locutor concluir</small></div>':'<div class="program-hold"><strong>Ⅱ PAUSA DA GRADE</strong><small>Aguardando seu comando de PLAY</small></div>';
 let previousBlock='',blockNumber=0;
 displayQueue.forEach((en,i)=>{const t=nativeReserved?.entry?.id===en.id?nativeReserved.track:entryTrack(en),key=queueGroupKey(en),reading=t?.kind==='reading';if(key!==previousBlock){blockNumber++;html+=queueBlockHeading(en)}previousBlock=key;html+=`<div class="queue-item block-kind-${entryBlockKind(en,t)}${queueSelectionClass(en.id)} queue-tone-${i%2} ${queueCommandStyle(en,t)} ${i===0?'next-highlight':''} ${en.trackId==='@PAUSA'||reading?'pause-marker':''}" tabindex="0" draggable="true" data-entry="${esc(en.id)}" data-track="${esc(en.trackId)}"><span class="queue-number">${String(i+1).padStart(2,'0')}</span><span class="kind-dot kind-${esc(t?.kind)}"></span><div class="queue-info">${i===0?'<span class="up-next-label">▸ PRÓXIMO</span>':''}${queueCommandBadge(en,t)}<strong>${esc(codedTitle(t))}</strong><small>${esc(en.source)}${esc(speechQueueNote(en))}${t?.artist?' · '+esc(t.artist):''}</small></div><span class="queue-duration">${reading?'LER TXT':en.trackId==='@PAUSA'?'PLAY':programLoop(t)?'↻ LOOP':duration(trackDuration(t))}</span><div class="queue-actions">${en.trackId.startsWith('@LEITURA:')?`<button type="button" class="queue-cue-button" data-reading-view="${esc(t.code)}" title="Visualizar e editar o texto TXT antes de entrar ao vivo">✎ Texto</button>`:en.trackId!=='@PAUSA'&&!reading?`<button type="button" class="queue-cue-button" data-queue-cue="${esc(en.id)}" title="Ouvir na saída PRÉ-ESCUTA sem mudar a programação">◖ Ouvir</button>`:''}${queueSelectButton(en.id)}${speechQueueActions(en)}<button class="mini" data-queue="up" data-id="${esc(en.id)}" aria-label="Subir na fila" title="Subir na fila">↑</button><button class="mini" data-queue="down" data-id="${esc(en.id)}" aria-label="Descer na fila">↓</button><button class="mini" data-queue="remove" data-id="${esc(en.id)}" aria-label="Remover da fila">×</button></div></div>`});
 if(futureEnabled&&!reuseFuture){
  const future=txtPlanWindow.blocks||[];
  html+=`<div class="planned-heading">◷ GRADE CONTÍNUA · PRÓXIMAS ${esc(txtPlanWindow.hours)}H <span>${future.length} bloco(s) musicais/comerciais · horários previstos por áudio · ! = horário exato</span></div>`;
  if(!future.length){
   const sources=txtPlanWindow.sources||[];
   html+='<div class="planned-empty">Nenhum bloco TXT novo neste período. A fila acima pode conter blocos já carregados. Veja o diagnóstico dos arquivos:</div>';
   for(const source of sources)html+=`<div class="planned-source-status ${source.error?'planned-source-error':''}"><strong>${esc(source.source)} · ${esc(source.day)}</strong> · ${source.error?'⚠ '+esc(source.error):`${source.total} horário(s) no TXT · ${source.inQueue} na fila · ${source.remaining} futuros`}<small>${esc(source.file||'Arquivo ainda não localizado')}</small></div>`;
  }
  future.forEach((block,bi)=>{const dt=new Date(block.at),date=dt.toLocaleDateString('pt-BR',{weekday:'short',day:'2-digit',month:'2-digit'}),clock=dt.toLocaleTimeString('pt-BR',{hour:'2-digit',minute:'2-digit'}),key=block.source+'|'+block.at,closed=txtCollapsedBlocks.has(key),label=block.source==='MAPA'?'COMERCIAL':(dt.getHours()<6?'MADRUGADA 87':'GRADE MUSICAL'),editable=Date.parse(block.at)>Date.now()&&!block.disabled&&!block.removed&&!block.conflict;
   html+=`<section class="planned-block block-kind-${esc(block.kind)}" data-plan-key="${esc(key)}" title="${esc(block.file)}"><div class="planned-block-head"><button type="button" class="planned-fold" data-plan-collapse="${bi}" aria-expanded="${!closed}" title="Expandir ou recolher horário">${closed?'▸':'▾'}</button><div class="planned-time"><strong>${esc(clock)}</strong><small>${esc(date)}</small></div><div class="queue-info"><strong>${esc(label)} · ${esc(clock)}</strong><small>${block.hardStart?'! ENTRADA NO HORÁRIO EXATO · ':'Execução em sequência · '}${block.playIndices?.length??block.trackIds.length} na execução · ${block.discardedCount?block.discardedCount+' descartado(s) · ':''}${block.limitMinutes?'meta '+block.limitMinutes+' min · ':''}${esc(block.source)} TXT${block.temporary?' · AJUSTE SALVO NA AUTOMAÇÃO':block.conflict?' · CONFLITO COM CATARINA GRADE/MAPA':''}</small><small>Áudio estimado: ${block.unknownDurations?'≥ ':''}${timerText(block.plannedSeconds||0)}${block.unknownDurations?' · '+block.unknownDurations+' duração(ões) sendo identificada(s)':''}</small></div><span class="planned-badge">${block.conflict?'⚠ CONFLITO':block.temporary?'SALVO':block.hardStart?'HORA FIXA':'NA SEQUÊNCIA'}</span><button type="button" class="planned-edit" data-plan-edit="${bi}" ${!editable?'disabled title="Horário indisponível para edição"':'title="Editar, mover e remover códigos deste horário"'}>✎ Editar</button></div>`;
   if(!closed){
    block.trackIds.forEach((ref,i)=>{const picked=block.chosenTrackIds?.[i],t=entryTrack({trackId:ref,selectedTrackId:picked}),unavailable=(ref.startsWith('@PASTA:')||ref.startsWith('@COMGRUPO:')||ref==='@MUSICA'||ref==='@VINHETA')&&!picked,missing=t?.kind==='missing'||unavailable,discarded=Array.isArray(block.playIndices)&&!block.playIndices.includes(i),code=block.codes?.[i]||(ref.startsWith('@VAZIO:')?'VAZIO':t?.code||'');
     const previewable=!missing&&!discarded&&!block.disabled&&!block.removed&&!!t?.id&&!String(t.id).startsWith('@')&&t.kind!=='reading'&&t.kind!=='pause'&&!!track(t.id)?.path;
     html+=`<div class="planned-code-row ${missing?'planned-code-missing':''} ${discarded?'planned-code-discarded':''}" data-plan-row="${bi}" data-plan-position="${i}" ${editable?'draggable="true" title="Arraste para mudar a ordem deste horário futuro"':''}><span class="planned-code-num">${String(i+1).padStart(2,'0')}</span><span class="kind-dot kind-${esc(missing?'missing':t?.kind)}"></span><div class="queue-info"><strong>${esc(unavailable?'SEM ÁUDIO DISPONÍVEL PARA · '+code:codedTitle(t))}</strong><small>${esc(code)}${discarded?' · DESCARTADO PELO LIMITE':picked?' · ÁUDIO JÁ ESCOLHIDO':missing?' · ÁUDIO PENDENTE':''}</small></div><span class="queue-duration">${missing?'⚠':duration(trackDuration(t))}</span>${previewable?`<button type="button" class="queue-cue-button planned-cue-button" data-plan-cue="${bi}:${i}" title="Ouvir este áudio na saída PRÉ-ESCUTA, sem alterar o AR">◖ Ouvir</button>`:`<button type="button" class="queue-cue-button planned-cue-button" disabled title="${esc(discarded?'Fora da execução':missing?'Áudio ainda não definido':block.disabled||block.removed?'Bloco desativado':'Pré-escuta indisponível para comando dinâmico')}">◖ Ouvir</button>`}<button type="button" class="planned-row-edit" data-plan-edit="${bi}" ${!editable?'disabled title="Horário indisponível para edição"':'title="Editar os itens deste horário"'}>✎</button>${editable?`<button type="button" class="planned-row-remove" data-plan-remove-item="${bi}:${i}" title="Remover apenas da grade da Automação; TXT original preservado" aria-label="Remover áudio deste horário futuro">×</button>`:''}</div>`;
    });
   }
   html+='</section>';
  });
  for(const warning of txtPlanWindow.warnings||[])html+=`<div class="planned-warning">⚠ ${esc(warning)}</div>`;
 }
 if(!displayQueue.length&&!current&&!state.pauseHold)html+='<div class="empty-state"><strong>Sua fila está livre.</strong>Adicione áudios ou comandos para programar.<br><button data-view="library">Abrir acervo →</button></div>';
 const futureNodes=reuseFuture?document.createDocumentFragment():null;
 if(futureNodes){let node=oldFutureHead;while(node){const next=node.nextElementSibling;futureNodes.append(node);node=next}}
 const scrollPending=queueScrollFrame!==0;cancelAnimationFrame(queueScrollFrame);queueScrollFrame=0;programmaticScrollUntil=Date.now()+300;box.innerHTML=html;if(futureNodes)box.append(futureNodes);lastFutureDOMKey=futureDOMKey;box.classList.toggle('queue-has-current',!!current||!!state.pauseHold||engine.mode==='held');box.style.setProperty('--queue-leading-space','12px');if(!current&&!state.pauseHold&&engine.mode!=='held')queueTrailingSpace=26;box.style.setProperty('--queue-trailing-space',queueTrailingSpace+'px');const entryChanged=entryKey!==lastProgramEntry,historyChanged=lastPlayedEntry!==(records.at(-1)?.entryId||'');lastProgramEntry=entryKey;lastPlayedEntry=records.at(-1)?.entryId||'';if(queueCenterDelay()>=0&&!queueCalendarInspecting&&!browsePlayed&&(entryChanged||historyChanged||scrollPending)){
  queueScrollFrame=requestAnimationFrame(()=>{queueScrollFrame=0;scrollToProgram(entryChanged)});
 }else if(!queueScrollRestoring){
  box.scrollTop=oldScroll;
  if(scrollAnchor){
   const same=[...box.querySelectorAll('.queue-item[data-entry],.current-program-item[data-playing-entry]')].find(row=>(row.dataset.entry||row.dataset.playingEntry)===scrollAnchor.id);
   if(same)box.scrollTop+=same.getBoundingClientRect().top-box.getBoundingClientRect().top-scrollAnchor.offset;
  }
 }
 // No modo "Só na troca", voltar ao ar depois do próximo áudio começar.
 // O retorno é agendado após montar a nova faixa, sem disputar a
 // restauração de posição dos blocos que o operador estava consultando.
 if(shouldCenterOnTrackChange(entryChanged,current,engine.mode)){
  queueScrollFrame=requestAnimationFrame(()=>{queueScrollFrame=0;scrollToProgram(true,true)});
 }
 window.catarinaCalendarAfterRender?.();
 updateQueueSelectionStatus();metadataProbe?.schedule();
}
class DurationProbe {
 constructor(){this.todo=[];this.running=false;this.seen=new Set();this.cache=new Map();this.pending=[];this.savedSinceRefresh=0}
 schedule(){
  if(!state)return;
  for(const t of state.tracks)if(this.cache.has(t.id)&&!t.duration)t.duration=this.cache.get(t.id);
  const register=id=>{const t=track(id);if(t&&!t.duration&&!this.seen.has(id)){this.seen.add(id);this.todo.push(id)}};
  // First measure the live queue, then music and commercials in the next 24h.
  // The 48/72h consultation uses the same background queue (no PCM preload).
  for(const en of state.queue.slice(0,60))register(en.selectedTrackId||en.trackId);
  let registered=0;
  for(const block of txtPlanWindow.blocks||[]){
   if(block.disabled||block.removed)continue;
   for(let i=0;i<block.trackIds.length;i++){
    if(Array.isArray(block.playIndices)&&!block.playIndices.includes(i))continue;
    const id=block.chosenTrackIds?.[i]||block.trackIds[i];
    const t=track(id);
    if(t&&!t.duration&&!this.seen.has(id)){
     register(id);
     if(++registered>=600)break;
    }
   }
   if(registered>=600)break;
  }
  if(!this.running&&this.todo.length)this.work();
 }
 async metadata(id){return new Promise(resolve=>{const audio=new Audio();let closed=false;const close=v=>{if(closed)return;closed=true;clearTimeout(timer);audio.removeAttribute('src');audio.load();resolve(v)};const timer=setTimeout(()=>close(0),8000);audio.preload='metadata';audio.onloadedmetadata=()=>close(Number.isFinite(audio.duration)?audio.duration:0);audio.onerror=()=>close(0);audio.src='/api/media/'+encodeURIComponent(id)})}
 async work(){
  this.running=true;
  try{
   while(this.todo.length){
    const batch=this.todo.splice(0,2);
    await Promise.all(batch.map(async id=>{const seconds=await this.metadata(id);if(seconds>0){this.cache.set(id,seconds);const t=track(id);if(t)t.duration=seconds;this.pending.push({id,duration:seconds})}}));
    if(this.pending.length>=8||!this.todo.length){
     const items=this.pending.splice(0,100);
     if(items.length){
      try{
       await api('durations',{items});
       // Avoid reparsing all daily TXT files after every tiny batch.
       this.savedSinceRefresh+=items.length;
       if(this.savedSinceRefresh>=24||!this.todo.length){
        this.savedSinceRefresh=0;
        await refreshPlanWindow();
       }
      }catch(e){toast('Durações não salvas: '+e.message,true)}
     }
    }
   }
  }finally{this.running=false}
 }
}
let metadataProbe=null;
document.addEventListener('scroll',e=>{if(e.target.id==='queue'&&Date.now()>programmaticScrollUntil){browsePlayed=true}},true);
document.addEventListener('click',e=>{if(e.target.closest('#backToCurrent'))scrollToProgram(true,true)});
document.addEventListener('change',e=>{if(e.target.id==='queueCenterDelay')setQueueCenterDelay(e.target.value)});
if(document.getElementById('queueCenterDelay')){
 const control=document.getElementById('queueCenterDelay');
 control.add(new Option('DESATIVADO · edição manual','-1'),0);
 control.value=String(queueCenterDelay());
}
document.addEventListener('click',e=>{if(!e.target.closest('#studioPlanJump'))return;const box=$('queue'),anchor=box?.querySelector('.planned-heading');if(!anchor){toast('Nenhum bloco TXT carregado.',true);return}cancelAnimationFrame(queueScrollFrame);queueScrollFrame=0;browsePlayed=true;queueAutoCenterArmed=queueCenterDelay()>0;queueLastUserBrowse=Date.now();programmaticScrollUntil=0;box.scrollTop+=anchor.getBoundingClientRect().top-box.getBoundingClientRect().top-12});

for(const type of ['wheel','touchstart','pointerdown','keydown'])document.addEventListener(type,e=>{if(e.target.closest?.('#queue')){cancelAnimationFrame(queueScrollFrame);queueScrollFrame=0;programmaticScrollUntil=0;browsePlayed=true;queueAutoCenterArmed=true;queueLastUserBrowse=Date.now()}},{capture:true,passive:true});

// Um arraste ainda em execução nunca deve ser interrompido pelo retorno.
document.addEventListener('dragstart',e=>{if(e.target.closest?.('#queue'))queueDragInProgress=true},true);
for(const type of ['dragend','drop'])document.addEventListener(type,()=>{if(queueDragInProgress){queueDragInProgress=false;queueLastUserBrowse=Date.now()}},true);
