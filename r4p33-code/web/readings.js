'use strict';
let liveReadingEntry='',liveReadingLoading='',readingActionBusy=false;
function isTextSpeechEntry(entry){
 const ref=entry?.trackId||'';
 if(ref.startsWith('@TTS:'))return state?.speechCommands?.some(c=>'@TTS:'+c.id===ref&&c.deliveryMode==='text')||false;
 if(ref.startsWith('@SMART:'))return state?.smartScripts?.some(s=>'@SMART:'+s.id===ref&&s.deliveryMode==='text')||false;
 return false;
}
function isOnAirReading(entry){return !!entry&&(entry.trackId?.startsWith('@LEITURA:')||entry.selectedTrackId?.startsWith('@LEITURA:')||isTextSpeechEntry(entry))}

function readingTrack(ref){
 if(!ref?.startsWith('@LEITURA:'))return null;
 const code=ref.slice('@LEITURA:'.length),found=(state?.readings||[]).find(r=>r.code===code);
 return {id:ref,code,title:'LEITURA AO VIVO · '+(found?.title||code.replaceAll('_',' ')),kind:'reading',duration:0,bedId:found?.bedId||''};
}
function renderLiveReadingCards(){
 const pane=$('readingCards');if(!pane||!state)return;
 const items=state.readings||[];
 $('readingCount').textContent=(state.readings||[]).length+' texto(s)';
 pane.innerHTML=items.length?items.map(r=>`<div class="reading-tile" draggable="true" data-drag-command="@LEITURA:${esc(r.code)}" title="Arraste ou clique 2 vezes para inserir na grade"><div><small>✎ TXT AO VIVO · ${esc(r.code)}</small><strong>${esc(r.title)}</strong></div><button type="button" data-reading-open="${esc(r.code)}" title="Ver e editar o texto">✎ Editar TXT</button></div>`).join(''):'<p class="muted">Nenhum TXT encontrado. Clique em + Novo TXT de leitura.</p>';
}

async function openReadingEditor(code=''){
 $('readingEditorForm').reset();$('readingCode').readOnly=!!code;$('readingCode').required=!!code;$('readingCode').value=code;$('readingCode').placeholder=code?'Código salvo':'Gerado ao salvar · ou digite um código';
 $('readingBed').innerHTML=options(state.tracks.filter(t=>t.kind==='bed'),'Sem trilha de fundo');
 if(code){const result=await api('reading/'+encodeURIComponent(code));$('readingTitle').value=result.title;$('readingText').value=result.text;$('readingBed').value=result.bedId||''}
 $('readingEditorDialog').showModal();
}

function closeLiveReading(){
 liveReadingEntry='';liveReadingLoading='';const modal=$('liveReadingDialog');if(modal?.open)modal.close();
}
async function showLiveReading(entry,preparedText=null,refreshText=false){
 if(!isOnAirReading(entry))return;
 const readingRef=entry.selectedTrackId?.startsWith('@LEITURA:')?entry.selectedTrackId:entry.trackId;
 const txt=readingRef.startsWith('@LEITURA:'),dialog=$('liveReadingDialog'),code=txt?readingRef.slice('@LEITURA:'.length):(entryTrack(entry)?.code||entry.trackId);
 if(!refreshText&&liveReadingEntry===entry.id&&dialog.open)return;
 if(liveReadingLoading===entry.id&&!refreshText)return;
 liveReadingLoading=entry.id;
 const t=txt?readingTrack(readingRef):entryTrack(entry);
 $('liveReadingHeading').textContent=t?.title||'Leitura do locutor';
 $('liveReadingCode').textContent='Código: '+code+(txt?' · Arquivo LEITURA/'+code+'.txt':' · Comando de texto · leitura ao vivo');
 if(!dialog.open)dialog.show();
 $('liveReadingBody').textContent='Preparando texto para o locutor…';
 try{
  const result=preparedText===null?(txt?await api('reading/'+encodeURIComponent(code)):{text:entry.speech?.text||''}):null;
  if(!state.pauseHold||state.holdEntry?.id!==entry.id)return;
  $('liveReadingBody').textContent=preparedText??result.text;
  if(!$('liveReadingBody').textContent.trim())throw Error('O texto do comando ainda não foi preparado.');
  $('liveReadingBody').scrollTop=0;
  liveReadingEntry=entry.id;
  $('liveReadingBed').textContent=engine.bedTrack&&engine.readingBedOwned?'■ Parar trilha':'▶ Iniciar trilha';
 }catch(error){$('liveReadingBody').textContent='Não foi possível abrir o arquivo TXT. '+error.message+'\n\nUse ↻ Atualizar texto após corrigir o arquivo.';toast(error.message,true)}
 finally{if(liveReadingLoading===entry.id)liveReadingLoading=''}
}
function syncLiveReadingDialog(){
 const entry=state?.pauseHold?state.holdEntry:null;
 if(isOnAirReading(entry)){
  if(!liveReadingEntry||liveReadingEntry!==entry.id)void showLiveReading(entry,engine.readingActive?.readingText||null);
 }else if($('liveReadingDialog')?.open)closeLiveReading();
}

document.addEventListener('click',async e=>{
 const button=e.target.closest('button');if(!button)return;
 try{
  if(button.id==='newReading'){await openReadingEditor();return}
  if(button.dataset.readingOpen){await openReadingEditor(button.dataset.readingOpen);return}
  if(button.dataset.readingView){await openReadingEditor(button.dataset.readingView);return}
  if(button.id==='refreshLiveReading'&&state?.holdEntry){await busy(button,()=>showLiveReading(state.holdEntry,isTextSpeechEntry(state.holdEntry)?state.holdEntry.speech?.text||null:null,true));return}
  if(button.id==='liveReadingBed'){await engine.toggleReadingBed();button.textContent=engine.readingBedOwned?'■ Parar trilha':'▶ Iniciar trilha';return}
  if((button.id==='completeLiveReading'||button.id==='skipLiveReading')&&!readingActionBusy){
   if(button.id==='skipLiveReading'&&!await appConfirm('Pular esta leitura e passar ao próximo item?',{title:'Pular leitura',confirmLabel:'Pular leitura'}))return;
   readingActionBusy=true;button.disabled=true;
   try{await engine.completeReading(button.id==='skipLiveReading')}
   finally{button.disabled=false;readingActionBusy=false}
  }
 }catch(error){toast(error.message,true)}
});
document.addEventListener('submit',async e=>{
 if(e.target.id!=='readingEditorForm')return;
 e.preventDefault();
 await busy(e.submitter,async()=>{
  const result=await api('reading',{code:$('readingCode').value,title:$('readingTitle').value,text:$('readingText').value,bedId:$('readingBed').value});
  $('readingEditorDialog').close();await refresh();await refreshPlanWindow();
  toast('TXT salvo: '+result.code+'.txt. Arraste para a grade ou use o código no GRADE/MAPA.');
 });
});
document.addEventListener('input',e=>{
 if(e.target.id==='readingFontSize'){
  $('liveReadingBody').style.fontSize=e.target.value+'px';
  try{localStorage.setItem('catarina.reading-font-size',e.target.value)}catch{}
 }
});
document.addEventListener('DOMContentLoaded',()=>{
 const dlg=$('liveReadingDialog');dlg?.addEventListener('cancel',e=>e.preventDefault());
 try{const size=Number(localStorage.getItem('catarina.reading-font-size'));if(size>=20&&size<=52){$('readingFontSize').value=size;$('liveReadingBody').style.fontSize=size+'px'}}catch{}
});
