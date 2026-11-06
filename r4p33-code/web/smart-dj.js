'use strict';
let smartSelected='',smartDirty=false,smartAutoDirty=false,smartDraftPreset='',smartAutoBusy=false,smartAutoRetry=0;
let smartLoadedID=null,smartGeneratedTrackID='';
let smartCredentialsLoaded=false;

function smartOptions(items){return items.map(s=>`<option value="${esc(s.id)}">${esc((s.program?s.program+' · ':'')+(s.position?String(s.position).padStart(2,'0')+' · ':'')+s.name)}</option>`).join('')}
function smartDeliveryUI(){
 if($('smartDelivery'))return;
 const label=document.createElement('label');label.innerHTML='Como executar este drop<select id="smartDelivery"><option value="auto">Gerar TTS automaticamente</option><option value="manual">Gerar TTS quando eu clicar</option><option value="text">Somente texto · leitura ao vivo</option></select><small>A opção pertence a este drop e fica salva ao arrastá-lo para a grade.</small>';
 $('smartPolicy').closest('label').after(label);
}
function smartCommandRef(id){return '@SMART:'+id}
function smartCommandTrack(ref){const s=state?.smartScripts?.find(s=>smartCommandRef(s.id)===ref);return s?{id:ref,code:s.code,title:(s.program?s.program+' · ':'')+s.name,kind:s.deliveryMode==='text'?'reading':'voice',bedId:s.bedId||'',artist:s.deliveryMode==='text'?'Drop · somente texto':s.deliveryMode==='manual'?'Drop · TTS manual':s.policy==='reuse'?'Drop inteligente · reutilizar áudio':'Drop inteligente · gerar novo áudio'}:null}
function smartCommandTracks(){return (state?.smartScripts||[]).map(s=>smartCommandTrack(smartCommandRef(s.id)))}
function smartEntryTrack(en){const t=smartCommandTrack(en?.trackId);if(!t)return null;const audio=track(en.speech?.trackId);return {...t,duration:audio?.duration||0}}
function smartProposedCode(name){const base=name.normalize('NFD').replace(/[\u0300-\u036f]/g,'').toUpperCase().replace(/[^A-Z0-9]+/g,'_').replace(/^_+|_+$/g,'').slice(0,27);return 'DROP_'+(base||'ROTEIRO')}
function smartLoadScript(id){
 smartDeliveryUI();
 const s=state.smartScripts.find(s=>s.id===id);smartSelected=s?.id||'';smartDirty=false;
 smartLoadedID=smartSelected;smartGeneratedTrackID='';
 $('smartID').value=s?.id||'';$('smartName').value=s?.name||'';$('smartProgram').value=s?.program||'';$('smartPosition').value=s?.position||0;$('smartCode').value=s?.code||'';$('smartMode').value=s?.mode||'template';$('smartTextProvider').value=s?.textProvider||'openai';$('smartPolicy').value=s?.policy||'fresh';$('smartDelivery').value=s?.deliveryMode||'auto';$('smartSearchWeb').checked=!!s?.searchWeb;$('smartText').value=s?.text||'';
 $('smartPreset').innerHTML=speechPresetOptions('Usar locutor definido para o horário');$('smartPreset').value=s?.presetId||(s?'':(state?.ttsPresets||[]).find(p=>p.provider==='google')?.id)||''; // Em scripts existentes, vazio herda a voz do perfil do programa.
 $('smartBed').innerHTML=bedOptions(true);$('smartBed').value=s?.bedId||'';
 $('smartDelete').disabled=!s;$('smartCommandQueue').disabled=!s;$('smartCommandSchedule').disabled=!s;$('smartResultText').value='';$('smartGenerated').innerHTML='';$('smartSource').textContent='';smartDraftPreset='';
}
function renderSmartGenerated(){
 const t=track(smartGeneratedTrackID);
 if(!t){$('smartGenerated').innerHTML='';return}
 $('smartGenerated').innerHTML=`<div class="speech-script-preview" aria-live="polite"><strong>✓ ${esc(t.title)}</strong><p>Drop TTS salvo no acervo. Escolha como programar:</p><div class="inline"><button type="button" data-preview="${esc(t.id)}">▶ Pré-escuta</button><button type="button" class="primary" data-smart-queue>＋ Inserir na fila de reprodução</button><button type="button" data-smart-schedule>▦ Programar por horário</button><a class="button" href="/api/media/${encodeURIComponent(t.id)}?download=1" download>↓ Baixar áudio</a></div><small>Na fila, o drop entra após o item selecionado no Estúdio (ou no final, se não houver seleção). Na grade por horário, escolha os dias e o horário.</small></div>`;
}
function sortedProgramPrompts(scripts){return [...scripts].sort((a,b)=>(a.program||'').localeCompare(b.program||'','pt-BR')||(a.position||999)-(b.position||999)||a.name.localeCompare(b.name,'pt-BR'))}
function renderSmartProgramList(scripts){
 const list=$('smartProgramList');if(!list)return;
 const names=[...new Set(scripts.map(s=>s.program).filter(Boolean))].sort((a,b)=>a.localeCompare(b,'pt-BR'));
 $('smartProgramNames').innerHTML=names.map(name=>`<option value="${esc(name)}"></option>`).join('');
 if(!scripts.length){list.innerHTML='<p class="smart-program-empty">Crie um programa com a quantidade de prompts que desejar ou salve seu primeiro comando.</p>';return}
 const groups=new Map();for(const s of sortedProgramPrompts(scripts)){const key=s.program||'Avulsos · outros drops';if(!groups.has(key))groups.set(key,[]);groups.get(key).push(s)}
 list.innerHTML=[...groups.entries()].map(([name,group])=>`<section class="smart-program-group"><h3>${esc(name)} · ${group.length} locução(ões)</h3>${group.map(s=>`<div class="smart-program-row"><span class="smart-program-order">${s.position?String(s.position).padStart(2,'0'):'—'}</span><strong class="smart-program-name">${esc(s.name)}<small> · ${esc(s.code)} ${s.bedId&&s.bedId!=='none'?'· ♫':''}</small></strong><button type="button" data-smart-edit="${esc(s.id)}" title="Editar prompt, voz ou trilha">Editar</button><button type="button" data-smart-insert="${esc(s.id)}" title="Inserir após o item selecionado na programação">＋ Grade</button></div>`).join('')}</section>`).join('');
}
function renderSmartDJ(){
 if(!state||!$('smartSelect'))return;
 const scripts=sortedProgramPrompts(state.smartScripts||[]),auto=state.smartAuto||{};
 renderSmartProgramList(scripts);
 $('smartSelect').innerHTML='<option value="">Novo roteiro…</option>'+smartOptions(scripts);
 if(!smartDirty&&(!smartSelected||!scripts.some(s=>s.id===smartSelected)))smartSelected=scripts[0]?.id||'';
 $('smartSelect').value=smartSelected;
 // Refreshes happen when adding to the queue and while playing. Do not erase
 // the generated drop, draft or unsaved text just because the state changed.
 if(!smartDirty&&smartLoadedID!==smartSelected)smartLoadScript(smartSelected);
 renderSmartGenerated();
 $('smartAutoScript').innerHTML=smartOptions(scripts);
 if(!smartAutoDirty){$('smartAutoEnabled').checked=!!auto.enabled;$('smartAutoInterval').value=auto.interval||3;$('smartAutoScript').value=auto.scriptId||scripts[0]?.id||''}
 $('smartAutoBadge').textContent=auto.enabled?'LIGADO':'DESLIGADO';
 $('smartAutoStatus').textContent=auto.enabled?(auto.pending?'Drop pendente de preparação · aguarda a próxima posição musical':`Músicas desde o último drop: ${auto.sinceLast||0} / ${auto.interval||3}`):'Nenhuma locução automática será gerada enquanto estiver desligado.';
 renderSmartOpenAIStatus();
 if(!smartCredentialsLoaded){smartCredentialsLoaded=true;smartLoadProviderState().catch(()=>{smartCredentialsLoaded=false})}
}

function renderSmartOpenAIStatus(){
 const input=$('smartOpenAIKey'),status=$('smartOpenAIStatus');if(!input||!status)return;
 const saved=!!credentialState.openai;
 if(saved&&!input.value)input.value=SAVED_KEY_MASK;
 if(!saved&&input.value===SAVED_KEY_MASK)input.value='';
 status.textContent=saved?'✓ Chave OpenAI salva e protegida neste computador':'Salve a chave OpenAI para criar textos com ChatGPT';
 status.classList.toggle('key-saved',saved);
 $('smartForgetOpenAIKey').disabled=!saved;
}
async function smartLoadProviderState(){
 const keys=await api('credentials');credentialState={...credentialState,...keys};renderSmartOpenAIStatus();
}

async function smartPreviewText(){
 if(!smartSelected||smartDirty)throw new Error('Salve o roteiro antes de preparar o texto.');
 const result=await api('smart/preview',{id:smartSelected});
 $('smartResultText').value=result.text;smartDraftPreset=result.presetId;smartGeneratedTrackID='';renderSmartGenerated();
 $('smartSource').textContent=`Voz: ${result.voice}${result.source?' · Informação: '+result.source:''}. Confira o texto antes de gerar o áudio.`;
 toast('Roteiro preparado. Você pode editar o texto antes de gerar o áudio.');
}
async function smartGenerateAudio(){
 const text=$('smartResultText').value.trim();if(!text)throw new Error('Prepare ou escreva um roteiro para gerar o áudio.');
 const preset=smartDraftPreset||$('smartPreset').value;
 const result=await api('smart/generate',{text,presetId:preset,scriptId:smartSelected});
 smartGeneratedTrackID=result.track.id;
 await refresh();renderSmartGenerated();
 toast('Drop TTS pronto. Insira na fila ou programe por horário.');
}
async function smartQueueGenerated(){
 if(!track(smartGeneratedTrackID))throw new Error('Gere o áudio TTS antes de inserir na fila.');
 const result=await insertQueueReferences([smartGeneratedTrackID]);
 const inserted=result.entries?.at(-1);
 if(!inserted)throw new Error('O drop não foi inserido na fila. Tente novamente.');
 await showView('studio');
 selectQueueEntry(inserted.id);
 requestAnimationFrame(()=>{
  const item=Array.from($('queue').querySelectorAll('[data-entry]')).find(el=>el.dataset.entry===inserted.id);
  item?.scrollIntoView({block:'center'});
 });
 toast('Drop TTS inserido na fila e destacado na programação.');
}
function smartScheduleGenerated(){
 const t=track(smartGeneratedTrackID);
 if(!t)throw new Error('Gere o áudio TTS antes de programar na grade.');
 openSchedule();
 blockTracks=[t.id];renderBlock();
 $('scheduleName').value='Drop TTS · '+($('smartName').value.trim()||t.title);
 $('scheduleTrack').value=t.id;
 toast('Escolha os dias e o horário do drop e clique em Salvar bloco.');
}
async function smartInsertCommand(id){
 if(!id)throw new Error('Salve o comando antes de inserir na programação.');
 if(smartDirty&&id===smartSelected)throw new Error('Salve as alterações do prompt antes de inserir este comando.');
 const ref=smartCommandRef(id);
 if(!smartCommandTrack(ref))throw new Error('Comando não encontrado; atualize a lista.');
 const result=await insertQueueReferences([ref]);const inserted=result.entries?.at(-1);
 if(!inserted)throw new Error('O comando não entrou na programação.');
 await showView('studio');selectQueueEntry(inserted.id);
 requestAnimationFrame(()=>Array.from($('queue').querySelectorAll('[data-entry]')).find(el=>el.dataset.entry===inserted.id)?.scrollIntoView({block:'center'}));
 toast('Comando inteligente inserido. O áudio será preparado antes de tocar.');
}
function smartScheduleCommand(id){
 const ref=smartCommandRef(id),s=state.smartScripts.find(s=>s.id===id);
 if(!s)throw new Error('Salve o comando antes de agendar.');
 if(smartDirty&&id===smartSelected)throw new Error('Salve as alterações do prompt antes de agendar.');
 openSchedule();blockTracks=[ref];renderBlock();$('scheduleName').value='Drop · '+s.name;$('scheduleTrack').value=ref;
 toast('Escolha os dias e o horário e salve o bloco.');
}

async function smartAutoPump(){
 if(smartAutoBusy||Date.now()<smartAutoRetry||!leaseReady||!state?.smartAuto?.enabled||!state.smartAuto.pending||state.pauseHold||engine.mode!=='playing'||!engine.automatic||engine.busy)return;
 smartAutoBusy=true;
 try{const result=await api('smart/auto',{});smartAutoRetry=Date.now()+10000;if(result.inserted){await refresh();toast('Locutor Inteligente: comando inserido antes da próxima música.')}}
 catch(e){smartAutoRetry=Date.now()+60000;toast('Locutor Inteligente: '+e.message,true)}
 finally{smartAutoBusy=false}
}

document.addEventListener('input',e=>{if(e.target.id==='smartCode')$('smartCode').dataset.manuallyEdited='1';if(e.target.closest?.('#smartForm'))smartDirty=true;if(e.target.closest?.('#smartAutoForm'))smartAutoDirty=true});
document.addEventListener('change',e=>{
 if(e.target.id==='smartSelect'){smartLoadScript(e.target.value);renderSmartDJ()}
 if(e.target.id==='smartMode'&&e.target.value==='prompt'&&!$('smartID').value)$('smartSearchWeb').checked=true;
 if(e.target.closest?.('#smartForm'))smartDirty=true;
 if(e.target.closest?.('#smartAutoForm'))smartAutoDirty=true;
});
document.addEventListener('click',async e=>{
 const b=e.target.closest?.('button');if(!b)return;
 try{
  if(b.id==='smartSaveOpenAIKey'){await busy(b,async()=>{
   const input=$('smartOpenAIKey'),value=input.value.trim();if(value===SAVED_KEY_MASK&&credentialState.openai)return;
   if(!value)throw new Error('Cole a chave OpenAI para salvar.');
   await api('credentials',{provider:'openai',key:value});credentialState.openai=true;input.value=SAVED_KEY_MASK;renderSmartOpenAIStatus();renderCredentialState();toast('Chave OpenAI salva para criar os textos. A voz continua no Google AI Studio.');
  });return}
  if(b.id==='smartForgetOpenAIKey'){await api('credentials',{provider:'openai',remove:true});credentialState.openai=false;$('smartOpenAIKey').value='';renderSmartOpenAIStatus();renderCredentialState();toast('Chave OpenAI removida.');return}
  if(b.id==='smartNew'){smartSelected='';smartLoadScript('');$('smartCode').dataset.manuallyEdited='';smartDirty=true;renderSmartDJ();$('smartName').focus();return}
  if(b.id==='smartCreateProgram'){
   const name=$('smartNewProgram').value.trim();if(!name)throw new Error('Digite primeiro o nome do programa.');
	const count=Number($('smartProgramCount').value);
	if(!Number.isInteger(count)||count<1||count>100)throw new Error('Escolha de 1 a 100 entradas para o programa.');
   await busy(b,async()=>{
    const result=await api('smart-program/starter',{program:name,count});
    await refresh();smartSelected=result.scripts[0].id;smartLoadedID='';smartDirty=false;renderSmartDJ();
    $('smartProgramList').scrollIntoView({block:'start'});
    toast(result.scripts.length+' prompts criados! Edite cada entrada e organize as locuções na grade.');
   });return;
  }
  if(b.dataset.smartEdit){smartSelected=b.dataset.smartEdit;smartLoadScript(smartSelected);renderSmartDJ();$('smartForm').scrollIntoView({block:'start'});return}
  if(b.dataset.smartInsert){await busy(b,()=>smartInsertCommand(b.dataset.smartInsert));return}
  if(b.id==='smartDelete'){
   if(!smartSelected||!await appConfirm('Excluir este roteiro? Os áudios já gerados continuarão no acervo.',{title:'Excluir roteiro',danger:true,confirmLabel:'Excluir'}))return;
   await change('smart-script',{script:{id:smartSelected},remove:true});smartSelected='';smartDirty=false;renderSmartDJ();toast('Roteiro removido.');return;
  }
  if(b.id==='smartPreview'){await busy(b,smartPreviewText);return}
  if(b.id==='smartGenerate'){await busy(b,smartGenerateAudio);return}
  if(b.id==='smartCommandQueue'){await busy(b,()=>smartInsertCommand(smartSelected));return}
  if(b.id==='smartCommandSchedule'){smartScheduleCommand(smartSelected);return}
  if('smartShelf' in b.dataset){if(e.detail===2||e.detail===0)await busy(b,()=>smartInsertCommand(b.dataset.smartShelf));return}
  if('smartQueue' in b.dataset){await busy(b,smartQueueGenerated);return}
  if('smartSchedule' in b.dataset){smartScheduleGenerated();return}
 }catch(error){toast(error.message,true)}
});
document.addEventListener('focusin',e=>{if(e.target.id==='smartOpenAIKey'&&e.target.value===SAVED_KEY_MASK)e.target.select()});
document.addEventListener('submit',async e=>{
 if(e.target.id==='smartForm'){
  e.preventDefault();await busy(e.submitter,async()=>{
   const id=$('smartID').value||crypto.randomUUID();
   await change('smart-script',{script:{id,name:$('smartName').value,program:$('smartProgram').value,position:Number($('smartPosition').value)||0,code:$('smartCode').value,mode:$('smartMode').value,deliveryMode:$('smartDelivery').value,textProvider:$('smartTextProvider').value,policy:$('smartPolicy').value,searchWeb:$('smartSearchWeb').checked,text:$('smartText').value,presetId:$('smartPreset').value,bedId:$('smartBed').value}});
   smartSelected=id;smartLoadedID='';smartDirty=false;renderSmartDJ();toast('Roteiro salvo com código exclusivo. Você pode preparar e gerar o áudio.');window.dispatchEvent(new CustomEvent('catarina:smart-saved',{detail:{id}}));
  });
 }
 if(e.target.id==='smartAutoForm'){
  e.preventDefault();await busy(e.submitter,async()=>{
   await api('smart-auto',{enabled:$('smartAutoEnabled').checked,scriptId:$('smartAutoScript').value,interval:Number($('smartAutoInterval').value)});
   smartAutoDirty=false;await refresh();toast('Configuração do Locutor Inteligente salva.');
  });
 }
});
