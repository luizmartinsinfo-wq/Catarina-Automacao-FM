'use strict';
let txtPlanWindow={blocks:[],warnings:[],sources:[],hours:24},txtPlanWindowBusy=false;
let lastPlanWindowPaint='';
function planWindowPaintSignature(windowData){
 // "from" and "until" advance every minute even when the same GRADE/MAPA
 // is visible. Redrawing the entire queue on every routine TXT poll broke
 // the operator's mouse-wheel position while reading future blocks.
 return JSON.stringify({
  hours:windowData?.hours,
  blocks:windowData?.blocks||[],
  warnings:windowData?.warnings||[],
  sources:windowData?.sources||[]
 });
}
let txtNextCheckAt=Date.now()+5000,txtCheckedAt='',txtChecks=0;
function txtCountdown(){
 const el=$('txtRefreshCountdown');if(!el)return;
 const secs=Math.max(0,Math.ceil((txtNextCheckAt-Date.now())/1000));
 el.textContent=`↻ TXT em ${secs} s${txtCheckedAt?' · última leitura '+new Date(txtCheckedAt).toLocaleTimeString('pt-BR',{hour:'2-digit',minute:'2-digit',second:'2-digit'}):''}${txtChecks?' · '+txtChecks+' verificações':''}`;
}
function handleTXTWatch(watch){
 if(!watch)return;
 if(watch.nextCheckAt)txtNextCheckAt=new Date(watch.nextCheckAt).getTime();
 if(watch.checkedAt)txtCheckedAt=watch.checkedAt;
 if(watch.checkCount)txtChecks=watch.checkCount;
 txtCountdown();
 if(watch.changed?.length)toast('TXT atualizado no computador: '+watch.changed.join(', ')+(watch.replaced?' · '+watch.replaced+' bloco(s) ajustado(s) na fila':''));
}
async function refreshPlanWindow(){
 if(txtPlanWindowBusy)return;
 txtPlanWindowBusy=true;
 try{
  const response=await api('plan-window');
  const nextPaint=planWindowPaintSignature(response);
  const windowChanged=nextPaint!==lastPlanWindowPaint;
  txtPlanWindow=response;
  lastPlanWindowPaint=nextPaint;
  const s=state?.settings||{},summary=$('txtWindowSummary');
  if(summary){
   const sources=txtPlanWindow.sources||[],active=[s.textPlanEnabled&&'GRADE',s.mapPlanEnabled&&'MAPA'].filter(Boolean).join(' + '),count=sources.reduce((n,x)=>n+(x.total||0),0),queued=sources.reduce((n,x)=>n+(x.inQueue||0),0);
   const labels=sources.map(x=>`${x.source} ${x.day}: ${x.error?'ERRO · '+x.error:(x.total||0)+' horários · '+(x.inQueue||0)+' na fila · '+(x.remaining||0)+' futuros'}`);
   summary.textContent=active?`${active} · ${count} horários TXT lidos · ${queued} na fila · ${txtPlanWindow.blocks.length} bloco(s) futuros (${txtPlanWindow.hours}h)${txtPlanWindow.warnings.length?' · ⚠':''}`:'GRADE / MAPA desativados · Configure em Roteiros e grade';
   summary.title=labels.concat(txtPlanWindow.warnings||[]).join('\n')||'Blocos comuns seguem em sequência; somente !HH:MM obriga o horário exato.';
   summary.classList.toggle('txt-window-error',!!txtPlanWindow.warnings.length);
  }
  // Time counters still update in place; rebuild rows only when the visible
  // programming actually changed. No list replacement under the DJ's mouse.
  if(state&&windowChanged)renderQueue();
 }catch(error){if($('txtWindowSummary')){$('txtWindowSummary').textContent='Falha ao ler TXT: '+error.message;$('txtWindowSummary').classList.add('txt-window-error')}}
 finally{txtPlanWindowBusy=false}
}
const COMMANDS={ '@PAUSA':{id:'@PAUSA',code:'PAUSA',title:'PAUSA — aguardar PLAY',kind:'pause'},'@HC':{id:'@HC',code:'HC',title:'Hora certa automática',kind:'voice',artist:'Relógio do computador'},'@MUSICA':{id:'@MUSICA',code:'MUSICA',title:'Música automática',kind:'music'},'@VINHETA':{id:'@VINHETA',code:'VINHETA',title:'Vinheta automática',kind:'jingle'},'@REFRAO':{id:'@REFRAO',code:'REFRAO',title:'Refrão da próxima música',kind:'jingle',artist:'Trecho configurado em Refrões'}};
function pendingTXTTrack(ref){
 if(ref.startsWith('@VAZIO:'))return {id:ref,kind:'missing',code:'VAZIO',title:'BLOCO VAZIO · '+ref.slice(7)+' · aguardando programação'};
 if(!ref.startsWith('@PENDENTE:'))return null;
 const code=ref.slice(10),found=(state?.tracks||[]).find(t=>(t.code||'').toUpperCase()===code);
 if(found)return found;
 const speech=(state?.speechCommands||[]).find(c=>c.code===code),script=(state?.smartScripts||[]).find(s=>s.code===code),folder=(state?.audioFolders||[]).find(f=>f.code===code);
 if(speech)return speechCommandTrack('@TTS:'+speech.id);
 if(script)return smartCommandTrack('@SMART:'+script.id);
 if(folder)return folderTrack('@PASTA:'+folder.id);
 const reading=(state?.readings||[]).find(item=>item.code===code);
 if(reading&&typeof readingTrack==='function')return readingTrack('@LEITURA:'+reading.code);
 return {id:ref,code,kind:'missing',title:'ARQUIVO NÃO ENCONTRADO · '+code,artist:'Código ainda não cadastrado'};
}
function entryTrack(entry){return entry?(track(entry.selectedTrackId)||track(entry.trackId)||(typeof readingTrack==='function'&&(readingTrack(entry.selectedTrackId)||readingTrack(entry.trackId)))||speechEntryTrack(entry)||smartEntryTrack(entry)||COMMANDS[entry.trackId]||folderTrack(entry.trackId)||pendingTXTTrack(entry.trackId)):null}
// Padroniza somente a exibição. O arquivo original e o cadastro permanecem intactos.
function musicDisplayName(t){
 if(!t)return '';
 const title=String(t.title||'').trim();if(t.kind!=='music')return title;
 const parts=title.match(/^(.+?)\s+[-–—]\s+(.+)$/u);
 const artist=(parts?parts[1]:t.artist||'').trim(),song=(parts?parts[2]:title).trim();
 return artist?artist.toLocaleUpperCase('pt-BR')+' - '+song.toLocaleLowerCase('pt-BR'):title;
}
function codedTitle(t){return t?musicDisplayName(t):'Áudio ausente'}
class VoiceBed {
 constructor(engine){this.engine=engine;this.owner='';this.paused=false}
 cancel(){this.owner='';this.paused=false}
 async start(deck){
  const e=this.engine,t=deck.track,s=state.settings,ownerID=deck.entry.id;if(!t||!(t.kind==='voice'||(s.voiceBedNews&&t.kind==='news'))||t.bedId==='none')return;
  const automatic=t.artist==='LOCUCOES',folderBed=automatic?(state.tracks||[]).find(x=>x.kind==='bed'&&x.artist==='TRILHAS_LOCUCAO'):null;
  if(!s.voiceBedEnabled&&!t.bedId&&!folderBed)return;
  const chosen=t.bedId||s.voiceBedId;let bed=track(chosen)||folderBed;if(chosen?.startsWith('@PASTA:')){const folder=(state.audioFolders||[]).find(f=>'@PASTA:'+f.id===chosen);const root=folder?.path?.replace(/[\\/]+$/,'').toLowerCase();const inFolder=(state.tracks||[]).filter(item=>item.kind==='bed'&&root&&(item.path||'').replace(/[\\/][^\\/]+$/,'').toLowerCase()===root);if(inFolder.length){window.catarinaLastVoiceBed=window.catarinaLastVoiceBed||{};const pool=inFolder.filter(item=>item.id!==window.catarinaLastVoiceBed[chosen]);const selected=(pool.length?pool:inFolder)[Math.floor(Math.random()*(pool.length||inFolder.length))];bed=selected;window.catarinaLastVoiceBed[chosen]=selected.id}}if(!bed||bed.kind!=='bed')return;
  e.stopBed('interrompido');this.owner=ownerID;e.bedTrack=structuredClone(bed);e.duck();
  try{await e.bedSegment.prepare(bed,'/api/media/'+encodeURIComponent(bed.id));if(this.owner!==ownerID)return;await e.bed.play();if(this.owner!==ownerID)return;if(e.active!==deck||playbackDone(deck)){e.stopBed('interrompido');return}if(deck.audio.paused){e.bed.pause();this.paused=true}else{e.event('inicio',bed,'trilha','Trilha automática para '+codedTitle(t))}setBedTogglePlaying(true)}catch{if(this.owner===ownerID){e.stopBed('erro');toast('A locução segue sem trilha: confira o arquivo configurado.',true)}}
 }
 pause(deck){if(this.owner===deck?.entry?.id&&this.engine.bedTrack){this.engine.bed.pause();this.paused=true}}
 async resume(deck){if(this.owner===deck?.entry?.id&&this.paused&&this.engine.bedTrack){try{await this.engine.bed.play();this.paused=false}catch{this.engine.stopBed('erro');toast('Não foi possível retomar a trilha da locução.',true)}}}
 finish(deck,action){if(this.owner&&this.owner===deck?.entry?.id)this.engine.stopBed(action)}
}
async function prepareClockTrack(prepared=null){
 for(let i=0;i<2;i++){const result=prepared||await api('clock',{});prepared=null;if(result.minute!==Math.floor(Date.now()/60000))continue;const bytes=Uint8Array.from(atob(result.audio),c=>c.charCodeAt(0));const url=URL.createObjectURL(new Blob([bytes],{type:result.mimeType||'audio/wav'}));return {...result.track,mediaURL:url,objectURL:true}}
 throw new Error('O minuto mudou durante a preparação da hora certa.');
}
function bedOptions(includeDefault=false){let html=includeDefault?'<option value="">Usar trilha padrão das locuções</option><option value="none">Sem trilha neste áudio</option>':'<option value="">Selecione a trilha padrão</option>';const singles=(state.tracks||[]).filter(t=>t.kind==='bed').map(t=>`<option value="${esc(t.id)}">${esc(codedTitle(t))}</option>`).join('');const folders=(state.audioFolders||[]).filter(f=>f.kind==='bed').map(f=>`<option value="${esc('@PASTA:'+f.id)}">↻ Pasta aleatória · ${esc(f.name)}</option>`).join('');return html+folders+singles}
function renderAutomationSettings(){
 if(!state)return;const s=state.settings;$('setInterleave').checked=s.autoInterleave;$('setVoiceBed').checked=s.voiceBedEnabled;$('setVoiceBedID').innerHTML=bedOptions();$('setVoiceBedID').value=s.voiceBedId||'';$('setVoiceBedNews').checked=s.voiceBedNews;
 $('textPlanEnabled').checked=s.textPlanEnabled;$('textPlanPath').value=s.textPlanPath||'';$('textPlanMode').value=(s.textPlanPath||'').toLowerCase().endsWith('.txt')?'file':'folder';$('mapPlanEnabled').checked=!!s.mapPlanEnabled;$('mapPlanPath').value=s.mapPlanPath||'';$('textPlanHours').value=String(s.planHours||24);$('studioPlanHours').value=String(s.planHours||24);$('gradeBlockMinutes').value=String(s.gradeBlockMinutes||0);$('mapBlockMinutes').value=String(s.mapBlockMinutes||0);$('blockOverrunSeconds').value=String(s.blockOverrunSeconds??60);const selected=s.clockVoice||'';$('clockVoice').innerHTML='<option value="">Voz padrão do Windows</option>'+voiceList.map(v=>`<option value="${esc(v.name)}">${esc(v.name)} · ${esc(v.culture)}</option>`).join('');if(selected&&!voiceList.some(v=>v.name===selected))$('clockVoice').insertAdjacentHTML('beforeend',`<option value="${esc(selected)}">${esc(selected)}</option>`);$('clockVoice').value=selected;
 $('textPlanEmergency').checked=false;$('textPlanEmergency').disabled=true;
 if(typeof renderProgramGuide==='function')renderProgramGuide();
}
function renderTXTSource(data,statusID,previewID,label){
 const labels=['Dom','Seg','Ter','Qua','Qui','Sex','Sáb'],today=new Date().getDay(),blocks=data.blocks?.filter(b=>b.days.includes(today))||[];
 const missing=data.missingCodes||[];
 $(statusID).textContent=data.error?`${label}: ${data.error}`:data.enabled?`${label} · ${data.day} · ${blocks.length} bloco(s) · ${data.file}${missing.length?' · PENDENTES (sem bloquear): '+missing.join(', '):''}`:`${label} desativado.`;
 $(statusID).className=data.error?'plan-status error':'plan-status';
 $(previewID).innerHTML=blocks.slice(0,100).map(b=>`<div class="plan-row block-kind-${b.blockKind||blockKindForRefs(b.trackIds)}"><strong>${b.days.map(d=>labels[d]).join(', ')} ${b.hardStart?'!':''}${esc(b.at)}</strong><span>${b.programName?'<b class="program-name-preview">'+esc(b.programName)+'</b> · ':''}${b.trackIds.map(id=>esc(codedTitle(entryTrack({trackId:id})))).join(' → ')}</span></div>`).join('');
}
async function refreshTextPlan(){const [grade,map]=await Promise.all([api('text-plan'),api('map-plan')]);renderTXTSource(grade,'textPlanStatus','textPlanPreview','GRADE');renderTXTSource(map,'mapPlanStatus','mapPlanPreview','MAPA');return {grade,map}}
function handlePlanTick(result){if(!$('textPlanLive'))return;const s=state.settings,enabled=s.textPlanEnabled||s.mapPlanEnabled,errors=[result.textError&&'GRADE: '+result.textError,result.mapError&&'MAPA: '+result.mapError].filter(Boolean);$('textPlanLive').hidden=!enabled;$('textPlanLive').textContent=errors.length?errors.join(' | '):`TXT ativo · ${[s.textPlanEnabled&&'GRADE',s.mapPlanEnabled&&'MAPA'].filter(Boolean).join(' + ')}`;$('textPlanLive').classList.toggle('plan-error',!!errors.length)}
document.addEventListener('click',async e=>{const b=e.target.closest('button');if(!b)return;try{switch(b.id){
 case 'chooseTextPlan':await busy(b,async()=>{const result=await api($('textPlanMode').value==='folder'?'pick-folder':'pick-txt',{});if(result.path){$('textPlanPath').value=result.path;$('textPlanEnabled').checked=true}});break;
 case 'chooseMapPlan':await busy(b,async()=>{const result=await api('pick-folder',{});if(result.path){$('mapPlanPath').value=result.path;$('mapPlanEnabled').checked=true}});break;
 case 'detectTXTDirectories':await busy(b,async()=>{const folders=await api('plan-folders');if(folders.grade){$('textPlanPath').value=folders.grade;$('textPlanEnabled').checked=true;$('textPlanMode').value='folder'}if(folders.mapa){$('mapPlanPath').value=folders.mapa;$('mapPlanEnabled').checked=true}toast(folders.grade||folders.mapa?'Pastas encontradas. Clique em Salvar GRADE e MAPA para ativar.':'Nenhuma pasta com TXT encontrada ao lado do programa ou dos dados.',!(folders.grade||folders.mapa))});break;
 case 'checkTextPlan':await busy(b,async()=>{const result=await api('text-plan/check',{path:$('textPlanPath').value});$('textPlanStatus').textContent='TXT válido · '+result.blocks.length+' bloco(s) encontrado(s).';$('textPlanStatus').className='plan-status';toast('Grade validada.');});break;
 case 'checkMapPlan':await busy(b,async()=>{const result=await api('map-plan/check',{path:$('mapPlanPath').value});$('mapPlanStatus').textContent='MAPA válido · '+result.blocks.length+' bloco(s) encontrado(s).';$('mapPlanStatus').className='plan-status';toast('Mapa comercial validado.');});break;
 case 'validatePlanText':await busy(b,async()=>{const result=await api('text-plan/check',{text:$('textPlanSample').value});toast('Texto válido · '+result.blocks.length+' bloco(s).')});break;
 case 'validateMapText':await busy(b,async()=>{const result=await api('map-plan/check',{text:$('mapPlanSample').value});toast('MAPA válido · '+result.blocks.length+' bloco(s).')});break;
 case 'refreshTextPlan':await busy(b,async()=>{await refreshTextPlan();await refreshPlanWindow()});break;
 case 'studioPlanRefresh':await busy(b,async()=>{const result=await api('txt-scan',{});handleTXTWatch(result);await refresh();await refreshTextPlan();await refreshPlanWindow();toast('Arquivos GRADE e MAPA verificados agora no computador.')});break;
 case 'loadClockVoices':await busy(b,async()=>{const result=await api('voices');voiceList=result.voices;const selected=$('clockVoice').value;$('clockVoice').innerHTML='<option value="">Voz padrão do Windows</option>'+voiceList.map(v=>`<option value="${esc(v.name)}">${esc(v.name)} · ${esc(v.culture)}</option>`).join('');if(voiceList.some(v=>v.name===selected))$('clockVoice').value=selected;else{const pt=voiceList.find(v=>v.culture==='pt-BR');if(pt)$('clockVoice').value=pt.name}if(!voiceList.length)toast('As vozes de hora certa precisam ser configuradas no Windows.',true)});break;
 }}catch(error){toast(error.message,true)}});
