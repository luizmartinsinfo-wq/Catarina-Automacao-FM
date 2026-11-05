/* v0.71: uses configured Windows folders directly, without queue/import mutations. */
(()=>{
 'use strict';
 const panel=document.querySelector('.native-grade-rehearsal');
 if(!panel)return;
 const area=document.createElement('div');
 area.className='form-stack';
 area.innerHTML=`<hr><h3>Ouvir diretamente das pastas cadastradas</h3>
 <p class="muted">As pastas da v0.63 e dos testes anteriores são localizadas automaticamente, sem copiar ou alterar seus cadastros. A lista inclui MP3 de subpastas. Não adiciona nem remove itens da grade.</p>
 <label>Pasta cadastrada<select id="nativeFolderChoice"></select></label>
 <label>Começar na música<select id="nativeFolderTrack"></select></label>
 <label>Quantidade de MP3 consecutivos<select id="nativeFolderCount"><option value="1">Somente esta música</option><option value="3">3 músicas</option><option value="5" selected>Até 5 músicas</option></select></label>
 <div class="inline"><button type="button" id="nativeFolderRefresh">Atualizar pastas</button><button type="button" id="nativeFolderPlay">▶ Ensaiar da pasta</button></div>
 <small class="muted" id="nativeFolderResult">Carregue as pastas para começar.</small>`;
 panel.querySelector('.form-stack')?.append(area);
 const $=id=>document.getElementById(id);
 const esc=s=>String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
 let folders=[];
 const result=s=>{$('nativeFolderResult').textContent=s};
 const selected=()=>folders.find(f=>String(f.index)===$('nativeFolderChoice').value);
 const renderFiles=()=>{
  const f=selected();
  const previous=$('nativeFolderTrack').value;
  $('nativeFolderTrack').innerHTML=(f?.files||[]).map(file=>`<option value="${file.index}">${esc(file.name.replace(/\.mp3$/i,''))}</option>`).join('');
  if(f?.files?.some(file=>String(file.index)===previous))$('nativeFolderTrack').value=previous;
  result(f?`${f.files.length} MP3 encontrado(s) em ${f.name} (${f.source}). ${f.files.length?'':'Se esta pasta contém arquivos, confira se a unidade de disco está conectada.'}`:'Nenhuma pasta cadastrada nos perfis locais foi encontrada. Cadastre uma pasta em Ajustes ou confira a instalação anterior.');
 };
 const refresh=async()=>{
  try{
   const previous=$('nativeFolderChoice').value;
   const data=await api('native-folders');
   folders=data.folders||[];
   $('nativeFolderChoice').innerHTML=folders.map(f=>`<option value="${f.index}">${esc(f.name)} — ${esc(f.source)} (${f.files.length} MP3)</option>`).join('');
   if(folders.some(f=>String(f.index)===previous))$('nativeFolderChoice').value=previous;
   renderFiles();
  }catch(error){result('Erro ao listar pastas: '+error.message)}
 };
 $('nativeFolderChoice').addEventListener('change',renderFiles);
 $('nativeFolderRefresh').addEventListener('click',refresh);
 $('nativeFolderPlay').addEventListener('click',async()=>{
  $('nativeFolderPlay').disabled=true;
  try{
   const folder=selected();
   const start=Number($('nativeFolderTrack').value);
   if(!folder?.files?.length||!folder.files[start])throw Error('Escolha uma pasta com MP3 e uma música.');
   const device=Number($('nativeGradeDevice').value);
   if(!device)throw Error('Escolha a placa no Canal 3.');
   const limit=Number($('nativeFolderCount').value)||1;
   const items=folder.files.slice(start,start+limit);
   const payload=file=>({folderIndex:folder.index,fileIndex:file.index,fileName:file.name});
   await api('native-grade-test',{action:'playfolder',device,...payload(items[0])});
   await api('native-grade-test',{action:'volume',volume:Number($('nativeGradeVolume').value)});
   const fade=Math.min(15,Math.max(0,Number($('nativeGradeFade').value)||0));
   for(const item of items.slice(1))await api('native-grade-test',{action:'autoqueuefolder',fadeSec:fade,...payload(item)});
   result('Ensaio da pasta iniciado: '+items.map(x=>x.name).join(' → ')+'. Use Pausar/Retomar e Parar no Canal 3.');
  }catch(e){result('Erro ao iniciar da pasta: '+e.message)}
  finally{$('nativeFolderPlay').disabled=false}
 });
 document.querySelector('.nav[data-view="settings"]')?.addEventListener('click',refresh);
})();
