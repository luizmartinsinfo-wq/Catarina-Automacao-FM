'use strict';
const SPEECH_EXAMPLES={hora:'{{hora}}',tempo:'Em São João do Sul, {{temperatura}}, com {{condicao}}. A mínima prevista para hoje é {{minima}}, e a máxima é {{maxima}}.',noticia:'{{noticia}}',texto:'Você está na Rádio Catarina FM. {{hora}}'};
let voiceRulesDraft=[],voiceTimetableDirty=false;
function speechCommandTrack(ref){const c=state?.speechCommands?.find(c=>'@TTS:'+c.id===ref);return c?{id:ref,code:c.code,title:c.name,kind:c.deliveryMode==='text'?'reading':c.type==='noticia'?'news':'voice',artist:'Comando TTS · '+(c.deliveryMode==='manual'?'manual':c.deliveryMode==='text'?'leitura ao vivo':c.presetId?'voz fixa':'locutor do horário')}:null}
function speechCommandTracks(){return (state?.speechCommands||[]).map(c=>speechCommandTrack('@TTS:'+c.id))}
function speechEntryTrack(en){const t=speechCommandTrack(en?.trackId);if(!t)return null;const audio=track(en.speech?.trackId);return {...t,duration:audio?.duration||0}}
function speechPresetOptions(empty){return `<option value="">${esc(empty)}</option>`+(state?.ttsPresets||[]).map(p=>`<option value="${esc(p.id)}">${esc(p.name)} · ${esc(p.voice)} (${esc(providerName(p.provider))})</option>`).join('')}
function commandVoiceLabel(c){if(c.deliveryMode==='text')return 'Texto para leitura ao vivo';const p=state.ttsPresets.find(p=>p.id===c.presetId);return (p?'Voz fixa · '+p.voice+' · '+p.name:'Locutor definido por horário')+(c.deliveryMode==='manual'?' · gerar manualmente':' · gerar automaticamente')}
function speechCommandDeliveryUI(){
 if($('speechCommandDelivery'))return;
 const label=document.createElement('label');label.innerHTML='Como executar este comando<select id="speechCommandDelivery"><option value="auto">Gerar TTS automaticamente</option><option value="manual">Gerar TTS quando eu clicar</option><option value="text">Somente texto · abrir para leitura ao vivo</option></select><small>É uma escolha de cada comando. O modo manual não bloqueia a grade se você ainda não gerou a voz.</small>';
 $('speechCommandType').closest('.form-row').after(label);
}
function renderSpeechCommands(){ensureSpeechAheadChoice();
 if(!state||!$('speechCommandCards'))return;const list=state.speechCommands||[];
 $('speechCommandCount').textContent=list.length;
 $('speechCommandShelf').innerHTML=list.slice(0,12).map(c=>`<button draggable="true" data-drag-command="${esc('@TTS:'+c.id)}" data-speech-add="${esc(c.id)}" title="${esc(commandVoiceLabel(c))} · 2 cliques para inserir após a seleção ou arraste para a fila"><b>≋ ${esc(c.code)}</b><small>${esc(c.name)}</small><i>＋</i></button>`).join('')+(list.length>12?'<small>Todos os comandos e prompts também ficam na aba Prompts de TTS.</small>':'');
 $('speechCommandCards').innerHTML=list.map(c=>`<article class="speech-command-card"><div class="speech-command-title" draggable="true" data-drag-command="${esc('@TTS:'+c.id)}"><code>${esc(c.code)}</code><h3>${esc(c.name)}</h3><small>${esc(commandVoiceLabel(c))}</small></div><p>${esc(c.text)}</p><div class="speech-command-actions"><button data-speech-add="${esc(c.id)}">＋ Inserir comando</button><button data-speech-edit="${esc(c.id)}">Editar</button><button data-speech-preview="${esc(c.id)}">Ver texto / voz</button>${c.deliveryMode==='text'?'':`<button data-speech-generate="${esc(c.id)}">Gerar áudio</button>`}<button data-speech-schedule="${esc(c.id)}">Agendar</button><button class="danger" data-speech-remove="${esc(c.id)}">Excluir</button></div></article>`).join('')||'<div class="empty-state">Crie seu primeiro comando de locução.</div>';
 const cfg=state.speechAutomation||{rules:[]},p=state.ttsPresets.find(p=>p.id===cfg.defaultPresetId);$('speechVoiceSummary').textContent=p?' · '+p.voice+' · '+cfg.rules.length+' faixa(s)':' · configure o locutor';
 if(!voiceTimetableDirty){$('speechDefaultPreset').innerHTML=speechPresetOptions('Escolha a instrução e a voz padrão…');$('speechDefaultPreset').value=cfg.defaultPresetId||'';voiceRulesDraft=structuredClone(cfg.rules||[]);renderSpeechVoiceRules();if(!p)$('speechTimetable').open=true}
}
function collectSpeechVoiceRules(){
 voiceRulesDraft=[...$('speechVoiceRules').querySelectorAll('[data-voice-rule]')].map(el=>({id:el.dataset.voiceRule,name:el.querySelector('[data-rule-name]').value,from:el.querySelector('[data-rule-from]').value,until:el.querySelector('[data-rule-until]').value,presetId:el.querySelector('[data-rule-preset]').value,days:[...el.querySelectorAll('[data-rule-day]:checked')].map(n=>Number(n.value))}));return voiceRulesDraft;
}
function renderSpeechVoiceRules(){
 $('speechVoiceRules').innerHTML=voiceRulesDraft.map(r=>`<fieldset class="speech-voice-rule" data-voice-rule="${esc(r.id)}"><legend>Faixa de locutor</legend><div class="speech-rule-fields"><label>Programa / faixa<input data-rule-name value="${esc(r.name)}" maxlength="120" required placeholder="Manhã Catarina"></label><label>Das<input data-rule-from type="time" value="${esc(r.from)}" required></label><label>Até<input data-rule-until type="time" value="${esc(r.until)}" required></label><label>Voz e instrução<select data-rule-preset required>${speechPresetOptions('Selecione…')}</select></label><button type="button" data-remove-voice-rule="${esc(r.id)}" class="danger" aria-label="Remover faixa">×</button></div><div class="days">${dayNames.map((n,d)=>`<label><input type="checkbox" data-rule-day value="${d}" ${r.days.includes(d)?'checked':''}>${n}</label>`).join('')}</div></fieldset>`).join('');for(const r of voiceRulesDraft)$('speechVoiceRules').querySelector(`[data-voice-rule="${CSS.escape(r.id)}"] [data-rule-preset]`).value=r.presetId;
}
function speechNewsVisibility(){const need=$('speechCommandType').value==='noticia'||$('speechCommandText').value.includes('{{noticia}}');$('speechNewsFields').hidden=!need;const rss=$('speechNewsMode').value==='rss';$('speechNewsManualLabel').hidden=rss;$('speechNewsRSSFields').hidden=!rss}
function openSpeechCommand(id=''){
 speechCommandDeliveryUI();
 const c=state.speechCommands.find(c=>c.id===id);$('speechCommandID').value=c?.id||'';$('speechCommandName').value=c?.name||'';$('speechCommandCode').value=c?.code||'';$('speechCommandType').value=c?.type||'hora';$('speechCommandText').value=c?.text||SPEECH_EXAMPLES.hora;
	$('speechCommandCode').required=false;$('speechCommandCode').placeholder='Código automático · ou personalize';
 $('speechCommandDelivery').value=c?.deliveryMode||'auto';
 $('speechCommandPreset').innerHTML=speechPresetOptions('Usar o locutor definido para o horário');$('speechCommandPreset').value=c?.presetId||'';$('speechCommandBed').innerHTML=bedOptions(true);$('speechCommandBed').value=c?.bedId||'';
 $('speechNewsMode').value=c?.newsMode||'manual';$('speechNewsText').value=c?.newsText||'';$('speechNewsURL').value=c?.feedUrl||'';$('speechNewsSource').value=c?.sourceName||'';$('speechNewsMaxAge').value=c?.maxAgeHours||24;speechNewsVisibility();$('speechCommandDialogTitle').textContent=c?'Editar comando de locução':'Criar comando de locução';$('speechCommandDialog').showModal();
}
async function previewSavedSpeech(id){
 const result=await api('speech-command/preview',{id});$('speechCommandResult').hidden=false;$('speechCommandResult').innerHTML=`<div class="speech-script-preview"><span class="eyebrow">TEXTO PREENCHIDO · SEM GERAR ÁUDIO</span><h3>${result.voice?esc(result.voice)+' · '+esc(result.presetName):'Texto para leitura ao vivo'}</h3><p>${esc(result.text)}</p>${result.source?`<small>${esc(result.source)}</small>`:''}<small>Dados consultados agora. O comando prepara os dados novamente para a execução.</small></div>`;$('speechCommandResult').scrollIntoView({block:'nearest'});
}
async function generateSavedSpeech(id){
 const result=await api('speech-command/generate',{id});await refresh();const t=result.track;$('speechCommandResult').hidden=false;$('speechCommandResult').innerHTML=`<div class="speech-script-preview"><span class="eyebrow">ÁUDIO FIXO SALVO NO ACERVO</span><h3>${esc(t.title)}</h3><p>${esc(result.text)}</p><div class="inline"><button data-preview="${esc(t.id)}">▶ Pré-escuta</button><button data-add="${esc(t.id)}">＋ Áudio fixo na fila</button><a class="button" href="/api/media/${encodeURIComponent(t.id)}?download=1" download>↓ Baixar áudio</a></div><small>${esc(result.note)}</small></div>`;$('speechCommandResult').scrollIntoView({block:'nearest'});toast('Locução gerada com nome e salva no acervo.');
}
function speechAheadSeconds(){
 let minutes=8;
 try{minutes=Number(localStorage.getItem('catarina_tts_ahead_minutes')||8)}catch{}
 return Math.max(2,Math.min(10,Number.isFinite(minutes)?minutes:8))*60;
}
function ensureSpeechAheadChoice(){
 const parent=document.querySelector('.smart-program-panel');
 if(!parent||document.getElementById('speechAheadMinutes'))return;
 const label=document.createElement('label');label.className='tts-ahead-setting';
 label.innerHTML='Preparação antecipada dos TTS <select id="speechAheadMinutes" aria-label="Antecedência da geração TTS"><option value="2">2 minutos</option><option value="5">5 minutos</option><option value="8">8 minutos</option><option value="10">10 minutos</option></select><small>Os TTS fixos são preparados em sequência; hora exata, música, notícias e previsão ficam mais perto da reprodução para manter os dados corretos.</small>';
 parent.querySelector('.smart-program-builder')?.after(label);
 document.getElementById('speechAheadMinutes').value=String(speechAheadSeconds()/60);
}
document.addEventListener('change',event=>{
 if(event.target.id==='speechAheadMinutes'){
  try{localStorage.setItem('catarina_tts_ahead_minutes',event.target.value)}catch{}
  toast('Antecedência dos TTS ajustada para '+event.target.value+' minutos.');
 }
});

function speechPreparationFacts(en){
 const script=state.smartScripts?.find(s=>'@SMART:'+s.id===en.trackId);
 const tts=state.speechCommands?.find(c=>'@TTS:'+c.id===en.trackId);
 const words=script?.text||tts?.text||'';
 return {
  needsMinute:words.includes('{{hora}}')||(script?.mode==='prompt'&&/hor[aá]rio|hora atual|horas são|diga a hora/i.test(words)),
  needsFresh:!!script?.searchWeb||/{{(?:noticia|temperatura|minima|maxima|condicao)}}/.test(words)||/not[ií]cia|manchete|previs[aã]o|clima/i.test(words),
  needsDate:words.includes('{{data}}'),
  needsMusic:/{{(?:ultimas_musicas|proxima_musica|artista|musica|curiosidade_musical|ano_lancamento)}}/.test(words)
 };
}
class SpeechQueuePreparation {
 constructor(){this.busy=false;this.statuses=new Map();this.retry=new Map();this.justAdded=[]}
 hasReadyAudio(en,at=new Date()){
  const p=en?.speech;if(!p||!(new Date(p.validUntil)>at))return false;
  return queueSpeechDelivery(en.trackId)==='text'?!!p.text:!!track(p.trackId);
 }
 status(en){
  if(!en.trackId?.startsWith('@TTS:')&&!en.trackId?.startsWith('@SMART:'))return '';
  const mode=queueSpeechDelivery(en.trackId),s=this.statuses.get(en.id);
  if(s?.type==='preparing')return mode==='text'?'PREPARANDO TEXTO…':'GERANDO…';
  if(this.hasReadyAudio(en)){const t=track(en.speech.trackId);return mode==='text'?'TEXTO PRONTO':'ÁUDIO PRONTO'+(t?.speech?.voice?' · '+t.speech.voice:'')}
  if(s?.type==='error')return 'FALHA · TENTAR NOVAMENTE';
  return mode==='text'?'LEITURA AO VIVO':mode==='manual'?'GERAR MANUALMENTE':'GERAR AUTOMATICAMENTE';
 }
 // A manually inserted, time-independent speech item starts rendering at once.
 // Live weather/news, date and minute-of-day still wait for their freshness
 // window, otherwise they could announce facts from hours before playout.
 enqueueAdded(entries){
  for(const en of entries||[]){
   if(!en?.id||!/^@(TTS|SMART):/.test(en.trackId)||queueSpeechDelivery(en.trackId)!=='auto')continue;
   const facts=speechPreparationFacts(en);
   if(facts.needsMinute||facts.needsFresh||facts.needsDate||this.hasReadyAudio(en))continue;
   if(!this.justAdded.includes(en.id))this.justAdded.push(en.id);
  }
  if(this.justAdded.length){renderQueue();queueMicrotask(()=>{void this.pump().catch(e=>toast(e.message,true))})}
 }
 async prepare(entryId,at=new Date(),manual=false){
  if(this.busy){if(manual)toast('Uma locução já está em preparação. Aguarde.');return}
  this.busy=true;this.statuses.set(entryId,{type:'preparing'});renderQueue();
  try{
   await api('speech-command/prepare',{entryId,at:at.toISOString()});
   this.statuses.delete(entryId);this.retry.set(entryId,Date.now()+10000);
   await refresh();
   if(manual)toast(queueSpeechDelivery(state.queue?.find(e=>e.id===entryId)?.trackId)==='text'?'Texto preparado para leitura ao vivo.':'Áudio preparado. O comando permanece na sua posição da fila.');
  }catch(e){
   this.statuses.set(entryId,{type:'error',message:e.message});this.retry.set(entryId,Date.now()+30000);
   if(manual)toast(e.message,true);
   renderQueue();
  }finally{this.busy=false}
 }
 async pump(){
  if(!state||!leaseReady||this.busy)return;
  // Process live manual additions before the normal time-window queue. The
  // saved Entry.Speech track is the deduplication key, even after UI refresh.
  while(this.justAdded.length){
   const id=this.justAdded.shift(),en=state.queue?.find(q=>q.id===id);
   if(!en||queueSpeechDelivery(en.trackId)!=='auto'||this.hasReadyAudio(en))continue;
   const facts=speechPreparationFacts(en);
   if(facts.needsMinute||facts.needsFresh||facts.needsDate)continue;
   if((this.retry.get(id)||0)>Date.now())continue;
   await this.prepare(id,new Date());
   return;
  }
  if(engine.busy||!engine.automatic||engine.mode!=='playing'||state.pauseHold)return;
  const line=queueTimeline(engine,state);if(line.looping)return;
  for(const row of line.rows){
   if(!row.entry.trackId.startsWith('@TTS:')&&!row.entry.trackId.startsWith('@SMART:'))continue;
   if(queueSpeechDelivery(row.entry.trackId)==='manual')continue;
   if(row.blocked||row.manual||row.missing)break;
   const facts=speechPreparationFacts(row.entry);
   const ahead=facts.needsMinute?75:facts.needsFresh?150:facts.needsDate?210:facts.needsMusic?210:speechAheadSeconds();
   if(row.seconds>ahead)continue;
   if((this.retry.get(row.entry.id)||0)>Date.now())continue;
   const at=new Date(Date.now()+Math.max(0,row.seconds)*1000);
   if(this.hasReadyAudio(row.entry,at)&&(!facts.needsMinute||Math.floor(new Date(row.entry.speech.forTime).getTime()/60000)===Math.floor(at.getTime()/60000)))continue;
   await this.prepare(row.entry.id,at);
   return;
  }
 }
}
const speechQueue=new SpeechQueuePreparation();
window.catarinaSpeechQueue=speechQueue;
document.addEventListener('input',e=>{if(e.target.closest('#speechVoiceForm'))voiceTimetableDirty=true;if(e.target.id==='speechCommandText')speechNewsVisibility()});
document.addEventListener('change',e=>{if(e.target.closest('#speechVoiceForm'))voiceTimetableDirty=true;if(e.target.id==='speechNewsMode')speechNewsVisibility();if(e.target.id==='speechCommandType'){$('speechCommandText').value=SPEECH_EXAMPLES[e.target.value];speechNewsVisibility()}});
document.addEventListener('click',async e=>{
 const b=e.target.closest('button');if(!b)return;try{
  if(b.id==='manageSpeechCommands'){await showView('voices');$('speechCommandsPanel').scrollIntoView({block:'start'});return}
  if(b.id==='newSpeechCommand'){openSpeechCommand();return}
  if(b.dataset.speechEdit){openSpeechCommand(b.dataset.speechEdit);return}
  if(b.dataset.speechAdd){if(b.closest('#studioCommandsPane')||e.detail>1)return;if(Date.now()-(window.lastAudioDropAt||0)<400)return;await insertQueueReferences(['@TTS:'+b.dataset.speechAdd]);toast('Comando TTS inserido na programação.');return}
  if(b.dataset.speechSchedule){openSchedule();$('scheduleName').value=state.speechCommands.find(c=>c.id===b.dataset.speechSchedule).name;blockTracks=['@TTS:'+b.dataset.speechSchedule];renderBlock();return}
  if(b.dataset.speechPreview){await busy(b,()=>previewSavedSpeech(b.dataset.speechPreview));return}
  if(b.dataset.speechGenerate){await busy(b,()=>generateSavedSpeech(b.dataset.speechGenerate));return}
  if(b.dataset.speechRemove){if(await appConfirm('Excluir este comando de locução? Os áudios já gerados ficam no acervo.',{title:'Excluir comando TTS',danger:true,confirmLabel:'Excluir'}))await change('speech-command',{command:{id:b.dataset.speechRemove},remove:true});return}
  if(b.dataset.speechPrepare){await speechQueue.prepare(b.dataset.speechPrepare,new Date(),true);return}
  if(b.id==='addSpeechVoiceRule'){collectSpeechVoiceRules();voiceRulesDraft.push({id:crypto.randomUUID(),name:'',from:'06:00',until:'12:00',days:[0,1,2,3,4,5,6],presetId:''});voiceTimetableDirty=true;renderSpeechVoiceRules();return}
  if(b.dataset.removeVoiceRule){collectSpeechVoiceRules();voiceRulesDraft=voiceRulesDraft.filter(r=>r.id!==b.dataset.removeVoiceRule);voiceTimetableDirty=true;renderSpeechVoiceRules();return}
 }catch(e){toast(e.message,true)}
});
document.addEventListener('submit',async e=>{
 if(e.target.id==='speechCommandForm'){e.preventDefault();await busy(e.submitter,async()=>{await change('speech-command',{command:{id:$('speechCommandID').value,name:$('speechCommandName').value,code:$('speechCommandCode').value,type:$('speechCommandType').value,deliveryMode:$('speechCommandDelivery').value,text:$('speechCommandText').value,presetId:$('speechCommandPreset').value,bedId:$('speechCommandBed').value,newsMode:$('speechNewsMode').value,newsText:$('speechNewsText').value,feedUrl:$('speechNewsURL').value,sourceName:$('speechNewsSource').value,maxAgeHours:Number($('speechNewsMaxAge').value)||24}});$('speechCommandDialog').close();speechQueue.retry.clear();toast('Comando salvo para arrastar, inserir ou agendar.');})}
 if(e.target.id==='speechVoiceForm'){e.preventDefault();await busy(e.submitter,async()=>{await api('speech-automation',{defaultPresetId:$('speechDefaultPreset').value,rules:collectSpeechVoiceRules()});voiceTimetableDirty=false;speechQueue.retry.clear();await refresh();toast('Voz padrão e horários dos locutores salvos.');})}
});
