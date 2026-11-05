'use strict';
// v0.56: reorganize the original controls. Moving the DOM nodes preserves
// their listeners, live playback state, keyboard bindings and PAUSA dragging.
(() => {
 const id=name=>document.getElementById(name);
 const queue=document.querySelector('.queue-panel');
 const head=queue?.querySelector('.panel-head');
 const actions=queue?.querySelector('.queue-head-actions');
 const tools=actions?.querySelector('.queue-tools-menu');
 if(!queue||!head||!actions||!tools)return;

 const paths={
  play:'<path d="M16 11 38 24 16 37Z" fill="currentColor" stroke="currentColor" stroke-linejoin="round" stroke-width="3"/>',
  next:'<path d="M8 13 25 24 8 35Z M23 13 39 24 23 35Z" fill="currentColor" stroke="currentColor" stroke-linejoin="round" stroke-width="2"/><path d="M41.5 11V37" fill="none" stroke="currentColor" stroke-width="2.5" stroke-linecap="round"/>',
  pause:'<rect x="11" y="9" width="9" height="30" rx="2.7" fill="currentColor"/><rect x="28" y="9" width="9" height="30" rx="2.7" fill="currentColor"/>',
  // Separate graphic for the draggable command. The main PLAY/PAUSE control
  // still uses the plain pause bars and must never look draggable.
  pauseDrag:'<rect x="5" y="6" width="8" height="25" rx="2.5" fill="currentColor"/><rect x="17" y="6" width="8" height="25" rx="2.5" fill="currentColor"/><path d="M31.5 42c-2.9 0-4.8-1.4-6.6-3.8l-5.5-7.3c-1.7-2.2 1.4-4.8 3.5-2.9l4.2 3.9V19c0-2.4 4.3-2.4 4.3 0v7.9c1.2-1.5 3.5-1 4.1.4 1.4-1.2 3.6-.6 4.1.7 2.1-.5 4.1.8 4.1 2.9v4.1c0 4.7-3.3 7-7.9 7Z" fill="#30273d" stroke="currentColor" stroke-width="2.3" stroke-linejoin="round" stroke-linecap="round"/>',
  center:'<path d="M9 18V10h9M30 10h8v8M38 30v8h-8M18 38h-9v-8" stroke="currentColor" stroke-width="3.4" fill="none" stroke-linecap="round" stroke-linejoin="round"/><circle cx="24" cy="24" r="6.5" stroke="currentColor" stroke-width="3.2" fill="none"/><path d="M24 12v5M24 31v5M12 24h5M31 24h5" stroke="currentColor" stroke-width="2.4" stroke-linecap="round"/>',
  stop:'<circle cx="24" cy="24" r="19" fill="none" stroke="currentColor" stroke-width="2.4" opacity=".5"/><rect x="15" y="15" width="18" height="18" rx="3" fill="currentColor"/>',
  automatic:'<path d="M13 15.5h20c4 0 6 2.5 6 6.5v4.5 M35 33H15c-4 0-6-2.5-6-6.5V22" fill="none" stroke="currentColor" stroke-width="3.2" stroke-linecap="round"/><path d="m32.8 22.7 6.2 6.4 6.1-6.4 M15.2 25.2 9 18.8l-6.1 6.4" fill="none" stroke="currentColor" stroke-width="3" stroke-linecap="round" stroke-linejoin="round"/><circle cx="24" cy="24" r="3.6" fill="currentColor"/>',
  back:'<path d="m22 12-12 12 12 12M11 24h27" fill="none" stroke="currentColor" stroke-width="4" stroke-linecap="round" stroke-linejoin="round"/>',
  forward:'<path d="m26 12 12 12-12 12M37 24H10" fill="none" stroke="currentColor" stroke-width="4" stroke-linecap="round" stroke-linejoin="round"/>',
  up:'<path d="m12 22 12-12 12 12M24 11v27" fill="none" stroke="currentColor" stroke-width="4" stroke-linecap="round" stroke-linejoin="round"/>',
  home:'<path d="M7 23 24 9l17 14M12 21v19h24V21M21 40V28h7v12" fill="none" stroke="currentColor" stroke-width="3" stroke-linecap="round" stroke-linejoin="round"/>'
 };
 const icon=name=>`<svg aria-hidden="true" class="v56-icon" viewBox="0 0 48 48" xmlns="http://www.w3.org/2000/svg">${paths[name]}</svg>`;
 const strip=document.createElement('div');strip.id='queueTransportV56';strip.className='queue-transport-v56';strip.setAttribute('role','group');strip.setAttribute('aria-label','Controles da programação');
 const buttons=[
  ['play','play','INICIAR','Iniciar ou retomar a programação'],
  ['next','next','PRÓXIMO','Passar ao próximo áudio'],
  ['queueQuickPause','pause','＋ PAUSA NA GRADE','Clique para inserir @PAUSA depois do áudio selecionado ou arraste para a posição desejada na grade'],
  ['backToCurrent','center','CENTRALIZAR','Centralizar o item atual na grade · atalho T'],
  ['stop','stop','PARAR TUDO','Parar todas as reproduções']
 ];
 for(const [name,picture,label,hint] of buttons){
  const button=id(name);if(!button)continue;
  button.classList.add('v56-command',`v56-command-${picture}`);
  button.innerHTML=icon(name==='queueQuickPause'?'pauseDrag':picture)+`<span class="v56-command-name">${label}</span>`;
  button.title=hint;button.setAttribute('aria-label',hint);
  strip.append(button);
 }
 // The playout engine refreshes this action when songs start, pause or stop.
 // PLAY becomes PAUSAR when the program is running, and resumes afterward.
 // The draggable PAUSA below only inserts a marker in the grade.
 window.catarinaUpdatePlayButton=({playing=false,held=false,paused=false,caption=''})=>{
  const button=id('play'),svg=button?.querySelector('.v56-icon'),name=button?.querySelector('.v56-command-name');
  if(!button||!svg||!name){if(button)button.textContent=caption;return}
  const picture=playing?'pause':'play';
  if(svg.dataset.action!==picture){svg.innerHTML=paths[picture];svg.dataset.action=picture}
  const label=playing?'PAUSAR FILA':held?'CONTINUAR':paused?'RETOMAR':'INICIAR';
  if(name.textContent!==label)name.textContent=label;
  button.title=playing?'Pausar a reprodução sem perder a posição':'Iniciar ou retomar a programação';
  button.setAttribute('aria-label',label);
 };
 // StudioPanelLayout prepends a draggable grip; the title is no longer
 // necessarily the first child of the heading.
 const title=head.querySelector('h2')?.parentElement;
 if(title){title.classList.add('v56-queue-title');const count=id('queueCount');if(count){const info=document.createElement('span');info.className='v56-queue-count';info.textContent='FILA';info.append(count);actions.before(info)}}
 head.insertBefore(strip,actions);
 head.classList.add('v56-queue-head');
 // The PAUSA is a grade marker, not the transport PAUSE action.
 id('queueQuickPause')?.setAttribute('aria-label','Inserir PAUSA NA GRADE — clique ou arraste');

 const auto=id('automatic')?.closest('label');
 if(auto){auto.classList.add('v56-auto-switch');auto.insertAdjacentHTML('afterbegin',icon('automatic'));tools.prepend(auto)}
 const centering=head.querySelector('.queue-center-controls');
 if(centering){const delay=centering.querySelector('label');if(delay)tools.prepend(delay);centering.remove()}
 document.querySelector('.playout-panel .transport')?.classList.add('v56-transport-empty');

 const navigation=[['explorerBack','back'],['explorerForward','forward'],['explorerUp','up'],['explorerHome','home']];
 for(const [name,picture] of navigation){const button=id(name);if(!button)continue;button.classList.add('v56-nav-button');button.innerHTML=icon(picture)}

 // Labels are an operator preference, not a change to the live audio engine.
 const key='catarina.v56.transportNames';
 let show=true;try{show=localStorage.getItem(key)!=='false'}catch{}
 function apply(){document.body.classList.toggle('v56-icons-only',!show)}
 apply();
 const settings=id('settingsForm')||id('view-settings');
 if(settings){
  const panel=document.createElement('section');panel.className='v56-appearance-setting';
  panel.innerHTML='<h3>Botões da programação</h3><label class="check-row"><input type="checkbox" id="v56ShowButtonNames"> Mostrar o nome dos comandos ao lado dos ícones</label><small>PLAY vira PAUSAR durante a reprodução. A PAUSA NA GRADE apenas insere um marcador; sem os nomes, todos os comandos mostram somente ícones.</small>';
  settings.append(panel);
  const checkbox=id('v56ShowButtonNames');checkbox.checked=show;
  checkbox.addEventListener('change',()=>{show=checkbox.checked;try{localStorage.setItem(key,String(show))}catch{}apply()});
 }
 engine.updateUI();
})();
