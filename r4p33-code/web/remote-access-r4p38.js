'use strict';
// R4P38: local operator enables the LAN viewer; remote browsers are observers,
// not second audio playout engines.
(()=>{
 const remote=location.pathname==='/remote';
 const elem=id=>document.getElementById(id);
 if(remote){
  // A remote touch, keyboard shortcut or drag must never modify on-air state.
  document.addEventListener('click',event=>{
   if(event.target.closest('button,input,select,textarea,[role="button"],a')){
    event.preventDefault();event.stopImmediatePropagation();
   }
  },true);
  document.addEventListener('dragstart',event=>{event.preventDefault();event.stopImmediatePropagation()},true);
  document.addEventListener('keydown',event=>{
   if(['p','P','t','T','Delete',' ','Enter'].includes(event.key) &&
      !event.target.closest('input,textarea')){event.preventDefault();event.stopImmediatePropagation()}
  },true);
  window.catarinaRemotePaint=async()=>{
   if(!state)return;
   const active=Object.values(state.activePlaybacks||{}).sort((a,b)=>
    String(a.startedAt||'').localeCompare(String(b.startedAt||''))).at(-1);
   const title=active?.title||active?.code||'',artist=active?.artist||active?.source||'';
   if(active){
    if(elem('nowTitle'))elem('nowTitle').textContent=title;
    if(elem('nowArtist'))elem('nowArtist').textContent=artist;
    if(elem('nowKind'))elem('nowKind').textContent='ACOMPANHAMENTO REMOTO';
    if(elem('playStatus'))elem('playStatus').textContent=state.pauseHold?'PAUSADO':'TOCANDO NO ESTÚDIO';
    const anchor=elem('programAnchor');
    let row=elem('remoteCurrentTrack');
    if(anchor&&!row){
     row=document.createElement('div');
     row.id='remoteCurrentTrack';row.className='current-program-item';
     const tag=document.createElement('span');tag.className='current-indicator';tag.textContent='▶';
     const info=document.createElement('div');info.className='queue-info';
     const strong=document.createElement('strong'),small=document.createElement('small');
     info.append(strong,small);row.append(tag,info);anchor.after(row);
    }
    if(row){
     const strong=row.querySelector('strong'),small=row.querySelector('small');
     if(strong&&strong.textContent!==title)strong.textContent=title;
     if(small&&small.textContent!=='NO AR · '+artist)small.textContent='NO AR · '+artist;
    }
   }
   try{
    const response=await fetch('/api/native-program?status=1',{credentials:'same-origin'});
    if(!response.ok)return;
    const live=await response.json();
    if(live.playing&&live.trackName&&elem('nowTitle'))elem('nowTitle').textContent=live.trackName;
    if(live.playing&&elem('playStatus'))elem('playStatus').textContent=live.paused?'PAUSADO NO ESTÚDIO':'TOCANDO NO ESTÚDIO';
    if(live.playing&&elem('elapsed'))elem('elapsed').textContent=duration(live.elapsedSec);
    if(live.playing&&elem('remaining'))elem('remaining').textContent='−'+duration(live.remainingSec);
    if(live.playing&&elem('seekFill')&&Number(live.durationSec)>0)
     elem('seekFill').style.width=(100*live.elapsedSec/live.durationSec).toFixed(1)+'%';
   }catch{}
  };
  return;
 }
 function launch(){
  const nav=document.querySelector('.sidebar nav');
  if(!nav)return;
  const button=document.createElement('button');
  button.id='remoteAccessBtn';button.type='button';button.className='nav';
  button.innerHTML='<span aria-hidden="true">▣</span> Acesso remoto';
  nav.appendChild(button);
  const dialog=document.createElement('dialog');dialog.id='remoteAccessDialog';
  dialog.className='remote-access-dialog';
  dialog.innerHTML='<h2>Acesso remoto · R4P40</h2><p>Para espelhar a janela real no computador ou iPhone, ative o acesso e depois clique em Iniciar espelhamento. Na etapa atual, o espelho é somente para visualizar.</p><div id="remoteAccessStatus"></div><div id="remoteAccessLinks"></div><div class="remote-access-actions"><button type="button" id="remoteAccessStart">Ativar acesso</button><button type="button" id="remoteAccessStop">Desativar</button><button type="button" id="remoteAccessClose">Fechar</button></div><small>Para acesso pela internet será necessário configurar uma conexão VPN privada segura. Não abra a porta 18832 no roteador.</small>';
  document.body.appendChild(dialog);
  const status=elem('remoteAccessStatus'),links=elem('remoteAccessLinks');
  const paint=info=>{
   const on=!!info.enabled;
   status.textContent=on?'● Acesso local ativo · somente visualização':'○ Acesso remoto desativado';
   links.replaceChildren();
   const choices=[
    ...(info.screenUrls||[]).map(url=>({title:'Espelho real · iPhone e PC',url})),
    ...(info.urls||[]).map(url=>({title:'Painel de dados',url}))
   ];
   for(const {title,url} of choices){
    const row=document.createElement('div');row.className='remote-access-link';
    const label=document.createElement('span');label.className='remote-access-link-label';label.textContent=title;
    const input=document.createElement('input');input.readOnly=true;input.value=url;input.title='Endereço para abrir em outro aparelho na mesma rede';
    const copy=document.createElement('button');copy.type='button';copy.textContent='Copiar';
    copy.addEventListener('click',async()=>{try{await navigator.clipboard.writeText(url);copy.textContent='Copiado'}catch{input.select();document.execCommand('copy')}});
    row.append(label,input,copy);links.append(row);
   }
   elem('remoteAccessStart').disabled=on;
   elem('remoteAccessStop').disabled=!on;
  };
  const invoke=async action=>{
   try{status.textContent='Aguarde…';paint(await api('remote-access',{action}))}
   catch(error){status.textContent='Falha: '+error.message}
  };
  button.addEventListener('click',async()=>{
   dialog.showModal();
   try{paint(await api('remote-access'))}
   catch(error){status.textContent='Falha: '+error.message}
  });
  elem('remoteAccessStart').addEventListener('click',()=>invoke('start'));
  elem('remoteAccessStop').addEventListener('click',()=>invoke('stop'));
  elem('remoteAccessClose').addEventListener('click',()=>dialog.close());
 }
 if(document.readyState==='loading')document.addEventListener('DOMContentLoaded',launch,{once:true});
 else launch();
})();