'use strict';
let studioToolsReady=false,clockSettingsDirty=false;
function setStudioToolTab(name,remember=true){
 if(!['commands','prompts','readings','buttons'].includes(name))name='buttons';
 for(const [key,tabId,paneId]of [['commands','studioCommandsTab','studioCommandsPane'],['prompts','studioPromptsTab','studioPromptsPane'],['readings','studioReadingsTab','studioReadingsPane'],['buttons','studioButtonsTab','studioButtonsPane']]){
  const active=name===key;$(paneId).hidden=!active;$(tabId).setAttribute('aria-selected',String(active));$(tabId).tabIndex=active?0:-1;
 }
 if(remember)try{localStorage.setItem('catarina.studio-tools-tab.v1',name)}catch{}
}
function renderStudioTools(){if(studioToolsReady)return;studioToolsReady=true;let chosen='buttons';try{chosen=localStorage.getItem('catarina.studio-tools-tab.v1')||chosen}catch{};setStudioToolTab(chosen,false)}
function clockFieldsVisibility(){const source=$('clockSource').value;$('clockTTSFields').hidden=source!=='tts';$('clockBankFields').hidden=source!=='files';$('clockWindowsFields').hidden=source!=='windows'}
function renderClockSettings(force=false){
 if(!state)return;renderStudioTools();if(clockSettingsDirty&&!force)return;const s=state.settings;$('clockSource').value=s.clockSource||'windows';$('clockFolder').value=s.clockFolder||'';const selected=s.clockPresetId||'';$('clockPreset').innerHTML=speechPresetOptions('Seguir o locutor TTS definido para o horário');$('clockPreset').value=selected;clockFieldsVisibility();if(force)clockSettingsDirty=false;
}
async function previewClock(){
 await engine.ensure();await engine.router.start('cue',state.settings);engine.stopPreview();const token=engine.cueRequestToken,generated=await prepareClockTrack();if(token!==engine.cueRequestToken){URL.revokeObjectURL(generated.mediaURL);return}engine.previewTrack=generated;
 try{await engine.previewSegment.prepare(generated,generated.mediaURL);if(engine.previewTrack!==generated){URL.revokeObjectURL(generated.mediaURL);return};await engine.preview.play();await engine.event('inicio',generated,'pre-escuta','Prévia da hora certa HC');engine.updateUI()}
 catch(e){if(engine.previewTrack!==generated)return;engine.stopPreview('erro');throw e}
}
document.addEventListener('click',async e=>{
 const b=e.target.closest?.('button');if(!b)return;try{
  if(b.id==='queueQuickPause'&&e.detail<=1){await busy(b,async()=>{await insertQueueReferences(['@PAUSA']);toast('PAUSA inserida após o item selecionado.');});return}
  if(b.id==='studioCommandsTab')setStudioToolTab('commands');if(b.id==='studioPromptsTab')setStudioToolTab('prompts');if(b.id==='studioReadingsTab')setStudioToolTab('readings');if(b.id==='studioButtonsTab')setStudioToolTab('buttons');
  if(b.id==='configureClockCommand'){await showView('settings');$('clockSettingsPanel').scrollIntoView({block:'start'})}
  if(b.id==='chooseClockFolder')await busy(b,async()=>{const result=await api('pick-folder',{});if(result.path){$('clockFolder').value=result.path;clockSettingsDirty=true}});
  if(b.id==='checkClockBank')await busy(b,async()=>{const result=await api('clock-bank/check',{path:$('clockFolder').value});$('clockBankStatus').textContent=`${result.count} / 1.440 horários encontrados. Agora: ${result.currentFile} · ${result.currentAvailable?'arquivo presente':'ARQUIVO AUSENTE'}.`});
  if(b.id==='previewClock')await busy(b,previewClock);
 }catch(e){toast(e.message,true)}
});
document.addEventListener('input',e=>{if(e.target.closest?.('#clockSettingsForm'))clockSettingsDirty=true});
document.addEventListener('change',e=>{if(e.target.closest?.('#clockSettingsForm'))clockSettingsDirty=true;if(e.target.id==='clockSource')clockFieldsVisibility()});
document.addEventListener('submit',async e=>{if(e.target.id!=='clockSettingsForm')return;e.preventDefault();await busy(e.submitter,async()=>{await api('clock-settings',{source:$('clockSource').value,presetId:$('clockPreset').value,folder:$('clockFolder').value,voice:$('clockVoice').value});clockSettingsDirty=false;await refresh();renderClockSettings(true);toast('Hora certa salva. O HC usará esta origem nas próximas execuções.')})});
document.addEventListener('dblclick',async e=>{
 const tile=e.target.closest?.('#studioCommandsPane [data-drag-command],#studioPromptsPane [data-drag-command],#studioReadingsPane [data-drag-command]');if(!tile)return;
 const clickedButton=e.target.closest('button');if(clickedButton&&clickedButton!==tile)return;
 e.preventDefault();if(Date.now()-(window.lastAudioDropAt||0)<400)return;
 try{await insertQueueReferences([tile.dataset.dragCommand]);toast('Item inserido após a seleção na programação.')}catch(error){toast(error.message,true)}
});
document.addEventListener('keydown',e=>{
 const tab=e.target.closest?.('.studio-tool-tabs [role="tab"]');if(!tab||!['ArrowLeft','ArrowRight','Home','End'].includes(e.key))return;
 e.preventDefault();const names=['commands','prompts','readings','buttons'],ids=['studioCommandsTab','studioPromptsTab','studioReadingsTab','studioButtonsTab'];const i=Math.max(0,ids.indexOf(tab.id));const index=e.key==='Home'?0:e.key==='End'?3:(i+(e.key==='ArrowRight'?1:3))%4;
 setStudioToolTab(names[index]);$(ids[index]).focus();
});
