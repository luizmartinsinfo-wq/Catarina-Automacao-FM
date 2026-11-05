'use strict';
// A single Settings home for playback transitions and operator folder shortcuts.
const transitionKinds=[
 ['music','Músicas'],['jingle','Vinhetas e vinhetas cantadas'],
 ['commercial','Comerciais'],['voice','Locuções gravadas'],
 ['tts','Locuções TTS'],['news','Notícias e boletins'],['bed','Trilhas de fundo']
];
const transitionDefaults={
 music:{crossfade:1.5,fadeIn:.1,fadeOut:1},jingle:{crossfade:0,fadeIn:0,fadeOut:0},
 commercial:{crossfade:0,fadeIn:.05,fadeOut:.1},voice:{crossfade:0,fadeIn:.05,fadeOut:.2},
 tts:{crossfade:0,fadeIn:.05,fadeOut:.15},news:{crossfade:0,fadeIn:.05,fadeOut:.2},
 bed:{crossfade:0,fadeIn:.2,fadeOut:.5}
};
(function installSettingsModules(){
 const old=$('setCrossfade')?.closest('label'),form=$('settingsForm');
 if(old&&form){
  // Keep old values for compatibility with previous installations; display
  // the dedicated per-category controls as the only operator-facing controls.
  const legacyFade=old.nextElementSibling,legacyNote=legacyFade?.nextElementSibling;
  old.hidden=true;if(legacyFade?.querySelector('#setFadeIn')){legacyFade.hidden=true;if(legacyNote?.tagName==='SMALL')legacyNote.hidden=true}
  const panel=document.createElement('section');panel.className='transition-settings';
  panel.innerHTML='<h3>Transições por tipo de áudio</h3><p class="muted">Defina tempos separados para cada categoria. A sobreposição entre 2 áudios usa o <b>menor tempo</b> dos 2 perfis; assim um comercial configurado em 0 s nunca começa por cima da música. Marcações individuais do editor continuam tendo prioridade nos fades.</p><div class="transition-profile-head"><span>TIPO DE ÁUDIO</span><span>SOBREPOSIÇÃO</span><span>FADE-IN</span><span>FADE-OUT</span></div>'+transitionKinds.map(([kind,title])=>`<div class="transition-profile-row" data-transition-kind="${kind}"><strong>${title}</strong><label><span>Sobreposição</span><input data-transition-field="crossfade" type="number" min="0" max="15" step="0.1" required aria-label="Sobreposição de ${title}"></label><label><span>Fade-in</span><input data-transition-field="fadeIn" type="number" min="0" max="20" step="0.1" required aria-label="Fade-in de ${title}"></label><label><span>Fade-out</span><input data-transition-field="fadeOut" type="number" min="0" max="20" step="0.1" required aria-label="Fade-out de ${title}"></label></div>`).join('');
  old.before(panel);
 }
 const settings=$('view-settings'),grid=settings?.querySelector('.settings-grid');
 const folderPanel=document.querySelector('#view-library .folders-panel');
 if(!grid||!folderPanel)return;
 const wrap=document.createElement('section');wrap.className='folder-settings-section';wrap.id='folderSettingsSection';
 wrap.innerHTML='<article class="panel studio-folder-settings"><div class="panel-head"><div><span class="eyebrow">CADASTRO CENTRALIZADO</span><h2>Pastas da rádio e atalhos do locutor</h2></div></div><div class="form-stack"><p>Cadastre aqui os caminhos das suas pastas e escolha quais aparecem na tela principal. Pastas ocultas continuam cadastradas e podem ser usadas nos códigos, nos roteiros e nas grades TXT.</p><h3>Atalhos sem código</h3><p class="muted">Úteis para abrir pastas rapidamente, sem precisar cadastrá-las como código de sorteio.</p><form id="studioFolderForm" class="form-stack"><input type="hidden" id="studioFolderOriginal"><div class="form-row"><label>Nome exibido ao locutor<input id="studioFolderName" maxlength="160" required placeholder="Vinhetas do Bom Dia 87"></label><label>Tipo de áudio<select id="studioFolderKind"></select></label><label>Seção na raiz<select id="studioFolderGroup"><option value="">Automática pelo tipo</option><option value="general">Geral</option><option value="jingles">Vinhetas e comandos</option><option value="voice">Locuções</option><option value="beds">Trilhas</option><option value="music">Músicas</option></select></label></div><label>Caminho da pasta<div class="inline"><input id="studioFolderPath" required placeholder="D:\\Radio\\Vinhetas\\BomDia87"><button type="button" id="studioFolderChoose">Escolher…</button></div></label><label class="check-row"><input type="checkbox" id="studioFolderVisible" checked> Exibir nos atalhos da tela principal (Estúdio)</label><div class="inline"><button type="submit" class="primary">Salvar pasta / atalho</button><button type="button" id="studioFolderNew">Novo cadastro</button></div></form><div class="studio-folder-list" id="studioFolderList"></div><p class="muted">Os atalhos facilitam a operação, mas não bloqueiam acesso manual ao computador. Para criar um código como GAUCHA ou VINHETA_BOMDIA, use o cadastro de pastas por código abaixo.</p></div></article>';
 grid.after(wrap);wrap.append(folderPanel);
 const defaults=document.createElement('article');defaults.className='panel media-default-paths';
 defaults.innerHTML='<div class="panel-head"><div><span class="eyebrow">INSTALAÇÃO PREPARADA</span><h2>Pastas padrão da Catarina FM</h2></div></div><div class="form-stack"><p class="muted">Copie seus áudios para as pastas prontas. GRADE e MAPA já ficam ligados à automação quando ainda não há caminhos personalizados. O motor detecta a chegada dos TXT sem reiniciar.</p><label>Pasta principal<input id="mediaDefaultRoot" readonly></label><div class="inline"><button type="button" data-media-default="root">Abrir pastas</button><button type="button" data-media-default="grade">Abrir GRADE</button><button type="button" data-media-default="mapa">Abrir MAPA</button></div><small>GRADE e MAPA: arquivo da data (ex.: 02-11-2026.txt), depois do dia da semana. MAPA também aceita SEMANA.txt nos dias úteis e MAPA.txt como modelo antigo. O Catarina MAPA prepara os comerciais; nenhum TXT é gerado nesta tela. Arquivos existentes permanecem intactos.</small></div>';
 wrap.prepend(defaults);
 defaults.addEventListener('click',async event=>{const target=event.target.closest('[data-media-default]');if(!target)return;const root=state?.settings?.mediaRoot;if(!root){toast('O endereço das pastas padrão ainda não foi informado.',true);return}const rel={root:'',grade:'GRADE',mapa:'MAPA'}[target.dataset.mediaDefault];const path=rel?root.replace(/[\\/]+$/,'')+'\\'+rel:root;try{await showView('studio');await browseFolder(path)}catch(e){toast(e.message,true)}});
 // Audio codes, imports and metadata also belong to administrative Settings.
 // The Acervo screen remains a simple browser for the operator.
 const audioCatalog=document.querySelector('#view-library .catalog-details');
 if(audioCatalog)wrap.append(audioCatalog);
 const advanced=document.createElement('article');advanced.className='panel explorer-admin-settings';
 advanced.innerHTML='<div class="panel-head"><div><span class="eyebrow">FERRAMENTAS DE CADASTRO</span><h2>Navegação e códigos individuais</h2></div></div><div class="form-stack"><label>Categoria dos novos áudios no navegador<select id="explorerKind" aria-label="Categoria para incluir áudios"><option value="music">Música</option><option value="jingle">Vinheta</option><option value="commercial">Comercial</option><option value="news">Notícia</option><option value="voice">Locução</option><option value="bed">Trilha</option></select><small>Ao abrir uma pasta cadastrada nos atalhos, a categoria será ajustada automaticamente.</small></label><div class="inline"><button type="button" id="explorerChoose">Abrir outra pasta no navegador…</button><small>Localize uma pasta e volte ao Estúdio para trabalhar com seus arquivos.</small></div><h3>Código de áudio individual</h3><label>Caminho completo do áudio<input id="settingsFileCodePath" placeholder="D:\\Radio\\Vinhetas\\Abertura.mp3"></label><div class="inline"><button type="button" id="explorerFileCode">Cadastrar / editar código do áudio</button><button type="button" id="settingsUseSelectedAudio">Usar áudio selecionado</button></div><small>O código é definido no editor do áudio. O cadastro não altera nem move o arquivo original.</small><p class="muted">Os cadastros ficam aqui por organização da interface. A permissão de acesso por usuário e administrador será implementada em outra etapa.</p></div>';
 wrap.append(advanced);
 const pathField=document.createElement('label');pathField.className='settings-explorer-address';pathField.textContent='Abrir caminho manual no navegador';
 const pathLine=document.createElement('div');pathLine.className='inline';
 const pathInput=document.createElement('input');pathInput.id='explorerAddress';pathInput.placeholder='C:\\Radio\\Musicas';pathInput.setAttribute('aria-label','Caminho da pasta nos ajustes');
 const pathOpen=document.createElement('button');pathOpen.type='button';pathOpen.id='settingsOpenExplorerPath';pathOpen.textContent='Abrir caminho';
 pathLine.append(pathInput,pathOpen);pathField.append(pathLine);advanced.querySelector('.form-stack').prepend(pathField);
 pathOpen.addEventListener('click',async()=>{try{await browseFolder(pathInput.value.trim());await showView('studio')}catch(e){toast(e.message,true)}});
 const formRoot=$('studioFolderForm');
 $('studioFolderKind').innerHTML=Object.entries(kinds).filter(([k])=>!['pause','reading'].includes(k)).map(([k,label])=>`<option value="${k}">${esc(label)}</option>`).join('');
 const existingVisible=$('audioFolderRecursive')?.closest('label');
 if(existingVisible){
  const label=document.createElement('label');label.className='check-row';label.innerHTML='<input type="checkbox" id="audioFolderShowInStudio" checked> Mostrar esta pasta nos atalhos da tela principal';
  existingVisible.after(label);
 }
 function reset(){
  formRoot.reset();$('studioFolderOriginal').value='';$('studioFolderPath').readOnly=false;$('studioFolderChoose').disabled=false;$('studioFolderName').value='';$('studioFolderVisible').checked=true;
 }
 function edit(path){
  const r=(state?.roots||[]).find(r=>r.path===path);if(!r)return;
  $('studioFolderOriginal').value=r.path;$('studioFolderPath').value=r.path;$('studioFolderPath').readOnly=true;$('studioFolderChoose').disabled=true;
  $('studioFolderName').value=r.name;$('studioFolderKind').value=r.kind;$('studioFolderGroup').value=r.group||'';$('studioFolderVisible').checked=r.showInStudio!==false;
  $('studioFolderName').focus();
 }
 window.renderStudioFolderSettings=function(){
  const defaultInput=$('mediaDefaultRoot');if(defaultInput)defaultInput.value=state?.settings?.mediaRoot||'A estrutura será preparada na próxima inicialização.';
  if(!state)return;
  const roots=state.roots||[];
  $('studioFolderList').innerHTML=roots.length?roots.map(r=>`<div class="studio-folder-row"><div><strong>${esc(r.name)}</strong><small>${esc(kinds[r.kind]||r.kind)} · ${esc(explorerGroupName(explorerFolderGroup(r)))} · ${esc(r.path)}</small></div><div class="inline"><button type="button" data-shortcut-toggle="${esc(r.path)}" title="Mostrar ou ocultar no estúdio">${r.showInStudio===false?'○ Mostrar':'● Ocultar'}</button><button type="button" data-shortcut-edit="${esc(r.path)}">Editar</button><button type="button" class="danger" data-shortcut-remove="${esc(r.path)}">Excluir</button></div></div>`).join(''):'<p class="muted">Nenhum atalho independente cadastrado. Você também pode usar as pastas por código abaixo.</p>';
 };
 const originalExplorerRoots=renderExplorerRoots;
 renderExplorerRoots=function(){originalExplorerRoots();renderStudioFolderSettings()};
 const oldSettings=renderSettings;
 renderSettings=function(){oldSettings();renderCategorySettings();renderStudioFolderSettings()};
 document.addEventListener('click',async e=>{
  const b=e.target.closest('button');if(!b)return;
  try{
   if(b.id==='studioFolderChoose'){
    const r=await api('pick-folder',{});if(r.path){$('studioFolderPath').value=r.path;if(!$('studioFolderName').value)$('studioFolderName').value=folderName(r.path)}
   }
   if(b.id==='studioFolderNew')reset();
   if(b.id==='settingsUseSelectedAudio'){
    const selected=explorer.items.filter(f=>!f.directory&&explorer.selected.has(f.path));
    if(selected.length!==1)throw new Error('Selecione 1 áudio na lista de arquivos antes de usar este atalho.');
    $('settingsFileCodePath').value=selected[0].path;toast('Caminho do áudio selecionado preenchido.');
   }
   if(b.dataset.shortcutEdit)edit(b.dataset.shortcutEdit);
   if(b.dataset.shortcutToggle){
    const r=state.roots.find(r=>r.path===b.dataset.shortcutToggle);
    if(r)await busy(b,async()=>{await change('files/root',{path:r.path,name:r.name,kind:r.kind,group:r.group||'',showInStudio:r.showInStudio===false});toast(r.showInStudio===false?'Atalho exibido na tela principal.':'Atalho oculto da tela principal.')});
   }
   if(b.dataset.shortcutRemove&&await appConfirm('Retirar este atalho? A pasta e seus áudios permanecerão no computador.',{title:'Remover atalho',danger:true,confirmLabel:'Remover'}))await change('files/root',{path:b.dataset.shortcutRemove,remove:true});
  }catch(error){toast(error.message,true)}
 });
 formRoot.addEventListener('submit',async e=>{
  e.preventDefault();try{await busy(e.submitter,async()=>{
   await change('files/root',{path:$('studioFolderPath').value.trim(),name:$('studioFolderName').value.trim(),kind:$('studioFolderKind').value,group:$('studioFolderGroup').value,showInStudio:$('studioFolderVisible').checked});
   reset();toast('Pasta cadastrada. Visibilidade atualizada nos atalhos do estúdio.');
  })}catch(error){toast(error.message,true)}
 });
})();
function renderCategorySettings(){
 if(!state)return;
 for(const [kind] of transitionKinds){
  const row=document.querySelector(`[data-transition-kind="${kind}"]`);if(!row)continue;
  const profile=state.settings.transitions?.[kind]||transitionDefaults[kind];
  for(const input of row.querySelectorAll('[data-transition-field]'))input.value=profile[input.dataset.transitionField];
 }
}
function collectTransitionSettings(){
 const profiles={};
 for(const [kind] of transitionKinds){
  const row=document.querySelector(`[data-transition-kind="${kind}"]`);
  profiles[kind]={};
  for(const input of row.querySelectorAll('[data-transition-field]')){
   const value=Number(input.value);
   if(!input.value.trim()||!Number.isFinite(value)||value<0||value>Number(input.max))throw Error('Confira os tempos de transição em '+kind+'.');
   profiles[kind][input.dataset.transitionField]=value;
  }
 }
 return profiles;
}
