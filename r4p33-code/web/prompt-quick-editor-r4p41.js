'use strict';
// R4P41: editing a prompt from the Studio must never navigate away from the
// on-air console. Reparent the ORIGINAL form (no duplicate fields/state).
(()=>{
  const $=id=>document.getElementById(id);
  const form=$('smartForm');
  const parent=form?.parentNode;
  if(!form||!parent)return;
  const marker=document.createComment('R4P41 original position of smartForm');
  parent.insertBefore(marker,form);

  const dialog=document.createElement('dialog');
  dialog.id='studioPromptQuickDialog';
  dialog.className='studio-prompt-quick-dialog';
  dialog.setAttribute('aria-labelledby','studioPromptQuickTitle');
  dialog.innerHTML=`<header class="studio-prompt-quick-head">
    <div><small>CATARINA AUTOMAÇÃO FM · PROMPTS</small><h2 id="studioPromptQuickTitle">Editar prompt</h2></div>
    <button id="studioPromptQuickClose" type="button" aria-label="Fechar editor de prompt">×</button>
  </header><section class="studio-prompt-quick-body" id="studioPromptQuickBody"></section>`;
  document.body.append(dialog);
  const body=$('studioPromptQuickBody'),title=$('studioPromptQuickTitle');
  let openingSnapshot='',returnFocus=null,closing=false;

  function signature(){
    return JSON.stringify([...form.elements].filter(el=>el.name||el.id).map(el=>
      [el.id,el.type==='checkbox'?el.checked:el.value]));
  }
  function restoreForm(){
    if(marker.parentNode&&form.parentNode!==marker.parentNode)marker.after(form);
  }
  function dismiss(){
    if(dialog.open)dialog.close();
    restoreForm();
    if(returnFocus?.isConnected)returnFocus.focus({preventScroll:true});
    returnFocus=null;
  }
  async function close(keepSaved=false){
    if(closing||!dialog.open)return;
    closing=true;
    try{
      if(!keepSaved&&signature()!==openingSnapshot){
        const approved=await appConfirm('Descartar as alterações deste prompt?',
          {title:'Fechar editor de prompt',danger:true,confirmLabel:'Descartar'});
        if(!approved)return;
      }
      if(!keepSaved&&typeof smartLoadScript==='function')smartLoadScript(smartSelected||'');
      dismiss();
    }finally{closing=false}
  }
  async function open(kind,id=''){
    if(dialog.open)return;
    if(smartDirty){
      const ok=await appConfirm('Existe um prompt com alterações ainda não salvas. Descartar?',
        {title:'Alterações não salvas',danger:true,confirmLabel:'Descartar'});
      if(!ok)return;
    }
    returnFocus=document.activeElement;
    if(kind==='new'){
      smartSelected='';
      smartLoadScript('');
      $('smartCode').dataset.manuallyEdited='';
      smartDirty=true;
      title.textContent='Criar novo prompt';
    }else{
      smartLoadScript(id);
      title.textContent='Editar prompt · '+($('smartName').value||'Sem nome');
    }
    renderSmartDJ();
    body.append(form);
    openingSnapshot=signature();
    dialog.showModal();
    $('smartName').focus({preventScroll:true});
  }

  document.addEventListener('click',event=>{
    const button=event.target.closest?.('button');
    if(!button||!button.closest('#studioPromptsPane')||document.body.dataset.view!=='studio')return;
    let kind=null,id='';
    if(button.id==='createStudioPrompt')kind='new';
    else if(button.dataset.promptEdit){kind='edit';id=button.dataset.promptEdit}
    else if(button.dataset.promptTtsEdit){kind='tts';id=button.dataset.promptTtsEdit}
    if(!kind)return;
    // Capture before the old bubble handler, which calls showView('smart').
    event.preventDefault();event.stopImmediatePropagation();
    if(kind==='tts'){
      // The command editor already is a native modal; do not navigate into
      // the Locutores TTS screen behind it.
      openSpeechCommand(id);
    }else void open(kind,id).catch(error=>toast(error.message,true));
  },true);

  $('studioPromptQuickClose').addEventListener('click',()=>void close());
  dialog.addEventListener('cancel',event=>{event.preventDefault();void close()});
  // Only a successful save dispatches this signal; errors keep edits open.
  window.addEventListener('catarina:smart-saved',()=>{if(dialog.open)void close(true)});
  window.catarinaPromptQuickEditor={open,close};
})();
