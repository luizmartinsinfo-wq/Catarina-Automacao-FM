'use strict';
// R4P42: editing AND generating a new text/TTS from the Studio must not
// navigate away from the on-air console. Reparent existing controls, never
// duplicate them (their listeners, state and audio routing remain unchanged).
(()=>{
  const $=id=>document.getElementById(id);
  const form=$('smartForm');
  const parent=form?.parentNode;
  const preview=$('smartPreview')?.closest('.smart-card');
  if(!form||!parent||!preview?.parentNode)return;
  const marker=document.createComment('R4P41 original position of smartForm');
  parent.insertBefore(marker,form);
  const previewMarker=document.createComment('R4P42 original position of smart preview/TTS');
  preview.parentNode.insertBefore(previewMarker,preview);

  const dialog=document.createElement('dialog');
  dialog.id='studioPromptQuickDialog';
  dialog.className='studio-prompt-quick-dialog';
  dialog.setAttribute('aria-labelledby','studioPromptQuickTitle');
  dialog.innerHTML=`<header class="studio-prompt-quick-head">
    <div><small>CATARINA AUTOMAÇÃO FM · PROMPTS</small><h2 id="studioPromptQuickTitle">Editar prompt</h2></div>
    <button id="studioPromptQuickClose" type="button" aria-label="Fechar editor de prompt">×</button>
  </header>
  <nav class="studio-prompt-quick-tabs" aria-label="Edição e geração de locuções">
    <button id="studioPromptQuickTabEdit" type="button" aria-pressed="true">Editar prompt</button>
    <button id="studioPromptQuickTabGenerate" type="button" aria-pressed="false">Gerar texto e TTS</button>
  </nav>
  <section class="studio-prompt-quick-body" id="studioPromptQuickBody"></section>
  <section class="studio-prompt-quick-body studio-prompt-quick-preview" id="studioPromptQuickPreview" hidden></section>`;
  document.body.append(dialog);
  const body=$('studioPromptQuickBody'),previewBody=$('studioPromptQuickPreview'),title=$('studioPromptQuickTitle');
  let openingSnapshot='',returnFocus=null,closing=false,preparingAfterSave=false;

  function showTab(which){
    const generating=which==='generate';
    body.hidden=generating;
    previewBody.hidden=!generating;
    $('studioPromptQuickTabEdit').setAttribute('aria-pressed',String(!generating));
    $('studioPromptQuickTabGenerate').setAttribute('aria-pressed',String(generating));
    (generating?previewBody:body).scrollTop=0;
  }

  function signature(){
    return JSON.stringify([...form.elements].filter(el=>el.name||el.id).map(el=>
      [el.id,el.type==='checkbox'?el.checked:el.value]));
  }
  function restoreForm(){
    if(marker.parentNode&&form.parentNode!==marker.parentNode)marker.after(form);
    if(previewMarker.parentNode&&preview.parentNode!==previewMarker.parentNode)previewMarker.after(preview);
  }
  function dismiss(){
    if(dialog.open)dialog.close();
    preparingAfterSave=false;
    restoreForm();
    if(returnFocus?.isConnected)returnFocus.focus({preventScroll:true});
    returnFocus=null;
  }
  async function close(keepSaved=false){
    if(closing||!dialog.open)return;
    closing=true;
    try{
      if(!keepSaved&&smartDirty&&signature()!==openingSnapshot){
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
    previewBody.append(preview);
    showTab(kind==='generate'?'generate':'edit');
    openingSnapshot=signature();
    dialog.showModal();
    (kind==='generate'?$('smartPreview'):$('smartName')).focus({preventScroll:true});
  }

  async function prepareText(){
    // Save the prompt first if it was just created or edited. The existing
    // smartForm submit handler remains the single source of truth for saving.
    if(smartDirty||!smartSelected){
      showTab('edit');
      if(!form.reportValidity())return;
      preparingAfterSave=true;
      form.requestSubmit(form.querySelector('button[type="submit"]'));
      return;
    }
    showTab('generate');
    await busy($('smartPreview'),smartPreviewText);
  }

  document.addEventListener('click',event=>{
    const button=event.target.closest?.('button');
    if(!button||!button.closest('#studioPromptsPane')||document.body.dataset.view!=='studio')return;
    let kind=null,id='';
    if(button.id==='createStudioPrompt')kind='new';
    else if(button.dataset.promptEdit){kind='edit';id=button.dataset.promptEdit}
    else if(button.dataset.promptGenerate){kind='generate';id=button.dataset.promptGenerate}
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

  // The original "Preparar roteiro" button used to live only in the hidden
  // Locutor Inteligente view. It now works in this modal and saves pending
  // edits before invoking the existing text-generation API.
  dialog.addEventListener('click',event=>{
    const button=event.target.closest?.('button');
    if(button?.id!=='smartPreview')return;
    event.preventDefault();event.stopImmediatePropagation();
    void prepareText().catch(error=>toast(error.message,true));
  },true);

  $('studioPromptQuickTabEdit').addEventListener('click',()=>showTab('edit'));
  $('studioPromptQuickTabGenerate').addEventListener('click',()=>showTab('generate'));

  $('studioPromptQuickClose').addEventListener('click',()=>void close());
  dialog.addEventListener('cancel',event=>{event.preventDefault();void close()});
  // Only a successful save dispatches this signal; errors keep edits open.
  window.addEventListener('catarina:smart-saved',()=>{
    if(!dialog.open)return;
    openingSnapshot=signature();
    if(preparingAfterSave){
      preparingAfterSave=false;
      showTab('generate');
      void busy($('smartPreview'),smartPreviewText).catch(error=>toast(error.message,true));
    }else void close(true); // Ordinary Salvar still returns straight to Studio.
  });
  window.catarinaPromptQuickEditor={open,close,showTab};
})();
