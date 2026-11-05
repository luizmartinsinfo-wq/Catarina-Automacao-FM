'use strict';
// Program operations have their own shortcuts, independent of quick carts.
const playoutKeyActions=[
 ['play','▶ PLAY / Retomar','P'],
 ['pause','Ⅱ Pausar reprodução','Ctrl+SPACE'],
 ['next','▷| Próximo áudio','N'],
 ['stop','■ PÂNICO — Parar todas as saídas','Ctrl+Shift+X'],
 ['center','⊙ Centralizar áudio no ar na grade','T']
];
const reservedPlayoutKeys=new Set(['Alt+F4','Ctrl+W','Ctrl+Shift+W','Ctrl+R','Ctrl+Shift+R','Ctrl+T','Ctrl+N','Ctrl+Shift+N','Ctrl+L']);
let capturingPlayoutKey='';
(function installPlayoutShortcuts(){
 const settings=$('view-settings'),grid=settings?.querySelector('.settings-grid');if(!grid)return;
 const panel=document.createElement('article');panel.className='panel playout-shortcuts-settings';
 panel.innerHTML='<div class="panel-head"><div><span class="eyebrow">COMANDOS DO TECLADO</span><h2>Atalhos da programação</h2></div></div><div class="form-stack"><p>Configure teclas para operar sem o mouse. A tecla de pânico para as saídas OFICIAL, BOTÕES e PRÉ-ESCUTA. Atalhos não são executados enquanto você digita em campos ou edita janelas.</p><form id="playoutShortcutForm" class="form-stack">'+playoutKeyActions.map(([id,label])=>`<label class="playout-shortcut-row"><span>${label}</span><div class="inline"><input data-playout-key="${id}" aria-label="Atalho: ${label}" placeholder="Sem atalho" spellcheck="false" autocomplete="off"><button type="button" data-playout-capture="${id}">⌨ Capturar</button><button type="button" data-playout-clear="${id}" title="Remover atalho">×</button></div></label>`).join('')+'<small id="playoutShortcutHelp">Clique em Capturar e pressione a combinação. Esc cancela. Uma mesma tecla não pode ser usada em 2 funções ou nos disparos rápidos.</small><button type="submit" class="primary">Salvar atalhos de teclado</button></form></div>';
 grid.after(panel);
 function refreshKeys(){if(!state)return;for(const [name,,fallback] of playoutKeyActions){const input=panel.querySelector(`[data-playout-key="${name}"]`);if(input)input.value=state.settings.shortcuts?.[name]??fallback}}
 const originalRenderSettings=renderSettings;
 renderSettings=function(){originalRenderSettings();refreshKeys();if(server?.version)$('appVersionTag').textContent='VERSÃO PILOTO · '+server.version.split('-')[0]};
 function endCapture(){capturingPlayoutKey='';for(const button of panel.querySelectorAll('[data-playout-capture]'))button.textContent='⌨ Capturar';$('playoutShortcutHelp').textContent='Clique em Capturar e pressione a combinação. Esc cancela. Teclas repetidas não são permitidas.'}
 panel.addEventListener('click',e=>{
  const target=e.target.closest('button');if(!target)return;
  if(target.dataset.playoutCapture){endCapture();capturingPlayoutKey=target.dataset.playoutCapture;target.textContent='Pressione as teclas…';panel.querySelector(`[data-playout-key="${capturingPlayoutKey}"]`)?.focus();$('playoutShortcutHelp').textContent='Pressione a combinação; Esc cancela.'}
  if(target.dataset.playoutClear){endCapture();panel.querySelector(`[data-playout-key="${target.dataset.playoutClear}"]`).value=''}
 });
 panel.addEventListener('submit',async e=>{
  if(e.target.id!=='playoutShortcutForm')return;e.preventDefault();endCapture();
  try{
   const shortcuts={},seen=new Set();
   for(const [name] of playoutKeyActions){const value=cartShortcut(panel.querySelector(`[data-playout-key="${name}"]`).value);if(reservedPlayoutKeys.has(value))throw new Error('A combinação '+value+' é reservada pelo sistema.');if(value&&seen.has(value))throw new Error('Atalho repetido: '+value);seen.add(value);shortcuts[name]=value}
   for(let i=0;i<24;i++){const value=cartOption(i).shortcut;if(value&&seen.has(value))throw new Error(value+' já pertence ao disparo rápido '+(i%12+1)+'.')}
   await busy(e.submitter,async()=>{await change('settings',{...state.settings,shortcuts});toast('Atalhos da programação salvos.')});
  }catch(error){toast(error.message,true)}
 });
 document.addEventListener('keydown',e=>{
  if(!capturingPlayoutKey)return;
  e.preventDefault();e.stopImmediatePropagation();
  if(e.key==='Escape'){endCapture();return}
  const shortcut=cartEventShortcut(e);if(!shortcut)return;
  panel.querySelector(`[data-playout-key="${capturingPlayoutKey}"]`).value=shortcut;endCapture();
 },true);
 document.addEventListener('keydown',e=>{
  if(!state||capturingPlayoutKey||e.repeat||e.isComposing||e.metaKey)return;
  const pressed=cartEventShortcut(e);if(!pressed)return;
  const keys=state.settings.shortcuts||{};const action=playoutKeyActions.find(([id])=>keys[id]===pressed&&pressed);
  if(!action)return;
  // PANIC is deliberately available even when a TXT reading window or another
  // screen is open; it is the emergency action. Other keys are studio-only.
  if(action[0]!=='stop'&&(currentView!=='studio'||document.querySelector('dialog[open]')||e.target.closest?.('input,textarea,select,[contenteditable="true"],[contenteditable=""]')))return;
  e.preventDefault();e.stopImmediatePropagation();
  try{
   switch(action[0]){
    case 'center':scrollToProgram(true,true);break;
    case 'stop':engine.stopAll();toast('PÂNICO · Todas as saídas foram interrompidas.');break;
    case 'play':if(engine.mode!=='playing')Promise.resolve(engine.playPause()).catch(error=>toast(error.message,true));break;
    case 'pause':if(engine.mode==='playing')Promise.resolve(engine.playPause()).catch(error=>toast(error.message,true));break;
    case 'next':if(engine.mode!=='held'&&leaseReady&&!engine.transportBusy)Promise.resolve(engine.hardAdvance()).catch(error=>toast(error.message,true));break;
   }
  }catch(error){toast(error.message,true)}
 },true);
 refreshKeys();
})();
