'use strict';
// R4P6: Logo da estação sem comandos no Estúdio. Toda alteração permanece
// exclusivamente em Ajustes → Aparência e no diretório atual de dados.
(() => {
 const hub=window.catarinaSettingsHub;
 const header=document.querySelector('.topbar .studio-header-actions');
 if(!hub?.panes?.appearance||!header||document.getElementById('studioRadioLogo'))return;

 const logo=document.createElement('img');
 logo.id='studioRadioLogo';
 logo.className='studio-radio-logo';
 logo.alt='Logo da emissora';
 logo.decoding='async';
 logo.draggable=false;
 logo.hidden=true;
 const titles=header.querySelector('.studio-header-titles');
 header.insertBefore(logo,titles||header.firstChild);

 const panel=document.createElement('article');
 panel.className='panel studio-logo-settings';
 panel.id='studioLogoSettings';
 panel.innerHTML=`
  <div class="panel-head"><div><span class="eyebrow">IDENTIDADE DA EMISSORA</span><h2>Logo no cabeçalho do Estúdio</h2></div></div>
  <div class="studio-logo-settings-body">
   <p>Escolha uma imagem PNG, de preferência com fundo transparente. Ela aparece ao lado de “Central de operação · Estúdio”, sem botões ou comandos sobre a logo.</p>
   <div class="studio-logo-settings-preview"><img id="studioLogoPreview" alt="Prévia da logo escolhida" hidden><span id="studioLogoEmpty">Nenhuma logo cadastrada.</span></div>
   <label class="studio-logo-file-label" for="studioLogoFile">Imagem PNG (até 2 MB, máximo 2048 × 2048 pixels)</label>
   <input id="studioLogoFile" type="file" accept="image/png,.png">
   <div class="inline studio-logo-settings-actions"><button class="primary" type="button" id="studioLogoSave" disabled>Salvar logo</button><button type="button" id="studioLogoRemove">Remover logo</button></div>
   <p id="studioLogoMessage" class="muted" role="status" aria-live="polite">A imagem ficará salva no perfil de dados do aplicativo, inclusive após fechar o programa.</p>
  </div>`;
 hub.panes.appearance.append(panel);

 const pick=panel.querySelector('#studioLogoFile');
 const save=panel.querySelector('#studioLogoSave');
 const remove=panel.querySelector('#studioLogoRemove');
 const preview=panel.querySelector('#studioLogoPreview');
 const empty=panel.querySelector('#studioLogoEmpty');
 const message=panel.querySelector('#studioLogoMessage');
 let draftURL='';
 let stored=false;

 function setPreview(src){
  preview.hidden=!src;
  empty.hidden=!!src;
  if(src)preview.src=src;
  else preview.removeAttribute('src');
 }
 function discardDraft(){
  if(draftURL)URL.revokeObjectURL(draftURL);
  draftURL='';
 }
 async function refreshLogo(){
  const url='/api/studio-logo?rev='+Date.now();
  try{
   const response=await fetch(url,{credentials:'same-origin',cache:'no-store'});
   if(!response.ok){if(response.status!==404)throw new Error('Falha ao consultar a logo.');stored=false;logo.hidden=true;logo.removeAttribute('src');setPreview('');remove.disabled=true;return;}
   stored=true;
   logo.src=url;
   logo.hidden=false;
   setPreview(url);
   remove.disabled=false;
  }catch(e){message.textContent=e.message||'Não foi possível carregar a logo.';}
 }

 pick.addEventListener('change',()=>{
  discardDraft();
  const file=pick.files?.[0];
  save.disabled=true;
  if(!file){setPreview(stored?logo.src:'');return;}
  if(!/^image\/png$/i.test(file.type)&&!file.name.toLowerCase().endsWith('.png')){
   message.textContent='Escolha uma imagem PNG.';pick.value='';setPreview(stored?logo.src:'');return;
  }
  if(file.size<=0||file.size>2*1024*1024){
   message.textContent='A imagem deve ter até 2 MB.';pick.value='';setPreview(stored?logo.src:'');return;
  }
  draftURL=URL.createObjectURL(file);
  setPreview(draftURL);
  save.disabled=false;
  message.textContent='Prévia selecionada. Clique em Salvar logo para aplicar ao Estúdio.';
 });
 save.addEventListener('click',async()=>{
  const file=pick.files?.[0];if(!file)return;
  save.disabled=true;
  const form=new FormData();form.append('logo',file,file.name);
  try{
   await api('studio-logo',form);
   discardDraft();pick.value='';
   await refreshLogo();
   message.textContent='Logo salva! Ela aparece no Estúdio sem botões sobre a imagem.';
   if(typeof toast==='function')toast('Logo do Estúdio atualizada.');
  }catch(e){message.textContent=e.message||'Erro ao salvar a logo.';save.disabled=false;}
 });
 remove.addEventListener('click',async()=>{
  if(!stored)return;
  remove.disabled=true;
  try{
   await api('studio-logo',undefined,{method:'DELETE'});
   discardDraft();pick.value='';save.disabled=true;
   await refreshLogo();
   message.textContent='Logo removida. O cabeçalho original foi restaurado.';
   if(typeof toast==='function')toast('Logo do Estúdio removida.');
  }catch(e){message.textContent=e.message||'Erro ao remover a logo.';remove.disabled=false;}
 });
 refreshLogo();
})();
