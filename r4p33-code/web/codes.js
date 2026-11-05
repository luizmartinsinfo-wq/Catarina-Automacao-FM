'use strict';
function folderTrack(id){if(!id?.startsWith('@PASTA:'))return null;const p=(state?.audioFolders||[]).find(p=>'@PASTA:'+p.id===id);return p?{id,code:p.code,title:'Pasta · '+p.name,artist:'Seleção da pasta · '+(p.recursive?'inclui subpastas':'somente esta pasta'),kind:p.kind}:null}
function programReference(id){if(speechCommandTrack(id)||smartCommandTrack(id)||(typeof readingTrack==='function'&&readingTrack(id)))return true;return COMMANDS[id]||folderTrack(id)}
function renderAudioFolders(){
 if(!state||!$('audioFolderRows'))return;const folders=state.audioFolders||[];
 $('audioFolderRows').innerHTML=folders.length?folders.map(p=>`<tr><td><span class="file-code" draggable="true" data-drag-command="@PASTA:${esc(p.id)}">${esc(p.code)}</span></td><td><strong>${esc(p.name)}</strong><small>${esc(kinds[p.kind])} · ${p.count} arquivo(s) · ${p.recursive?'Com subpastas':'Sem subpastas'} · ${p.showInStudio===false?'Oculta no estúdio':'Visível no estúdio'}</small></td><td class="folder-path">${esc(p.path)}</td><td><button class="mini" data-folder-visible="${esc(p.id)}" title="Mostrar ou ocultar a pasta na tela do locutor">${p.showInStudio===false?'○ Mostrar':'● Ocultar'}</button> <button class="mini" data-folder-queue="${esc(p.id)}">＋ Fila</button> <button class="mini" data-folder-edit="${esc(p.id)}">Editar</button> <button class="mini" data-folder-sync="${esc(p.id)}">Atualizar</button> <button class="mini danger" data-folder-remove="${esc(p.id)}">Excluir</button></td></tr>`).join(''):'<tr><td colspan="4" class="empty-state">Cadastre GAUCHA, SERTANEJO, VINHETAS ou outras pastas por código.</td></tr>';
}
function openAudioFolder(id='',fromExplorer=false){
 const p=(state.audioFolders||[]).find(p=>p.id===id);$('audioFolderID').value=p?.id||'';$('audioFolderCode').value=p?.code||'';$('audioFolderName').value=p?.name||(fromExplorer?folderName(explorer.path):'');$('audioFolderPath').value=p?.path||(fromExplorer?explorer.path:'');$('audioFolderKind').innerHTML=Object.entries(kinds).filter(([k])=>k!=='pause').map(([k,v])=>`<option value="${k}">${esc(v)}</option>`).join('');$('audioFolderKind').value=p?.kind||(fromExplorer?$('explorerKind').value:'music');$('audioFolderRecursive').checked=p?.recursive??true;$('audioFolderClassify').checked=!p;if($('audioFolderShowInStudio'))$('audioFolderShowInStudio').checked=p?.showInStudio!==false;$('audioFolderDialog').showModal();
}
function renderCampaigns(){
 if(typeof renderCommercialGroups==='function')renderCommercialGroups();
 if(!state||!$('campaignCards'))return;const items=state.campaigns||[];
 $('campaignCount').textContent=items.length;const archive=$('legacyCampaignArchive');if(archive)archive.hidden=!items.length;
 $('campaignCards').innerHTML=items.map(c=>`<article class="campaign-card ${c.enabled?'':'inactive'}"><div><span class="pill">${c.times.length} inserções antigas / dia</span><h3>${esc(c.name)}</h3><strong>${esc(codedTitle(track(c.trackId)))}</strong><div class="campaign-times">${c.times.map(at=>`<span>${esc(at)}</span>`).join('')}</div><small>${c.days.map(d=>dayNames[d]).join(' · ')}${c.from?' · '+esc(c.from.split('-').reverse().join('/')):''}${c.until?' até '+esc(c.until.split('-').reverse().join('/')):''} · ${state.settings.mapPlanEnabled?'MAPA tem prioridade':c.enabled?'Legado ativo':'Legado pausado'}</small></div><div class="actions"><button data-campaign-toggle="${esc(c.id)}">${c.enabled?'Pausar':'Ativar'}</button><button class="danger" data-campaign-remove="${esc(c.id)}">Excluir</button></div></article>`).join('');
}
document.addEventListener('click',async e=>{const b=e.target.closest('button');if(!b)return;try{
 if(b.id==='newAudioFolder')openAudioFolder();
 if(b.dataset.folderEdit)openAudioFolder(b.dataset.folderEdit);
 if(b.id==='chooseAudioFolder')await busy(b,async()=>{const r=await api('pick-folder',{});if(r.path){$('audioFolderPath').value=r.path;if(!$('audioFolderName').value)$('audioFolderName').value=folderName(r.path)}});
 if(b.id==='explorerFileCode'){
  const path=$('settingsFileCodePath').value.trim();
  if(!path)throw new Error('Informe o caminho completo do áudio em Ajustes.');
  await busy(b,async()=>{const r=await api('files/add',{paths:[path],kind:$('explorerKind').value,enqueue:false});await refresh();openEdit(r.trackIds[0])});
 }
 if(b.dataset.folderQueue&&e.detail>1)return;
 if(b.dataset.folderVisible){const p=(state.audioFolders||[]).find(p=>p.id===b.dataset.folderVisible);if(p)await busy(b,async()=>{await change('audio-folder',{folder:{id:p.id,showInStudio:p.showInStudio===false},visibilityOnly:true});toast(p.showInStudio===false?'Pasta exibida nos atalhos do estúdio.':'Pasta ocultada dos atalhos do estúdio. Os códigos continuam ativos.')})}
 if(b.dataset.folderQueue)await insertQueueReferences(['@PASTA:'+b.dataset.folderQueue]);
 if(b.dataset.folderSync)await busy(b,async()=>{const r=await change('audio-folder',{folder:{id:b.dataset.folderSync},sync:true});toast(r.added+' áudio(s) novo(s) encontrado(s).')});
 if(b.dataset.folderRemove&&await appConfirm('Excluir o código da pasta? Os áudios são preservados. Atualize o TXT se ele usa este código.',{title:'Excluir código',danger:true,confirmLabel:'Excluir'}))await change('audio-folder',{folder:{id:b.dataset.folderRemove},remove:true});
 if(b.dataset.campaignToggle){const c=state.campaigns.find(c=>c.id===b.dataset.campaignToggle);await change('campaign',{campaign:{...c,enabled:!c.enabled},mode:'manual'})}
 if(b.dataset.campaignRemove&&await appConfirm('Excluir as inserções futuras desta programação comercial?',{title:'Excluir campanha',danger:true,confirmLabel:'Excluir'}))await change('campaign',{campaign:{id:b.dataset.campaignRemove},remove:true});
 }catch(error){toast(error.message,true)}});
document.addEventListener('submit',async e=>{
 if(e.target.id==='audioFolderForm'){e.preventDefault();await busy(e.submitter,async()=>{const r=await change('audio-folder',{folder:{id:$('audioFolderID').value,code:$('audioFolderCode').value,name:$('audioFolderName').value,path:$('audioFolderPath').value,kind:$('audioFolderKind').value,recursive:$('audioFolderRecursive').checked,showInStudio:$('audioFolderShowInStudio')?.checked??true},reclassify:$('audioFolderClassify').checked});$('audioFolderDialog').close();toast('Pasta '+r.folder.code+' salva · '+r.folder.count+' áudio(s) disponíveis.')})}
});
