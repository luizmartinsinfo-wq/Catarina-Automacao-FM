'use strict';

// The Studio shelf reads the SAME saved @SMART and @TTS commands as the
// program editor. Dragging is just a queue reference, never a prerecorded
// copy: fresh/reuse and the scheduled voice resolve when the command plays.
let studioPromptShelfKey='';
function promptSearchKey(value){return String(value||'').normalize('NFD').replace(/[\u0300-\u036f]/g,'').toLocaleLowerCase('pt-BR')}
function renderStudioPromptShelf(){
 const list=$('studioPromptShelf');if(!state||!list)return;
 const search=$('studioPromptSearch').value.trim(),scripts=state.smartScripts||[],commands=state.speechCommands||[];
 const signature=JSON.stringify([search,scripts.map(s=>[s.id,s.program,s.position,s.name,s.code,s.policy,s.presetId,s.bedId,s.mode,s.text]),commands.map(c=>[c.id,c.name,c.code,c.type,c.presetId,c.text]),(state.ttsPresets||[]).map(p=>[p.id,p.name,p.voice])]);
 if(signature===studioPromptShelfKey)return;
 studioPromptShelfKey=signature;
 const needle=promptSearchKey(search),matches=values=>!needle||promptSearchKey(values.join(' ')).includes(needle),previousScroll=list.scrollTop;
 const filtered=sortedProgramPrompts(scripts).filter(s=>matches([s.program,s.position,s.name,s.code,s.text])),other=commands.filter(c=>matches([c.name,c.code,c.type,c.text]));
 const byProgram=new Map();
 for(const s of filtered){const program=s.program||'Prompts avulsos';if(!byProgram.has(program))byProgram.set(program,[]);byProgram.get(program).push(s)}
 let html='';
 for(const [program,items] of byProgram){
  html+=`<section class="prompt-shelf-group"><h3>✦ ${esc(program)} <span>${items.length}</span></h3>`;
  html+=items.map(s=>{
   const preset=state.ttsPresets?.find(p=>p.id===s.presetId),voice=preset?.voice||'Locutor do horário',policy=s.policy==='reuse'?'Reutilizar áudio':'Novo áudio';
   return `<div class="prompt-drag-item" draggable="true" tabindex="0" role="group" data-drag-command="${esc('@SMART:'+s.id)}" aria-label="Arrastar prompt ${esc(s.name)} para a programação" title="Arraste para a grade, clique 2 vezes ou use Enter para inserir"><span class="prompt-drag-grip" aria-hidden="true">⠿</span><div class="prompt-drag-text"><strong>${s.position?esc(String(s.position).padStart(2,'0')+' · '):''}${esc(s.name)}</strong><small>${esc(s.code||'DROP')} · ${esc(voice)}</small><small>${esc(policy)}${s.bedId&&s.bedId!=='none'?' · ♫ Trilha':''}</small></div><button type="button" data-prompt-edit="${esc(s.id)}" title="Editar este prompt">Editar</button></div>`;
  }).join('');
  html+='</section>';
 }
 if(other.length){
  html+=`<section class="prompt-shelf-group"><h3>≋ Comandos TTS <span>${other.length}</span></h3>`;
  html+=other.map(c=>`<div class="prompt-drag-item" draggable="true" tabindex="0" role="group" data-drag-command="${esc('@TTS:'+c.id)}" aria-label="Arrastar comando TTS ${esc(c.name)} para a programação" title="Arraste para a grade, clique 2 vezes ou use Enter para inserir"><span class="prompt-drag-grip" aria-hidden="true">⠿</span><div class="prompt-drag-text"><strong>${esc(c.name)}</strong><small>${esc(c.code)} · ${esc(commandVoiceLabel(c))}</small></div><button type="button" data-prompt-tts-edit="${esc(c.id)}" title="Editar este comando">Editar</button></div>`).join('');
  html+='</section>';
 }
 if(!filtered.length&&!other.length)html=`<div class="prompt-shelf-empty"><strong>${search?'Nenhum prompt encontrado.':'Nenhum prompt salvo.'}</strong><small>Crie ou edite seus roteiros no Locutor Inteligente.</small></div>`;
 list.innerHTML=html;list.scrollTop=previousScroll;
 $('studioPromptCount').textContent=`${filtered.length} prompt(s) · ${other.length} comando(s)`;
}
async function insertStudioPrompt(ref){
 if(!programReference(ref))throw new Error('Este comando TTS não está mais cadastrado.');
 await insertQueueReferences([ref]);
 toast('Prompt TTS inserido após o item selecionado na programação.');
}
document.addEventListener('input',e=>{if(e.target.id==='studioPromptSearch')renderStudioPromptShelf()});
document.addEventListener('click',async e=>{
 const b=e.target.closest?.('button');if(!b)return;
 try{
  if(b.id==='createStudioPrompt'){
   if(smartDirty&&!await appConfirm('Há alterações ainda não salvas no editor de prompts. Continuar?',{title:'Alterações não salvas',confirmLabel:'Continuar'}))return;
   await showView('smart');$('smartNew').click();$('smartName').focus();return;
  }
  if(b.dataset.promptEdit){
   if(smartDirty&&smartSelected!==b.dataset.promptEdit&&!await appConfirm('Há alterações ainda não salvas no editor de prompts. Continuar?',{title:'Alterações não salvas',confirmLabel:'Continuar'}))return;
   await showView('smart');smartLoadScript(b.dataset.promptEdit);renderSmartDJ();$('smartForm').scrollIntoView({block:'start'});return;
  }
  if(b.dataset.promptTtsEdit){await showView('voices');openSpeechCommand(b.dataset.promptTtsEdit)}
 }catch(error){toast(error.message,true)}
});
document.addEventListener('keydown',async e=>{
 if(!['Enter',' '].includes(e.key)||e.target.matches('button,input')||!e.target.matches('#studioPromptsPane [data-drag-command]'))return;
 e.preventDefault();if(e.repeat)return;
 try{await insertStudioPrompt(e.target.dataset.dragCommand)}catch(error){toast(error.message,true)}
});
