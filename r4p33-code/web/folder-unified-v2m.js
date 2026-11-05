'use strict';
// LAB 2M: one folder registry, with optional TXT code, one root and zero seeds.
(function installUnifiedFolders(){
 const editCode=document.getElementById('editCode');if(editCode){editCode.required=false;editCode.placeholder='Gerado automaticamente · edite se desejar';}
 const area=document.getElementById('folderSettingsSection');
 if(!area||area.querySelector('#folderUnifiedV2M'))return;
 const panel=document.createElement('section');panel.id='folderUnifiedV2M';panel.className='folder-unified-v2m';
 panel.innerHTML=`
  <div class="folder-unified-head"><div><strong>Pastas e códigos — cadastro único</strong><small>Comece escolhendo uma pasta raiz. Apenas Textos é criada quando você salvar a primeira leitura TXT. Comerciais com prefixo C000 a C999 seguem o MAPA.</small></div></div>
  <div class="folder-unified-root"><label>1. Caminho raiz existente<input id="unifiedMediaRoot" readonly placeholder="Nenhuma pasta raiz selecionada"></label><button type="button" id="unifiedChooseRoot" class="primary">Escolher raiz…</button></div>
  <p class="muted">A raiz é apenas uma referência. Cadastre abaixo as pastas existentes que deseja utilizar. Cada áudio não comercial recebe um código único automaticamente; você pode editá-lo no Acervo. Para comerciais, vale somente a identificação C000–C999 no começo do nome do arquivo. Nenhuma pasta é criada.</p>
  <form id="unifiedFolderForm" class="form-stack">
   <h3>2. Cadastrar pasta existente</h3>
   <input type="hidden" id="unifiedFolderId">
   <div class="form-row"><label>Nome exibido<input id="unifiedFolderName" required maxlength="160" placeholder="Ex.: Vinhetas faladas"></label><label>Tipo de áudio<select id="unifiedFolderKind"><option value="music">Músicas</option><option value="jingle">Vinhetas</option><option value="commercial">Comerciais</option><option value="voice">Locuções</option><option value="bed">Trilhas</option><option value="news">Notícias</option></select></label></div>
   <label>Subpasta existente dentro da raiz<div class="inline"><input id="unifiedFolderPath" required placeholder="Escolha uma pasta já existente"><button type="button" id="unifiedChooseFolder">Escolher…</button></div></label>
   <label>Código da pasta na GRADE/TXT <small>(gerado automaticamente; pode personalizar)</small><input id="unifiedFolderCode" maxlength="32" pattern="[A-Za-z0-9][A-Za-z0-9_.-]{0,31}" placeholder="Ex.: P0001, VHT, TOP50, GAUCHA"></label>
   <div class="folder-unified-checks"><label class="check-row"><input id="unifiedFolderVisible" type="checkbox" checked> Exibir no Estúdio</label><label class="check-row"><input id="unifiedFolderRecursive" type="checkbox"> Incluir subpastas</label></div>
   <div class="inline"><button type="submit" class="primary" id="unifiedFolderSave">Salvar cadastro</button><button type="button" id="unifiedFolderNew">Novo cadastro</button></div>
  </form>
  <div class="folder-unified-registry"><h3>3. Pastas cadastradas <span id="unifiedFolderCount"></span></h3><div id="unifiedFolderList"></div></div>`;
 area.append(panel);
 // Administrative tools stay available without creating five competing tabs.
 for(const [selector,title] of [['.explorer-admin-settings','Códigos individuais (automáticos e editáveis)'],['.folder-icon-settings','Ícones das pastas (opcional)']]){
  const content=area.querySelector(selector);if(!content)continue;
  const details=document.createElement('details');details.className='folder-unified-extra';
  const summary=document.createElement('summary');summary.textContent=title;details.append(summary,content);panel.append(details);
 }
 const f=id=>document.getElementById(id),root=()=>state?.settings?.mediaRoot||'';
 const normalized=value=>String(value||'').replace(/[\\/]+/g,'/').replace(/\/+$/,'').toLocaleLowerCase('pt-BR');
 const withinRoot=path=>{const base=normalized(root()),child=normalized(path);return !!base&&(child===base||child.startsWith(base+'/'))};
 function clear(){f('unifiedFolderForm').reset();f('unifiedFolderId').value='';f('unifiedFolderPath').value='';f('unifiedFolderName').value=''}
 function edit(id){const item=(state?.audioFolders||[]).find(x=>x.id===id);if(!item)return;
  f('unifiedFolderId').value=item.id;f('unifiedFolderPath').value=item.path;f('unifiedFolderName').value=item.name;f('unifiedFolderCode').value=item.code||'';f('unifiedFolderKind').value=item.kind;f('unifiedFolderVisible').checked=item.showInStudio!==false;f('unifiedFolderRecursive').checked=!!item.recursive;f('unifiedFolderName').focus();}
 function render(){if(!state)return;f('unifiedMediaRoot').value=root();const configured=!!root();
  for(const control of f('unifiedFolderForm').querySelectorAll('input,select,button'))if(control.id!=='unifiedFolderId')control.disabled=!configured;
  const items=state.audioFolders||[];f('unifiedFolderCount').textContent='('+items.length+')';
  f('unifiedFolderList').innerHTML=items.length?items.map(item=>`<article class="folder-unified-item"><div class="folder-unified-item-main"><strong>${esc(item.name||item.path)}</strong><small>${esc(kinds[item.kind]||item.kind)} · ${item.count||0} áudio(s) · ${item.showInStudio===false?'Oculta':'Visível no Estúdio'}</small><small title="${esc(item.path)}">${esc(item.path)}</small></div><span class="folder-unified-code">${item.code?esc(item.code):'SEM CÓDIGO'}</span><div class="folder-unified-buttons"><button type="button" data-unified-edit="${esc(item.id)}">Editar</button><button type="button" data-unified-toggle="${esc(item.id)}">${item.showInStudio===false?'Mostrar':'Ocultar'}</button><button type="button" data-unified-sync="${esc(item.id)}">Atualizar</button><button type="button" class="danger" data-unified-remove="${esc(item.id)}">Excluir</button></div></article>`).join(''):'<div class="folder-unified-empty"><strong>Nenhuma pasta cadastrada.</strong><span>Escolha a raiz e adicione somente as pastas que deseja usar.</span></div>';
 }
 const previousRender=window.renderStudioFolderSettings;
 window.renderStudioFolderSettings=function(...args){previousRender?.apply(this,args);render()};
 const previousSettings=renderSettings;renderSettings=function(...args){previousSettings.apply(this,args);render()};
 panel.addEventListener('click',async event=>{
  const button=event.target.closest('button');if(!button)return;
  try{
   if(button.id==='unifiedChooseRoot'){
    const result=await api('pick-folder',{});if(!result.path)return;
    await busy(button,async()=>{await change('media-root',{path:result.path});clear();toast('Raiz selecionada. Nenhuma pasta ou código foi criado.')});return;
   }
   if(button.id==='unifiedChooseFolder'){
    const result=await api('pick-folder',{});if(!result.path)return;
    if(!withinRoot(result.path))throw Error('Escolha uma pasta dentro da raiz configurada.');
    f('unifiedFolderPath').value=result.path;
    if(!f('unifiedFolderName').value)f('unifiedFolderName').value=result.path.split(/[\\/]/).filter(Boolean).at(-1)||'';
    return;
   }
   if(button.id==='unifiedFolderNew'){clear();return}
   if(button.dataset.unifiedEdit){edit(button.dataset.unifiedEdit);return}
   if(button.dataset.unifiedToggle){const item=state.audioFolders.find(x=>x.id===button.dataset.unifiedToggle);if(item)await busy(button,()=>change('audio-folder',{folder:{id:item.id,showInStudio:item.showInStudio===false},visibilityOnly:true}));return}
   if(button.dataset.unifiedSync){await busy(button,()=>change('audio-folder',{folder:{id:button.dataset.unifiedSync},sync:true}));toast('Pasta atualizada.');return}
   if(button.dataset.unifiedRemove){const item=state.audioFolders.find(x=>x.id===button.dataset.unifiedRemove);if(item&&await appConfirm('Excluir o cadastro de “'+item.name+'”? Nenhuma pasta nem áudio será apagado do computador.',{title:'Excluir cadastro',danger:true,confirmLabel:'Excluir'})){await busy(button,()=>change('audio-folder',{folder:{id:item.id},remove:true}));if(f('unifiedFolderId').value===item.id)clear();}return}
  }catch(error){toast(error.message,true)}
 });
 f('unifiedFolderForm').addEventListener('submit',async event=>{
  event.preventDefault();try{
   if(!withinRoot(f('unifiedFolderPath').value))throw Error('A pasta precisa estar dentro da raiz escolhida.');
   await busy(event.submitter,async()=>{
    await change('audio-folder',{folder:{id:f('unifiedFolderId').value,code:f('unifiedFolderCode').value.trim(),name:f('unifiedFolderName').value.trim(),path:f('unifiedFolderPath').value.trim(),kind:f('unifiedFolderKind').value,recursive:f('unifiedFolderRecursive').checked,showInStudio:f('unifiedFolderVisible').checked},reclassify:false});
    clear();toast('Pasta cadastrada. Nenhum arquivo ou diretório original foi criado ou alterado.');
   });
  }catch(error){toast(error.message,true)}
 });
 render();
})();
