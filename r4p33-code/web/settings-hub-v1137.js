'use strict';
// Operator-focused navigation: moves existing panels, NOT forms or values.
// Registered event listeners, IDs, playback configuration and saved codes
// remain exactly as they were before this reorganization.
(()=>{
 const settings=document.getElementById('view-settings');if(!settings||settings.querySelector('#settingsHubV1137'))return;
 const key='catarina.settings.section.v1137',subKey='catarina.settings.folders.v1137';
 const safelyRead=(name,fallback)=>{try{return localStorage.getItem(name)||fallback}catch{return fallback}};
 const safelyWrite=(name,value)=>{try{localStorage.setItem(name,value)}catch{}};
 const definitions=[
  ['appearance','🎨 Aparência','Personalize cores, painéis, botões e medidores.'],
  ['folders','📁 Pastas e códigos','Organize pastas, códigos para TXT, atalhos e ícones num só lugar.'],
  ['audio','🎚 Áudio e transmissão','Regule reprodução, saídas, transições, VU, RDS e WASAPI.'],
  ['program','📋 Programação','Defina regras da grade, comandos e atalhos operacionais.'],
  ['voices','🎙 Voz e inteligência','Configure a hora certa e acesse os locutores TTS e o Locutor Inteligente.'],
  ['system','⚙ Sistema','Gerencie backup, tempo, funcionamento e demais opções de manutenção.']
 ];
 const existing=[...settings.children];
 const hub=document.createElement('section');hub.id='settingsHubV1137';hub.className='settings-hub';
 const tabs=document.createElement('div');tabs.className='settings-hub-nav';tabs.setAttribute('role','tablist');tabs.setAttribute('aria-label','Assuntos dos ajustes');
 const panes={};
 for(const [id,label,description] of definitions){
  const btn=document.createElement('button');btn.type='button';btn.id='settingsHubTab-'+id;btn.textContent=label;btn.dataset.hubTab=id;btn.setAttribute('role','tab');btn.setAttribute('aria-controls','settingsHubPane-'+id);
  tabs.append(btn);
  const pane=document.createElement('section');pane.id='settingsHubPane-'+id;pane.className='settings-hub-pane';pane.setAttribute('role','tabpanel');pane.setAttribute('aria-labelledby',btn.id);
  const intro=document.createElement('div');intro.className='settings-hub-intro';
  const h=document.createElement('h2');h.textContent=label;const p=document.createElement('p');p.textContent=description;intro.append(h,p);pane.append(intro);panes[id]=pane;
 }
 settings.append(hub);hub.append(tabs,...definitions.map(([id])=>panes[id]));

 // Appearance-related controls were previously scattered inside the audio
 // form. These two modules only use local preferences and can be moved.
 const toggle=settings.querySelector('.v56-appearance-setting');if(toggle)panes.appearance.append(toggle);
 const vu=settings.querySelector('.vu-settings-panel');if(vu)panes.appearance.append(vu);

 // The old settings-grid stays in the DOM for compatibility with earlier
 // modules, but backup belongs to System, not to the audio mixer.
 const grid=settings.querySelector('.settings-grid');
 const dataCard=grid&&[...grid.children].find(node=>node.querySelector('.panel-head h2')?.textContent.trim()==='Dados e operação');
 if(dataCard)panes.system.append(dataCard);

 for(const child of existing){
  if(child===hub||!child.isConnected)continue;
  let type='system';
  if(child.id==='folderSettingsSection')type='folders';
  else if(child.id==='appearanceSettingsPanel'||child.classList.contains('appearance-settings'))type='appearance';
  else if(child.id==='clockSettingsPanel'||child.classList.contains('chorus-settings'))type='voices';
  else if(child.classList.contains('grade-rules-panel')||child.classList.contains('playout-shortcuts-settings'))type='program';
  else if(child===grid||child.classList.contains('routing-panel')||child.classList.contains('native-advanced-settings')||/native-|wasapi-/i.test(child.className))type='audio';
  else if(child.classList.contains('weather-settings'))type='system';
  panes[type].append(child);
 }

 // All radio folder mechanisms remain distinct in data, yet are now side by
 // side in one administrative task, with their purpose clearly explained.
 const folderSection=settings.querySelector('#folderSettingsSection');
 if(folderSection){
  // Codes and recorded/TTS variants belong to the single registration area.
  // Catarina MAPA, not the playout application, owns their insertion times.
  const commercialRegistry=document.getElementById('commercialRegistryPanel');
  if(commercialRegistry)folderSection.append(commercialRegistry);
  const folderDefs=[
   ['coded','Pastas com código','Use um código como GAUCHA ou VINHETAS na GRADE/MAPA. O sorteio fica dentro da pasta.',['.folders-panel']],
   ['shortcuts','Atalhos do locutor','Para aparecer no Estúdio, sem precisar de código de programação.',['.studio-folder-settings']],
   ['files','Códigos individuais','Um código identifica um arquivo específico; selecione o áudio e edite seu código.',['.explorer-admin-settings','.catalog-details']],
   ['commercial','Comerciais C000–C999','Cadastre os códigos e arquivos dos anunciantes; os horários e a ordem ficam no Catarina MAPA.',['#commercialRegistryPanel']],
   ['defaults','Pastas prontas','GRADE, MAPA e o acervo padrão da instalação.',['.media-default-paths']],
   ['icons','Ícones das pastas','Escolha símbolos para identificar as pastas e áudios.',['.folder-icon-settings']]
  ];
  const nav=document.createElement('div');nav.className='folder-admin-nav';nav.setAttribute('role','tablist');nav.setAttribute('aria-label','Cadastro de pastas e códigos');
  const notice=document.createElement('p');notice.className='folder-admin-explain';notice.textContent='Escolha o tipo de cadastro abaixo. Pastas com código e atalhos são usos diferentes; nenhum registro será apagado nem convertido.';
  const inner={};
  for(const [id,label,description,selectors] of folderDefs){
   const button=document.createElement('button');button.type='button';button.dataset.folderTab=id;button.id='folderAdminTab-'+id;button.textContent=label;button.setAttribute('role','tab');button.setAttribute('aria-controls','folderAdminPane-'+id);nav.append(button);
   const pane=document.createElement('section');pane.id='folderAdminPane-'+id;pane.className='folder-admin-pane';pane.setAttribute('role','tabpanel');pane.setAttribute('aria-labelledby',button.id);
   const explain=document.createElement('p');explain.className='folder-admin-explain';explain.textContent=description;pane.append(explain);
   for(const selector of selectors){const panel=folderSection.querySelector(selector);if(panel)pane.append(panel)}
   inner[id]=pane;
  }
  const extras=[...folderSection.children].filter(el=>!Object.values(inner).includes(el));
  for(const element of extras)inner.shortcuts.append(element);
  folderSection.append(nav,notice,...folderDefs.map(([id])=>inner[id]));
  function folderTab(id,resetScroll=false){
   if(!inner[id])id='coded';
   for(const [name,pane] of Object.entries(inner)){
    const active=name===id;pane.hidden=!active;
    const btn=nav.querySelector('[data-folder-tab="'+name+'"]');btn.setAttribute('aria-selected',String(active));btn.tabIndex=active?0:-1;
   }
   safelyWrite(subKey,id);
   if(resetScroll){const scroll=settings.closest('.studio-menu-content-body');if(scroll)scroll.scrollTop=0}
  }
  nav.addEventListener('click',event=>{const btn=event.target.closest('[data-folder-tab]');if(btn)folderTab(btn.dataset.folderTab,true)});
  nav.addEventListener('keydown',event=>{
   if(!['ArrowLeft','ArrowRight','Home','End'].includes(event.key))return;
   const items=[...nav.querySelectorAll('[data-folder-tab]')],index=items.indexOf(document.activeElement);if(index<0)return;
   const next=event.key==='Home'?0:event.key==='End'?items.length-1:(index+(event.key==='ArrowRight'?1:-1)+items.length)%items.length;
   event.preventDefault();folderTab(items[next].dataset.folderTab,true);items[next].focus();
  });
  folderTab(safelyRead(subKey,'coded'));
 }

 const links=document.createElement('div');links.className='settings-link-actions';
 for(const [target,label] of [['voices','Abrir Locutores TTS'],['smart','Abrir Locutor Inteligente']]){
  const btn=document.createElement('button');btn.type='button';btn.dataset.hubView=target;btn.textContent='↗ '+label;links.append(btn);
 }
 panes.voices.querySelector('.settings-hub-intro').after(links);

 const restartCard=document.createElement('article');
 restartCard.className='panel settings-restart-card';
 restartCard.innerHTML='<div class="panel-head"><div><span class="eyebrow">MANUTENÇÃO</span><h2>Reiniciar Catarina Automação</h2></div></div><div class="form-stack"><p>Fecha e abre novamente o programa usando a mesma configuração de inicialização. Use quando precisar recuperar a interface ou os dispositivos sem procurar o executável no Windows.</p><button type="button" id="settingsRestartApp" class="primary">↻ Reiniciar programa</button><small>A reprodução em andamento será interrompida durante o reinício.</small></div>';
 if(dataCard)dataCard.after(restartCard);else panes.system.append(restartCard);
 const restartButton=restartCard.querySelector('#settingsRestartApp');
 restartButton?.addEventListener('click',async event=>{
  const button=event.currentTarget;
  if(!await appConfirm('Reiniciar o Catarina Automação agora? Qualquer áudio em reprodução será interrompido e o programa abrirá novamente.',{title:'Reiniciar Catarina Automação',danger:true,confirmLabel:'Reiniciar'}))return;
  button.disabled=true;button.textContent='↻ Reiniciando…';
  try{
   await api('restart',{});
   toast('Reiniciando Catarina Automação…');
   setTimeout(()=>{try{window.close()}catch{}},180);
  }catch(error){
   button.disabled=false;button.textContent='↻ Reiniciar programa';
   toast('Não foi possível reiniciar: '+error.message,true);
  }
 });
 links.addEventListener('click',event=>{
  const btn=event.target.closest('[data-hub-view]');if(btn&&typeof showView==='function')void showView(btn.dataset.hubView);
 });

 function selectTab(id,resetScroll=false){
  if(!panes[id])id='appearance';
  for(const [name,pane] of Object.entries(panes)){
   const active=name===id;pane.hidden=!active;
   const btn=tabs.querySelector('[data-hub-tab="'+name+'"]');btn.setAttribute('aria-selected',String(active));btn.tabIndex=active?0:-1;
  }
  safelyWrite(key,id);
  if(resetScroll){const scroll=settings.closest('.studio-menu-content-body');if(scroll)scroll.scrollTop=0}
 }
 tabs.addEventListener('click',event=>{const btn=event.target.closest('[data-hub-tab]');if(btn)selectTab(btn.dataset.hubTab,true)});
 tabs.addEventListener('keydown',event=>{
  if(!['ArrowLeft','ArrowRight','Home','End'].includes(event.key))return;
  const items=[...tabs.querySelectorAll('[data-hub-tab]')],index=items.indexOf(document.activeElement);if(index<0)return;
  const next=event.key==='Home'?0:event.key==='End'?items.length-1:(index+(event.key==='ArrowRight'?1:-1)+items.length)%items.length;
  event.preventDefault();selectTab(items[next].dataset.hubTab,true);items[next].focus();
 });
 selectTab(safelyRead(key,'appearance'));
 window.catarinaSettingsHub={selectTab,panes};
})();
