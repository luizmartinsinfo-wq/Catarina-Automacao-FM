'use strict';
/* Aparência dos diretórios: cadastro persistente, sem tocar nos arquivos originais. */
(()=>{
 // Keep the IDs in sync with validFolderIconName in explorer.go. Existing IDs
 // stay untouched so every icon previously saved by an operator still works.
 const choices=[
  ['folder','📁','Pasta','general'],['folderOpen','📂','Pasta aberta','general'],['archive','🗄️','Acervo','general'],
  ['star','⭐','Favoritos','general'],['heart','❤️','Especial','general'],['bookmark','🔖','Marcador','general'],
  ['pin','📌','Fixado','general'],['key','🔑','Chave','general'],['lock','🔒','Protegido','general'],
  ['unlock','🔓','Liberado','general'],['settings','⚙️','Ajustes','general'],['tools','🛠️','Ferramentas','general'],
  ['check','✅','Concluído','general'],['warning','⚠️','Aviso','general'],['info','ℹ️','Informações','general'],
  ['flag','🚩','Bandeira','general'],['location','📍','Local','general'],['home','🏠','Início','general'],
  ['globe','🌐','Internet','general'],['link','🔗','Link','general'],['paperclip','📎','Anexos','general'],
  ['printer','🖨️','Impressão','general'],['books','📚','Biblioteca','general'],['calendar','📅','Calendário','general'],
  ['folderBox','📦','Arquivos','general'],['trash','🗑️','Lixeira','general'],

  ['microphone','🎙️','Locução','audio'],['micHand','🎤','Microfone','audio'],['micStand','🎙','Microfone de estúdio','audio'],
  ['headphones','🎧','Pré-escuta','audio'],['earbuds','🎧','Fones','audio'],['speaker','🔊','Alto-falante','audio'],
  ['sound','🔉','Volume','audio'],['mute','🔇','Silêncio','audio'],['music','🎵','Música','audio'],
  ['musicNotes','🎶','Notas musicais','audio'],['vinyl','💿','Discos','audio'],['disc','📀','CD','audio'],
  ['radio','📻','Rádio','audio'],['antenna','📡','Transmissão','audio'],['bed','🎹','Trilhas','audio'],
  ['guitar','🎸','Guitarra','audio'],['drums','🥁','Bateria','audio'],['saxophone','🎷','Saxofone','audio'],
  ['trumpet','🎺','Trompete','audio'],['violin','🎻','Violino','audio'],['notes','🎼','Partitura','audio'],
  ['equalizer','🎚️','Equalizador','audio'],['mixer','🎛️','Mesa de áudio','audio'],['karaoke','🎤','Karaokê','audio'],
  ['dj','💽','DJ','audio'],['playlist','📑','Playlist','audio'],['flashback','📼','Flashback','audio'],
  ['sertanejo','🤠','Sertanejo','audio'],['rock','🤘','Rock','audio'],['international','🌎','Internacional','audio'],

  ['arrowLeft','⬅️','Esquerda','arrows'],['arrowRight','➡️','Direita','arrows'],
  ['arrowUp','⬆️','Acima','arrows'],['arrowDown','⬇️','Abaixo','arrows'],
  ['arrowUpLeft','↖️','Diagonal superior E','arrows'],['arrowUpRight','↗️','Diagonal superior D','arrows'],
  ['arrowDownLeft','↙️','Diagonal inferior E','arrows'],['arrowDownRight','↘️','Diagonal inferior D','arrows'],
  ['leftCurve','↩️','Retornar','arrows'],['rightCurve','↪️','Encaminhar','arrows'],
  ['back','🔙','Voltar','arrows'],['forward','🔜','Avançar','arrows'],
  ['rewind','⏪','Retroceder','arrows'],['fastForward','⏩','Adiante','arrows'],
  ['play','▶️','PLAY','arrows'],['pause','⏸️','Pausa','arrows'],['next','⏭️','Próximo','arrows'],
  ['previous','⏮️','Anterior','arrows'],['stop','⏹️','Parar','arrows'],
  ['repeat','🔁','Repetição','arrows'],['shuffle','🔀','Aleatório','arrows'],
  ['target','🎯','Centralizar','arrows'],['upTop','⏫','Subir rápido','arrows'],['downBottom','⏬','Descer rápido','arrows'],

  ['commercial','📣','Comercial','programs'],['news','📰','Notícias','programs'],['podcast','🎙','Podcast','programs'],
  ['sports','🏆','Esporte','programs'],['soccer','⚽','Futebol','programs'],['basketball','🏀','Basquete','programs'],
  ['volleyball','🏐','Vôlei','programs'],['trophy','🏅','Prêmio','programs'],
  ['clock','🕒','Hora certa','programs'],['timer','⏰','Despertador','programs'],['bell','🔔','Aviso sonoro','programs'],
  ['phone','📞','Telefone','programs'],['mobile','📱','Celular','programs'],['message','💬','Mensagem','programs'],
  ['mail','✉️','E-mail','programs'],['camera','📷','Fotografia','programs'],['video','🎥','Vídeo','programs'],
  ['live','🔴','Ao vivo','programs'],['sun','☀️','Sol','programs'],['moon','🌙','Lua','programs'],
  ['sunrise','🌅','Manhã','programs'],['rain','🌧️','Chuva','programs'],['cloud','☁️','Nuvens','programs'],
  ['car','🚗','Trânsito','programs'],['tractor','🚜','Rural','programs'],['coffee','☕','Café','programs'],
  ['school','🏫','Educação','programs'],['hospital','🏥','Saúde','programs'],['police','🚓','Segurança','programs'],

  ['santa','🎅','Papai Noel','seasonal'],['mrsClaus','🤶','Mamãe Noel','seasonal'],
  ['christmasTree','🎄','Árvore de Natal','seasonal'],['present','🎁','Presente','seasonal'],
  ['snowflake','❄️','Floco de neve','seasonal'],['snowman','☃️','Boneco de neve','seasonal'],
  ['christmasBell','🔔','Sino de Natal','seasonal'],['fireworks','🎆','Fogos','seasonal'],
  ['party','🎉','Festa','seasonal'],['balloons','🎈','Balões','seasonal'],
  ['confetti','🎊','Comemoração','seasonal'],['birthday','🎂','Aniversário','seasonal'],
  ['pumpkin','🎃','Abóbora','seasonal'],['ghost','👻','Fantasma','seasonal'],
  ['easter','🐰','Páscoa','seasonal'],['egg','🥚','Ovo','seasonal'],
  ['flower','🌺','Flor','seasonal'],['rose','🌹','Rosa','seasonal'],
  ['beach','🏖️','Praia','seasonal'],['summer','🌞','Verão','seasonal'],
  ['carnival','🎭','Carnaval','seasonal'],['wedding','💍','Casamento','seasonal'],
  ['mother','👩','Dia das Mães','seasonal'],['father','👨','Dia dos Pais','seasonal']
 ];
 const iconGroups=[['all','Todos'],['general','Geral'],['audio','Áudio e música'],['arrows','Setas e comandos'],['programs','Programas'],['seasonal','Datas especiais']];
 const symbols=Object.fromEntries(choices.map(([key,symbol])=>[key,symbol]));
 const normalize=path=>String(path||'').replace(/[\\/]+/g,'/').replace(/\/$/,'').toLocaleLowerCase('pt-BR');
 const inferred=(path,kind)=>{
  const key=normalize(path).split('/').at(-1)?.normalize('NFD').replace(/[\u0300-\u036f]/g,'')||'';
  if(/locuc|voz|voice|narrac/.test(key))return 'microphone';
  if(/comerc|publicidade|anunci/.test(key))return 'commercial';
  if(/notic|boletim|jornal/.test(key))return 'news';
  if(/trilha|bed|bgm/.test(key))return 'bed';
  if(/vinhet|jingle/.test(key))return 'radio';
  if(/musica|music|sertanejo/.test(key))return 'music';
  if(/esporte/.test(key))return 'sports';
  const byKind={voice:'microphone',tts:'microphone',music:'music',commercial:'commercial',news:'news',bed:'bed',jingle:'radio'};
  return byKind[kind]||'folder';
 };
 function chosen(path,kind,inherit=true){
  if(!path)return 'folder';
  const overrides=state?.folderIcons||{},needle=normalize(path), exact=overrides[needle];
  if(exact&&symbols[exact])return exact;
  if(inherit){let best='',answer='';for(const [key,id] of Object.entries(overrides)){
   const parent=normalize(key);
   if(symbols[id]&&needle.startsWith(parent+'/')&&parent.length>best.length){best=parent;answer=id}
  }if(answer)return answer}
  return inferred(path,kind);
 }
 function icon(path,kind){return `<span class="catarina-folder-glyph" aria-hidden="true">${symbols[chosen(path,kind)]}</span>`}
 function markup(path,directory){
  const key=directory?chosen(path):chosen(path.slice(0,Math.max(path.lastIndexOf('/'),path.lastIndexOf('\\'))),$('explorerKind')?.value);
  const symbol=symbols[key]||'📁';
  return `<span class="catarina-file-glyph ${directory?'folder-glyph':'audio-glyph'}" aria-hidden="true">${symbol}</span>`;
 }
 window.catarinaFolderIcons={icon,markup,chosen,choices};
 const dialog=document.createElement('dialog');dialog.id='folderIconDialog';dialog.className='folder-icon-dialog';
 dialog.innerHTML='<div class="dialog-head"><div><span class="eyebrow">PERSONALIZAR PASTA</span><h2>Ícone para a pasta e seus áudios</h2></div><button type="button" id="folderIconClose" title="Fechar">×</button></div><p id="folderIconTarget" class="muted"></p><label class="folder-icon-search-label">Pesquisar entre os ícones<input id="folderIconSearch" type="search" placeholder="Ex.: microfone, seta, Natal, futebol…" autocomplete="off"></label><div id="folderIconCategories" class="folder-icon-categories" aria-label="Categorias de ícones"></div><div id="folderIconCount" class="folder-icon-count" aria-live="polite"></div><div id="folderIconChoices" class="folder-icon-choices"></div><div class="inline folder-icon-actions"><button type="button" id="folderIconRemove">Restaurar padrão</button><button type="button" class="primary" id="folderIconSave">Salvar ícone</button></div><p class="muted">O ícone escolhido identifica a pasta, os áudios e as subpastas internas. Nenhum arquivo é alterado.</p>';
 document.body.append(dialog);
 const panel=document.createElement('article');panel.className='panel folder-icon-settings';
 panel.innerHTML='<div class="panel-head"><div><span class="eyebrow">ACERVO DE ÁUDIOS</span><h2>Ícones das pastas e arquivos</h2></div></div><div class="form-stack"><p>Personalize as pastas com microfones, setas, fones, símbolos de programas, Natal, festas e muitos outros. Use as categorias e a pesquisa para encontrar rapidamente. Os arquivos herdam o ícone da pasta.</p><label>Pasta para personalizar<select id="folderIconSettingsPath"></select></label><div class="inline"><button type="button" class="primary" id="folderIconSettingsOpen">🎨 Escolher ícone</button><button type="button" id="folderIconCurrent">Pasta aberta no navegador</button></div><small>Também é possível clicar com o botão direito numa pasta do acervo ou dos atalhos.</small></div>';
 const settings=document.querySelector('#folderSettingsSection')||document.querySelector('#view-settings .settings-grid');
 settings?.appendChild(panel);
 const quick=document.createElement('button');quick.id='explorerChangeIcon';quick.type='button';quick.textContent='🎨';quick.title='Alterar ícone da pasta aberta ou da pasta selecionada';quick.setAttribute('aria-label','Alterar ícone da pasta');
 document.querySelector('.explorer-tools')?.appendChild(quick);
 let active='',selected='folder',filterCategory='all',filterTerm='';
 function registeredPaths(){
  const all=new Map();for(const f of [...(state?.audioFolders||[]),...(state?.roots||[])])if(f.path)all.set(normalize(f.path),{path:f.path,name:f.name||folderName(f.path)});
  if(explorer?.path)all.set(normalize(explorer.path),{path:explorer.path,name:folderName(explorer.path)});
  return [...all.values()].sort((a,b)=>a.name.localeCompare(b.name,'pt-BR'));
 }
 function refreshSettings(){
  const sel=document.getElementById('folderIconSettingsPath');if(!sel)return;
  const last=sel.value;sel.innerHTML=registeredPaths().map(f=>`<option value="${esc(f.path)}">${esc(f.name)} · ${esc(f.path)}</option>`).join('');
  if([...sel.options].some(o=>o.value===last))sel.value=last;
 }
 function choose(path){
  if(!path){toast('Abra ou selecione uma pasta no acervo primeiro.',true);return}
  active=path;selected=chosen(path,'',false);filterCategory='all';filterTerm='';dialog.querySelector('#folderIconTarget').textContent=path;dialog.querySelector('#folderIconSearch').value='';
  draw();dialog.showModal();
 }
 function draw(){
  const fold=text=>String(text).normalize('NFD').replace(/[\u0300-\u036f]/g,'').toLocaleLowerCase('pt-BR');
  const result=choices.filter(([id,,name,group])=>(filterCategory==='all'||group===filterCategory)&&(!filterTerm||fold(id+' '+name).includes(fold(filterTerm))));
  dialog.querySelector('#folderIconCategories').innerHTML=iconGroups.map(([id,name])=>`<button type="button" data-icon-category="${id}" class="${filterCategory===id?'active':''}" aria-pressed="${filterCategory===id}">${name}</button>`).join('');
  dialog.querySelector('#folderIconCount').textContent=result.length+' de '+choices.length+' ícones';
  dialog.querySelector('#folderIconChoices').innerHTML=result.length?result.map(([id,symbol,name])=>`<button type="button" data-choose-icon="${id}" class="${selected===id?'active':''}" aria-pressed="${selected===id}" title="${esc(name)}"><span>${symbol}</span><small>${esc(name)}</small></button>`).join(''):'<p class="muted folder-icon-no-results">Nenhum ícone encontrado. Tente outro termo ou escolha Todas as categorias.</p>';
 }
 async function save(value){
  if(!active)return;
  await api('files/icon',{path:active,icon:value});
  state.folderIcons=state.folderIcons||{};
  if(value)state.folderIcons[normalize(active)]=value;else delete state.folderIcons[normalize(active)];
  renderExplorer();window.catarinaQueueIconRefresh?.();refreshSettings();dialog.close();toast(value?'Ícone personalizado e salvo.':'Ícone original restaurado.');
 }
 dialog.addEventListener('click',async e=>{
  const btn=e.target.closest('button');if(!btn)return;
  if(btn.dataset.iconCategory){filterCategory=btn.dataset.iconCategory;draw();return}
  if(btn.dataset.chooseIcon){selected=btn.dataset.chooseIcon;draw();return}
  if(btn.id==='folderIconClose'){dialog.close();return}
  try{if(btn.id==='folderIconSave')await save(selected);if(btn.id==='folderIconRemove')await save('')}
  catch(error){toast(error.message,true)}
 });
 dialog.querySelector('#folderIconSearch').addEventListener('input',e=>{filterTerm=e.target.value.trim();draw()});
 document.addEventListener('contextmenu',e=>{
  const root=e.target.closest('#explorerRoots [data-folder]'),item=e.target.closest('#explorerItems .directory[data-file]');
  if(!root&&!item)return;e.preventDefault();choose(root?.dataset.folder||item?.dataset.file);
 });
 document.addEventListener('click',e=>{
  const btn=e.target.closest('button');if(!btn)return;
  if(btn.id==='explorerChangeIcon'){
   const selectedFolder=explorer.items.find(f=>f.directory&&explorer.selected.has(f.path));choose(selectedFolder?.path||explorer.path);
  }
  if(btn.id==='folderIconSettingsOpen')choose(document.getElementById('folderIconSettingsPath').value);
  if(btn.id==='folderIconCurrent')choose(explorer.path);
 });
 const oldRender=renderSettings;
 renderSettings=function(){oldRender();refreshSettings()};
})();
