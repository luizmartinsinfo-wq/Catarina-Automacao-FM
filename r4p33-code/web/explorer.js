'use strict';
const explorer={path:'',parent:'',items:[],selected:new Set(),back:[],forward:[],layout:'list',rootLayout:'icons',computerMode:false,anchor:null,loaded:false,loading:false,searchResults:null,searchPending:false,searchPartial:false,searchRoots:0,searchToken:0,searchTimer:null,searchAbort:null};
// A biblioteca abre em lista compacta. Guardar a escolha permite voltar ao
// modo de ícones sem perder a preferência depois de reiniciar o Catarina.
try{if(localStorage.getItem('catarina.explorer.layout')==='icons')explorer.layout='icons'}catch{}
try{if(localStorage.getItem('catarina.explorer.rootLayout')==='list')explorer.rootLayout='list'}catch{}
// Chromium sometimes restores an old search long after startup. Keep the
// explorer empty until the operator explicitly interacts with this field.
// The watch has no timeout: restoring an old search after 10 seconds used to
// leave the explorer apparently empty on the next launch.
const explorerSearchField=document.getElementById('explorerSearch');
if(explorerSearchField){
 explorerSearchField.autocomplete='off';explorerSearchField.value='';
 // A fresh name also prevents name-keyed autofill from previous versions.
 explorerSearchField.name='catarina-explorer-'+(typeof crypto.randomUUID==='function'?crypto.randomUUID():String(Date.now())+'-'+Math.random().toString(36).slice(2));
 let operatorStartedSearch=false,restoreWatch=null;
 const stopRestoreWatch=()=>{
  if(!operatorStartedSearch&&explorerSearchField.value){
   explorerSearchField.value='';cancelExplorerSearch();
   if(explorer.loaded)renderExplorer();
  }
  operatorStartedSearch=true;clearInterval(restoreWatch);
 };
 for(const event of ['pointerdown','keydown','beforeinput','paste','drop','compositionstart'])
  explorerSearchField.addEventListener(event,stopRestoreWatch,{once:true});
 const clearRestoredSearch=()=>{
  if(operatorStartedSearch||!explorerSearchField.value)return;
  explorerSearchField.value='';cancelExplorerSearch();
  if(explorer.loaded)renderExplorer();
 };
 explorerSearchField.addEventListener('input',e=>{
  if(!operatorStartedSearch){clearRestoredSearch();e.stopImmediatePropagation()}
 },true);
 window.addEventListener('pageshow',clearRestoredSearch);
 // Do not stop watching just because the browser was idle for a while.
 restoreWatch=setInterval(clearRestoredSearch,300);
}
function folderName(path){return path.replace(/[\\/]+$/,'').split(/[\\/]/).pop()||path}
function explorerCleanAudioName(name){return String(name||'').replace(/\.(?:mp3|wav|flac|aac|m4a|ogg|opus|wma|aif|aiff)$/i,'')}
function explorerDisplayName(file,registeredTracks=null){
 if(file.directory)return file.name;
 const stem=explorerCleanAudioName(file.name);
 const registered=registeredTracks?.get(file.path)||(registeredTracks?null:(state?.tracks||[]).find(t=>t.path===file.path));
 const kind=registered?.kind||$('explorerKind').value;
 return explorerCleanAudioName(musicDisplayName({kind,title:registered?.title||stem,artist:registered?.artist||''}));
}
function folderDragInfo(path){const known=(state.audioFolders||[]).find(p=>p.path===path);if(known)return {ref:'@PASTA:'+known.id};const root=(state.roots||[]).find(p=>p.path===path),name=folderName(path).normalize('NFD').replace(/[\u0300-\u036f]/g,'').toLowerCase();const inferred={trilha:'bed',trilhas:'bed',vinheta:'jingle',vinhetas:'jingle',comerciais:'commercial',comercial:'commercial',locucao:'voice',locucoes:'voice',noticia:'news',noticias:'news'};return {path,kind:root?.kind||inferred[name]||$('explorerKind').value,recursive:true}}
function parentFolder(path){const cut=Math.max(path.lastIndexOf('/'),path.lastIndexOf('\\'));if(cut===2&&path[1]===':')return path.slice(0,3);if(cut===0)return '/';return path.slice(0,cut)}
function explorerMount(view){const target=$(view==='library'?'explorerLibraryMount':'explorerStudioMount');if(target&&$('explorerPanel').parentElement!==target)target.appendChild($('explorerPanel'))}
function explorerCanDoubleBack(){return !!(explorer.back.length||explorer.path||explorer.computerMode)}
async function explorerDoubleBack(){
 if(explorer.loading||!explorerCanDoubleBack())return;
 // Um duplo clique no vazio volta SEMPRE ao acesso rapido do locutor.
 // Para navegar pela pasta anterior, continuam disponiveis ← e ↑.
 await browseFolder('','push');
}
const EXPLORER_GROUPS=[['general','GERAL'],['jingles','VINHETAS E COMANDOS'],['voice','LOCUÇÕES'],['beds','TRILHAS'],['music','MÚSICAS']];
function explorerGroupName(key){return EXPLORER_GROUPS.find(([id])=>id===key)?.[1]||'GERAL'}
function explorerFolderGroup(root){
 if(EXPLORER_GROUPS.some(([id])=>id===root.group))return root.group;
 const kind=root.kind||'',name=(root.name||'').normalize('NFD').replace(/[\u0300-\u036f]/g,'').toLowerCase();
 if(kind==='jingle'||/vinhet|carimb|jingle|comando/.test(name))return 'jingles';
 if(kind==='voice'||kind==='tts'||kind==='news'||/locuc|voz|boletim|noticia/.test(name))return 'voice';
 if(kind==='bed'||/trilha|cama|background/.test(name))return 'beds';
 if(kind==='music'||/music|sertanejo|pagode|flashback/.test(name))return 'music';
 return 'general';
}
function explorerShortcutRoots(){
 if(!state)return [];
 const studio=currentView==='studio',roots=[],known=new Set();
 const add=r=>{const key=(r.path||'').replace(/[\\/]+$/,'').toLocaleLowerCase('pt-BR');if(!key||known.has(key))return;known.add(key);roots.push({...r,group:explorerFolderGroup(r)})};
 for(const p of state.audioFolders||[])if(!studio||p.showInStudio!==false)add({path:p.path,name:p.name,kind:p.kind,group:p.group||'',code:p.code});
 for(const r of state.roots||[])if(!studio||r.showInStudio!==false)add(r);
 return roots.sort((a,b)=>EXPLORER_GROUPS.findIndex(([g])=>g===a.group)-EXPLORER_GROUPS.findIndex(([g])=>g===b.group)||a.name.localeCompare(b.name,'pt-BR'));
}
function renderExplorerRoots(){
 if(!state||!$('explorerRoots'))return;
 const roots=explorerShortcutRoots();
 $('explorerRoots').innerHTML='<div class="tree-title">LOCAIS</div><button data-folder="" class="tree-computer">▣ Este computador</button><div class="tree-title">ACESSO RÁPIDO DO LOCUTOR</div>'+EXPLORER_GROUPS.map(([group,title])=>{const list=roots.filter(r=>r.group===group);return list.length?`<div class="explorer-group-label">${title}</div>`+list.map(r=>`<button data-folder="${esc(r.path)}" data-rootkind="${esc(r.kind)}" draggable="true" data-drag-folder="${esc(r.path)}" class="${r.path===explorer.path?'selected':''}" title="${esc(r.name)}"><span class="folder-mini">${window.catarinaFolderIcons?.icon(r.path,r.kind)||'▰'}</span> ${esc(r.name)}</button>`).join(''):''}).join('')+(roots.length?'':'<p>Defina em Ajustes quais pastas aparecem aqui.</p>');
}
function updateExplorerSelection(){document.querySelectorAll('[data-file]').forEach(el=>{el.classList.toggle('selected',explorer.selected.has(el.dataset.file));el.setAttribute('aria-selected',String(explorer.selected.has(el.dataset.file)))});$('explorerCount').textContent=explorer.selected.size+' selecionado(s) · '+visibleFiles().length+' item(ns)';window.catarinaExplorerMusic?.updateStatus()}
function visibleFiles(){if(explorer.searchResults!==null)return explorer.searchResults;if(!explorer.path&&!explorer.computerMode)return explorerShortcutRoots().map(r=>({path:r.path,name:r.name,directory:true,group:r.group,kind:r.kind,shortcut:true}));return explorer.items}
function cancelExplorerSearch(){clearTimeout(explorer.searchTimer);explorer.searchAbort?.abort();explorer.searchAbort=null;explorer.searchToken++;explorer.searchResults=null;explorer.searchPending=false;explorer.searchPartial=false}
function scheduleExplorerSearch(){
 cancelExplorerSearch();explorer.selected.clear();explorer.anchor=null;
 const term=$('explorerSearch').value.trim();if(!term){renderExplorer();return}
 explorer.searchResults=[];explorer.searchPending=true;renderExplorer();
 const token=explorer.searchToken,path=explorer.path;
 explorer.searchTimer=setTimeout(async()=>{
  const controller=new AbortController();explorer.searchAbort=controller;
  try{
   const result=await api('files/search',{path,term},{signal:controller.signal});
   if(token!==explorer.searchToken||path!==explorer.path)return;
   explorer.searchResults=result.items||[];explorer.searchPartial=!!result.partial;explorer.searchRoots=result.searchedRoots||0;
  }catch(error){if(token!==explorer.searchToken||controller.signal.aborted)return;explorer.searchResults=[];toast('Falha na pesquisa: '+error.message,true)}
  finally{if(token===explorer.searchToken){explorer.searchPending=false;explorer.searchAbort=null;renderExplorer()}}
 },320)
}
function renderExplorer(){
 const items=visibleFiles(),searching=!!$('explorerSearch').value.trim();$('explorerAddress').value=explorer.path;$('explorerUp').disabled=!explorer.path;$('explorerBack').disabled=!explorer.back.length;$('explorerForward').disabled=!explorer.forward.length;
 $('explorerSearch').placeholder=explorer.path?'Pesquisar nesta pasta e subpastas…':'Pesquisar em todas as pastas da rádio…';
 const registered=new Map((state?.tracks||[]).map(t=>[t.path,t]));
 const shortcutRoot=!explorer.path&&!explorer.computerMode&&!searching;
 $('explorerBreadcrumbs').innerHTML=explorer.path?`<strong title="Pasta atual">${window.catarinaFolderIcons?.icon(explorer.path)||'▰'} ${esc(folderName(explorer.path))}</strong>`:explorer.computerMode?'<strong>▣ Este computador · unidades</strong>':'<strong>▰ Raiz · Acesso rápido do locutor</strong>';
 $('explorerItems').setAttribute('aria-label',explorerCanDoubleBack()?'Pastas e arquivos. Clique duas vezes em um espaço vazio para abrir o acesso rápido do locutor.':'Pastas e arquivos');
 $('explorerItems').className='file-items '+(shortcutRoot?(explorer.rootLayout==='list'?'file-list explorer-shortcut-root':'file-icons explorer-shortcut-root'):explorer.layout==='list'?'file-list':'file-icons');
 const itemMarkup=f=>`<div class="file-item ${f.directory?'directory':'audio-file'} ${explorer.selected.has(f.path)?'selected':''}" data-file="${esc(f.path)}" draggable="true" title="${esc(f.directory?f.name:explorerCleanAudioName(f.name||folderName(f.path)))}" role="option" aria-selected="${explorer.selected.has(f.path)}"><span class="file-icon">${window.catarinaFolderIcons?.markup(f.path,f.directory)|| (f.directory?'<svg viewBox="0 0 64 50" aria-hidden="true"><path d="M3 9a5 5 0 0 1 5-5h18l7 7h23a5 5 0 0 1 5 5v28H3Z" fill="#d89c37"/><path d="M3 16h58l-6 29H4Z" fill="#f5c35e"/></svg>':'<span class="audio-note">♫</span>')}</span><span class="file-name">${esc(explorerDisplayName(f,registered))}</span><small class="file-duration">${registered.get(f.path)?.code?esc(registered.get(f.path).code)+' · ':''}${searching?esc(folderName(parentFolder(f.path)))+' · ':''}${f.directory?'Pasta':(window.catarinaExplorerMusic?.caption(f)||'--:--')}</small></div>`;
 const empty='<div class="empty-state"><strong>'+(explorer.searchPending?'Pesquisando nas pastas…':searching?'Nenhum resultado encontrado.':shortcutRoot?'Nenhuma pasta cadastrada para acesso rápido.':'Pasta sem áudios ou subpastas.')+'</strong>'+(explorer.searchPending?'Aguarde enquanto os áudios são localizados.':searching?'Tente outro nome ou entre em uma pasta para limitar a busca.':shortcutRoot?'Cadastre pastas em Ajustes → Pastas da rádio.':'Escolha uma pasta em Locais ou informe um caminho.')+'</div>';
 $('explorerItems').innerHTML=items.length?(shortcutRoot?EXPLORER_GROUPS.map(([group,title])=>{const section=items.filter(f=>f.group===group);return section.length?`<div class="explorer-root-section">${title}</div>`+section.map(itemMarkup).join(''):''}).join(''):items.slice(0,3000).map(itemMarkup).join('')):empty;
 $('explorerCount').textContent=`${explorer.selected.size} selecionado(s) · ${explorer.searchPending?'pesquisando…':items.length+' item(ns)'}`+(explorer.searchPartial?' · pesquisa limitada aos primeiros resultados':'')+(searching&&!explorer.path&&explorer.searchRoots?' · '+explorer.searchRoots+' pasta(s) de origem':'')+(items.length>3000?' · refine a pesquisa para mostrar os demais':'');renderExplorerRoots();renderAudioFolders();window.catarinaExplorerMusic?.afterRender();
}
async function browseFolder(path,history='push',computer=false){
 if(explorer.loading)return;explorer.loading=true;
 try{
  cancelExplorerSearch();
  const data=await api('files/browse',{path});
  if(explorer.loaded&&data.path!==explorer.path){
   if(history==='back'){explorer.back.pop();explorer.forward.push(explorer.path)}
   else if(history==='forward'){explorer.forward.pop();explorer.back.push(explorer.path)}
   else if(history==='push'){explorer.back.push(explorer.path);explorer.forward.length=0}
  }
  explorer.path=data.path;explorer.parent=data.parent;explorer.items=data.items;explorer.computerMode=!data.path&&computer;explorer.selected.clear();explorer.loaded=true;$('explorerSearch').value='';renderExplorer()
 }finally{explorer.loading=false}
}
async function addExplorerSelection(preview=false,explicitPaths=null){
 const files=explicitPaths||visibleFiles().filter(f=>!f.directory&&explorer.selected.has(f.path)).map(f=>f.path);if(!files.length)throw new Error('Selecione ao menos um arquivo de áudio.');if(preview&&files.length!==1)throw new Error('Selecione apenas um áudio para pré-escutar.');
 if(preview){
  // Clicking Ouvir on an already registered file must not write the whole
  // registry, rescan the folders and repaint the studio before Play.
  const normalized=path=>String(path||'').replace(/\\/g,'/').toLocaleLowerCase('pt-BR');
  const registered=(state?.tracks||[]).find(t=>normalized(t.path)===normalized(files[0]));
  if(registered){await engine.playPreview(registered.id);return}
  const r=await api('files/add',{paths:files,kind:$('explorerKind').value,enqueue:false});
  await refresh();await engine.playPreview(r.trackIds[0]);
 }else{await insertExplorerFiles(files,$('explorerKind').value);toast(files.length+' áudio(s) inserido(s) na programação.')}
}
document.addEventListener('click',async e=>{
 const folder=e.target.closest('[data-folder]'),file=e.target.closest('[data-file]'),button=e.target.closest('button');
 try{
  if(folder){if(folder.dataset.rootkind)$('explorerKind').value=folder.dataset.rootkind;await browseFolder(folder.dataset.folder,'push',folder.classList.contains('tree-computer'));return}
  if(file){const item=visibleFiles().find(f=>f.path===file.dataset.file);if(!item)return;if(e.shiftKey&&explorer.anchor){const list=visibleFiles(),a=list.findIndex(f=>f.path===explorer.anchor),b=list.indexOf(item);if(a>=0)for(const f of list.slice(Math.min(a,b),Math.max(a,b)+1))explorer.selected.add(f.path)}else{if(!e.ctrlKey&&!e.metaKey)explorer.selected.clear();if((e.ctrlKey||e.metaKey)&&explorer.selected.has(item.path))explorer.selected.delete(item.path);else explorer.selected.add(item.path);explorer.anchor=item.path}updateExplorerSelection();return}
  if(!button)return;switch(button.id){
   case 'explorerBack':{const path=explorer.back.at(-1);if(path!==undefined)await browseFolder(path,'back');break}
   case 'explorerForward':{const path=explorer.forward.at(-1);if(path!==undefined)await browseFolder(path,'forward');break}
   case 'explorerUp':await browseFolder(explorer.parent);break;
   case 'explorerHome':await browseFolder('');break;
   case 'explorerRefresh':await browseFolder(explorer.path,'none');break;
   case 'explorerDurationToggle':window.catarinaExplorerMusic?.toggle();break;
   case 'explorerChoose':await busy(button,async()=>{const r=await api('pick-folder',{});if(r.path){await browseFolder(r.path);await showView('studio')}});break;
   case 'explorerLayout':if(!explorer.path&&!explorer.computerMode&&!$('explorerSearch').value.trim()){explorer.rootLayout=explorer.rootLayout==='icons'?'list':'icons';try{localStorage.setItem('catarina.explorer.rootLayout',explorer.rootLayout)}catch{}}else{explorer.layout=explorer.layout==='icons'?'list':'icons';try{localStorage.setItem('catarina.explorer.layout',explorer.layout)}catch{}}renderExplorer();break;
   case 'explorerAdd':if(e.detail>1)return;await addExplorerSelection();break;
   case 'explorerPreview':await addExplorerSelection(true);break;
   case 'cueStop':engine.stopPreview();break;
  }
 }catch(error){toast(error.message,true)}
});
document.addEventListener('dblclick',async e=>{
 const container=e.target.closest('#explorerItems');if(!container)return;
 const el=e.target.closest('[data-file]');
 if(!el&&e.target.closest('.explorer-root-section'))return;
 e.preventDefault();
 try{
  if(!el){await explorerDoubleBack();return}
  const f=visibleFiles().find(f=>f.path===el.dataset.file);if(!f)return;
  if(f.directory)await browseFolder(f.path);else await addExplorerSelection(false,[f.path]);
 }catch(error){toast(error.message,true)}
});
document.addEventListener('input',e=>{if(e.target.id==='explorerSearch')scheduleExplorerSearch()});
document.addEventListener('keydown',async e=>{
 try{if(e.target.id==='explorerAddress'&&e.key==='Enter'){e.preventDefault();await browseFolder(e.target.value.trim());return}
  if(e.target.closest('#explorerItems')){if((e.ctrlKey||e.metaKey)&&e.key.toLowerCase()==='a'){e.preventDefault();for(const f of visibleFiles())explorer.selected.add(f.path);updateExplorerSelection()}else if(e.key==='Enter'){e.preventDefault();const selected=visibleFiles().filter(f=>explorer.selected.has(f.path));if(selected.length===1&&selected[0].directory)await browseFolder(selected[0].path);else await addExplorerSelection()}}
 }catch(error){toast(error.message,true)}
});
document.addEventListener('dragstart',e=>{const el=e.target.closest('.audio-file[data-file]');if(!el)return;if(!explorer.selected.has(el.dataset.file)){explorer.selected.clear();explorer.selected.add(el.dataset.file);updateExplorerSelection()}const paths=visibleFiles().filter(f=>!f.directory&&explorer.selected.has(f.path)).map(f=>f.path);window.catarinaAudioFilesDragging=true;e.dataTransfer.setData('application/x-catarina-files',JSON.stringify(paths));e.dataTransfer.setData('text/plain','CATARINA_AUDIO_FILES:'+JSON.stringify(paths));e.dataTransfer.effectAllowed='copy'});
