'use strict';
// Live appearance preferences belong to this Windows installation, never to
// the playback engine or its audio output / emergency status indicators.
(()=>{
 const settings=document.getElementById('view-settings');if(!settings)return;
 const storageKey='catarina.appearance.v1137',favoritesKey='catarina.appearance.favorites.v1137';
 const keys=['background','chrome','panel','header','input','text','muted','accent','line','onAccent','queue','carts','files','mixer','play','next','pause','center'];
 const defaults={background:'#0e1115',chrome:'#11171e',panel:'#181d24',header:'#24434a',input:'#1c2930',text:'#eef2f5',muted:'#afbcc5',accent:'#51dfbc',line:'#3d5560',onAccent:'#08251d',queue:'#6aba8f',carts:'#4ed1b5',files:'#73bddb',mixer:'#c89a61',play:'#174b3c',next:'#554027',pause:'#61417e',center:'#20516a'};
 const presets={
  original:{name:'Original Catarina',colors:{...defaults}},
  azul:{name:'Azul Estúdio',colors:{...defaults,background:'#101a2b',chrome:'#13253c',panel:'#182e46',header:'#244463',input:'#152b42',text:'#f0f7ff',muted:'#b4c8e0',accent:'#5bc9f7',line:'#426180',onAccent:'#08233b',queue:'#3b8ecb',files:'#6fbfff',carts:'#53b9e6',mixer:'#89b7da',play:'#236e9b',next:'#576b93',pause:'#6860a4',center:'#19679f'}},
  verde:{name:'Verde Catarina',colors:{...defaults,background:'#0c1c17',chrome:'#102b22',panel:'#19362b',header:'#24513e',input:'#153327',text:'#eafff2',muted:'#b2dec9',accent:'#68e4a8',line:'#427862',onAccent:'#123023',queue:'#5ad199',files:'#78bba8',carts:'#6dddaf',mixer:'#bed48b',play:'#267e58',next:'#637946',pause:'#6b5e95',center:'#306d67'}},
  grafite:{name:'Grafite',colors:{...defaults,background:'#111416',chrome:'#1c2327',panel:'#232a30',header:'#353d43',input:'#1e262b',text:'#f1f3f5',muted:'#bdc6cd',accent:'#c2d2d8',line:'#5c666e',onAccent:'#182027',queue:'#8ba6b4',files:'#91a2ad',carts:'#8da9aa',mixer:'#ac9c8b',play:'#3f6859',next:'#6c604f',pause:'#6b5d7d',center:'#485f79'}},
  claro:{name:'Claro',colors:{...defaults,background:'#e9f1f3',chrome:'#dce9ed',panel:'#f7fafb',header:'#d9e9e9',input:'#ffffff',text:'#1b3039',muted:'#455e69',accent:'#228d7d',line:'#a4b9c0',onAccent:'#ffffff',queue:'#2e9d82',files:'#418cad',carts:'#38a98e',mixer:'#b77d3a',play:'#21785b',next:'#956d37',pause:'#765198',center:'#307eab'}}
 };
 const groups=[
  ['Cores gerais',[['background','Fundo da tela'],['chrome','Barra e menu'],['panel','Painéis'],['header','Cabeçalhos'],['input','Campos'],['text','Textos'],['muted','Textos secundários'],['accent','Destaques'],['onAccent','Texto do destaque'],['line','Bordas']]],
  ['Módulos do estúdio',[['queue','Grade de programação'],['carts','Disparos rápidos'],['files','Pastas e arquivos'],['mixer','Volumes e níveis']]],
  ['Comandos da reprodução',[['play','PLAY / PAUSAR'],['next','PRÓXIMO'],['pause','PAUSA NA GRADE'],['center','CENTRALIZAR']]]
 ];
 const colorValid=value=>typeof value==='string'&&/^#[0-9a-f]{6}$/i.test(value);
 const safeColors=source=>Object.fromEntries(keys.map(k=>[k,colorValid(source?.[k])?source[k]:defaults[k]]));
 const readJSON=(name,fallback)=>{try{return JSON.parse(localStorage.getItem(name)||'null')??fallback}catch{return fallback}};
 const raw=readJSON(storageKey,null);
 let selected={preset:presets[raw?.preset]?raw.preset:raw?.preset==='custom'?'custom':'original',colors:safeColors(raw?.colors||defaults)};
 let favorites=readJSON(favoritesKey,[]);if(!Array.isArray(favorites))favorites=[];
 favorites=favorites.filter(x=>x&&typeof x.name==='string'&&x.name.trim()&&x.colors).map(x=>({name:x.name.slice(0,60),colors:safeColors(x.colors)}));
 const panel=document.createElement('article');panel.className='panel appearance-settings';panel.id='appearanceSettingsPanel';
 panel.innerHTML=`<div class="panel-head"><div><span class="eyebrow">SUA CARA NO ESTÚDIO</span><h2>Aparência e personalização</h2></div></div>
 <div class="form-stack"><p class="muted">As mudanças aparecem imediatamente, sem interromper o áudio. Os avisos de erro e o PARAR TUDO conservam suas cores de segurança.</p>
 <div id="themePresets" class="theme-presets" role="group" aria-label="Temas prontos"></div>
 ${groups.map(([title,fields])=>`<fieldset class="theme-color-group"><legend>${title}</legend><div class="theme-color-fields">${fields.map(([key,label])=>`<label>${label}<input type="color" data-theme-color="${key}" aria-label="Cor: ${label}"></label>`).join('')}</div></fieldset>`).join('')}
 <div class="theme-actions"><input id="themeFavoriteName" maxlength="60" placeholder="Nome do meu tema" aria-label="Nome do tema favorito"><button type="button" id="themeSaveFavorite">★ Salvar tema favorito</button></div>
 <div class="theme-actions"><select id="themeFavoriteList" aria-label="Temas favoritos salvos"></select><button type="button" id="themeApplyFavorite">Aplicar favorito</button><button type="button" id="themeRemoveFavorite">Excluir favorito</button></div>
 <div class="theme-actions"><button type="button" id="themeRestoreOriginal">↶ Restaurar cores originais</button><small>As cores e os favoritos ficam salvos neste computador.</small></div></div>`;
 settings.append(panel);
 const q=id=>panel.querySelector('#'+id);
 const presetButtons=q('themePresets');
 for(const [id,preset] of Object.entries(presets)){
  const button=document.createElement('button');button.type='button';button.className='theme-preset';button.dataset.themePreset=id;
  const label=document.createElement('strong');label.textContent=preset.name;
  const preview=document.createElement('span');preview.className='theme-preview';
  for(const key of ['background','panel','header','accent']){const swatch=document.createElement('i');swatch.style.background=preset.colors[key];preview.append(swatch)}
  button.append(preview,label);presetButtons.append(button);
 }
 function persist(){try{localStorage.setItem(storageKey,JSON.stringify(selected))}catch{}}
 function writeFavorites(){try{localStorage.setItem(favoritesKey,JSON.stringify(favorites))}catch{}}
 function apply(){
  const enabled=selected.preset!=='original';
  document.documentElement.classList.toggle('catarina-theme-active',enabled);
  document.documentElement.dataset.catarinaTheme=selected.preset;
  for(const key of keys){
   const field=panel.querySelector(`[data-theme-color="${key}"]`);
   if(field)field.value=selected.colors[key];
   document.documentElement.style.setProperty('--theme-'+key.replace(/[A-Z]/g,x=>'-'+x.toLowerCase()),selected.colors[key]);
  }
  const contrastColor=hex=>{
   const rgb=[1,3,5].map(i=>parseInt(hex.slice(i,i+2),16)/255);
   const relative=rgb.map(c=>c<=.04045?c/12.92:((c+.055)/1.055)**2.4);
   return relative[0]*.2126+relative[1]*.7152+relative[2]*.0722>.22?'#10232b':'#fffdf8';
  };
  for(const key of ['play','next','pause','center'])document.documentElement.style.setProperty('--theme-on-'+key,contrastColor(selected.colors[key]));
  for(const btn of presetButtons.querySelectorAll('[data-theme-preset]'))btn.setAttribute('aria-pressed',String(btn.dataset.themePreset===selected.preset));
  persist();
 }
 function renderFavorites(){
  const chooser=q('themeFavoriteList'),current=chooser.value;chooser.replaceChildren();
  const initial=document.createElement('option');initial.value='';initial.textContent='Selecione um tema salvo';chooser.append(initial);
  favorites.forEach((entry,index)=>{const opt=document.createElement('option');opt.value=String(index);opt.textContent=entry.name;chooser.append(opt)});
  if([...chooser.options].some(opt=>opt.value===current))chooser.value=current;
 }
 panel.addEventListener('input',event=>{
  const key=event.target.dataset.themeColor;
  if(!key||!keys.includes(key)||!colorValid(event.target.value))return;
  selected={preset:'custom',colors:{...selected.colors,[key]:event.target.value}};apply();
 });
 panel.addEventListener('click',async event=>{
  const button=event.target.closest('button');if(!button)return;
  if(button.dataset.themePreset){selected={preset:button.dataset.themePreset,colors:{...presets[button.dataset.themePreset].colors}};apply();return}
  if(button.id==='themeRestoreOriginal'){selected={preset:'original',colors:{...defaults}};apply();return}
  if(button.id==='themeSaveFavorite'){
   const name=q('themeFavoriteName').value.trim();if(!name){q('themeFavoriteName').focus();return}
   const existing=favorites.findIndex(entry=>entry.name.toLowerCase()===name.toLowerCase());
   if(existing>=0){if(!await appConfirm('Substituir o tema favorito “'+name+'”?',{title:'Substituir tema',confirmLabel:'Substituir'}))return;favorites[existing]={name,colors:{...selected.colors}}}
   else favorites.push({name,colors:{...selected.colors}});
   writeFavorites();renderFavorites();q('themeFavoriteName').value='';return;
  }
  if(button.id==='themeApplyFavorite'){
   const value=q('themeFavoriteList').value;if(value==='')return;
   const entry=favorites[Number(value)];if(!entry)return;
   selected={preset:'custom',colors:{...entry.colors}};apply();return;
  }
  if(button.id==='themeRemoveFavorite'){
   const value=q('themeFavoriteList').value;if(value==='')return;
   const index=Number(value),entry=favorites[index];if(!entry||!await appConfirm('Excluir somente o favorito “'+entry.name+'”?',{title:'Excluir tema',danger:true,confirmLabel:'Excluir'}))return;
   favorites.splice(index,1);writeFavorites();renderFavorites();return;
  }
 });
 renderFavorites();apply();
 window.catarinaAppearance={get current(){return {...selected,colors:{...selected.colors}}},presets:Object.keys(presets)};
})();
