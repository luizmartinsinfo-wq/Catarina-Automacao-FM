'use strict';
const templateEditor={id:'',items:[]};
function renderProgramTemplates(){
 if(!state||!$('programTemplateCards'))return;const list=state.programTemplates||[];
 $('programTemplateCount').textContent=list.length;
 $('programTemplateCards').innerHTML=list.length?list.map(p=>`<article class="saved-program"><div><span class="eyebrow">ROTEIRO SALVO</span><h3>${esc(p.name)}</h3><p>${p.trackIds.length} item(ns)${p.notes?' · '+esc(p.notes):''}</p><small>${p.trackIds.slice(0,6).map(id=>esc(codedTitle(entryTrack({trackId:id})))).join(' → ')}${p.trackIds.length>6?' → …':''}</small></div><div class="saved-program-actions"><button data-program-edit="${esc(p.id)}">Editar</button><button data-program-duplicate="${esc(p.id)}">Duplicar</button><button data-program-load="${esc(p.id)}">＋ Fila</button><button data-program-replace="${esc(p.id)}">Substituir próximos</button><button data-program-schedule="${esc(p.id)}">Agendar para um dia</button><a class="button" href="/api/program-template/${encodeURIComponent(p.id)}/export.txt" download>↓ TXT</a><button class="danger" data-program-delete="${esc(p.id)}">Excluir</button></div></article>`).join(''):'<div class="empty-state"><strong>Salve o padrão de cada programa.</strong>Crie uma sequência de arquivos, pastas aleatórias, hora certa e pausas. Prepare os próximos dias enquanto a rádio toca.</div>';
}
function templateOptions(){return options([...Object.values(COMMANDS),...speechCommandTracks(),...smartCommandTracks(),...(state.readings||[]).map(p=>readingTrack('@LEITURA:'+p.code)),...(state.audioFolders||[]).map(p=>folderTrack('@PASTA:'+p.id)),...state.tracks],'Escolha arquivo, pasta ou comando…')}
function renderTemplateDraft(){
 $('templateItems').innerHTML=templateEditor.items.map((id,i)=>{const t=entryTrack({trackId:id});return `<li draggable="true" data-template-index="${i}"><span class="template-order">${i+1}</span><div><strong>${esc(codedTitle(t))}</strong><small>${id.startsWith('@PASTA:')?'Pasta · sorteia 1 arquivo ao executar':programLoop(t)?'Trilha · LOOP até Próximo':kinds[t?.kind]||'Comando'}</small></div><button type="button" class="mini" data-template-up="${i}" aria-label="Subir item do roteiro">↑</button><button type="button" class="mini" data-template-down="${i}" aria-label="Descer item do roteiro">↓</button><button type="button" class="mini" data-template-remove="${i}" aria-label="Remover item do roteiro">×</button></li>`}).join('')||'<li class="empty-state">Adicione arquivos, pastas ou comandos pelo seletor acima.</li>';
 $('templateDraftCount').textContent=templateEditor.items.length+' item(ns)';
}
function openProgramTemplate(id='',fromQueue=false,duplicate=false){
 const p=(state.programTemplates||[]).find(p=>p.id===id);templateEditor.id=duplicate?'':p?.id||'';
 templateEditor.items=fromQueue?state.queue.map(q=>q.poolRef&&programReference(q.poolRef)?q.poolRef:q.trackId):[...(p?.trackIds||[])];
 $('templateName').value=p?(p.name+(duplicate?' · cópia':'')):'';$('templateNotes').value=p?.notes||'';$('templateTrack').innerHTML=templateOptions();$('templateEditorTitle').textContent=fromQueue?'Salvar programação como roteiro':p&&!duplicate?'Editar roteiro':'Novo roteiro do programa';renderTemplateDraft();$('templateDialog').showModal();
}
function openTemplateSchedule(id){
 const p=(state.programTemplates||[]).find(p=>p.id===id);if(!p)return;const tomorrow=new Date();tomorrow.setDate(tomorrow.getDate()+1);const date=tomorrow.getFullYear()+'-'+String(tomorrow.getMonth()+1).padStart(2,'0')+'-'+String(tomorrow.getDate()).padStart(2,'0');
 $('templateScheduleID').value=id;$('templateScheduleName').textContent=p.name;$('templateScheduleDate').value=date;$('templateScheduleTime').value='08:00';$('templateScheduleHard').checked=false;$('templateScheduleDialog').showModal();
}
async function loadProgramTemplate(id,replace=false){
 if(replace&&!await appConfirm('Substituir os próximos itens da fila por este roteiro? O áudio em execução continua.',{title:'Substituir próximos áudios',confirmLabel:'Substituir'}))return;
 if(replace)await change('program-template',{action:'load',id,replace});else await manualQueueInsert('program-template',{action:'load',id,replace:false});await refreshUpcoming(true);toast('Roteiro colocado na programação.');
}
document.addEventListener('click',async e=>{
 const b=e.target.closest('button');if(!b)return;try{
  if(b.id==='newProgramTemplate'){openProgramTemplate();return}
  if(b.id==='saveQueueTemplate'){await refresh();openProgramTemplate('',true);return}
  if(b.id==='openSavedPrograms'){await showView('schedules');$('programTemplatesPanel').scrollIntoView({block:'start',behavior:'smooth'});return}
  if(b.id==='templateUseQueue'){templateEditor.items=state.queue.map(q=>q.poolRef&&programReference(q.poolRef)?q.poolRef:q.trackId);renderTemplateDraft();return}
  if(b.id==='templateAddItem'){const id=$('templateTrack').value;if(id){templateEditor.items.push(id);renderTemplateDraft()}return}
  if(b.dataset.programEdit){openProgramTemplate(b.dataset.programEdit);return}
  if(b.dataset.programDuplicate){openProgramTemplate(b.dataset.programDuplicate,false,true);return}
  if(b.dataset.programLoad){await busy(b,()=>loadProgramTemplate(b.dataset.programLoad));return}
  if(b.dataset.programReplace){await busy(b,()=>loadProgramTemplate(b.dataset.programReplace,true));return}
  if(b.dataset.programSchedule){openTemplateSchedule(b.dataset.programSchedule);return}
  if(b.dataset.programDelete){if(await appConfirm('Excluir este roteiro salvo? Agendamentos já criados permanecem na grade.',{title:'Excluir roteiro',danger:true,confirmLabel:'Excluir'}))await change('program-template',{action:'delete',id:b.dataset.programDelete});return}
  for(const action of ['up','down','remove']){const value=b.dataset['template'+action[0].toUpperCase()+action.slice(1)];if(value===undefined)continue;const i=Number(value);if(action==='remove')templateEditor.items.splice(i,1);else{const j=i+(action==='up'?-1:1);if(j>=0&&j<templateEditor.items.length)[templateEditor.items[i],templateEditor.items[j]]=[templateEditor.items[j],templateEditor.items[i]]}renderTemplateDraft();return}
 }catch(error){toast(error.message,true)}
});
document.addEventListener('submit',async e=>{
 if(e.target.id==='templateForm'){e.preventDefault();await busy(e.submitter,async()=>{await change('program-template',{action:'save',template:{id:templateEditor.id,name:$('templateName').value,notes:$('templateNotes').value,trackIds:templateEditor.items}});$('templateDialog').close();toast('Roteiro salvo. Você pode reutilizar ou agendar para outro dia.');});}
 if(e.target.id==='templateScheduleForm'){e.preventDefault();await busy(e.submitter,async()=>{await change('program-template',{action:'schedule',id:$('templateScheduleID').value,date:$('templateScheduleDate').value,at:$('templateScheduleTime').value,hardStart:$('templateScheduleHard').checked});await refreshUpcoming(true);$('templateScheduleDialog').close();toast('Programação antecipada salva na grade para a data escolhida.');});}
});
document.addEventListener('dragstart',e=>{const row=e.target.closest('[data-template-index]');if(row&&!e.target.closest('button')){e.dataTransfer.setData(AUDIO_DND.templateItem,JSON.stringify({index:Number(row.dataset.templateIndex)}));e.dataTransfer.effectAllowed='move'}});
document.addEventListener('dragover',e=>{if(e.target.closest('#templateItems')&&(supportedAudioDrag(e.dataTransfer)||Array.from(e.dataTransfer.types).includes(AUDIO_DND.templateItem))){e.preventDefault();$('templateItems').classList.add('audio-drop-target')}});
document.addEventListener('drop',async e=>{
 if(!e.target.closest('#templateItems'))return;e.preventDefault();$('templateItems').classList.remove('audio-drop-target');const row=e.target.closest('[data-template-index]');let position=row?Number(row.dataset.templateIndex):templateEditor.items.length;if(row&&e.clientY>row.getBoundingClientRect().top+row.getBoundingClientRect().height/2)position++;
 try{const own=e.dataTransfer.getData(AUDIO_DND.templateItem);if(own){const from=JSON.parse(own).index;if(!Number.isInteger(from)||from<0||from>=templateEditor.items.length)return;const [item]=templateEditor.items.splice(from,1);if(from<position)position--;templateEditor.items.splice(position,0,item)}else{let result=await tracksFromDrop(e.dataTransfer,false);if(result.folder){const data=await api('files/random',{...result.folder,referenceOnly:true});await refresh();result={ids:[data.poolRef]};$('templateTrack').innerHTML=templateOptions()}templateEditor.items.splice(position,0,...result.ids)}renderTemplateDraft()}catch(error){toast(error.message,true)}
});
