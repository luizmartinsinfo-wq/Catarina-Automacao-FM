'use strict';
// Regression coverage without browser hardware: original track paths determine
// the same customized symbols seen in the locutor's folder dashboard.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');
const path=require('node:path');

function row(entryId=''){
 const output={dataset:{entry:entryId,planRow:'0',planPosition:'0'},badge:null};
 const marker={after(icon){output.badge=icon}};
 output.querySelector=selector=>selector.includes('catarina-queue-icon')?output.badge:marker;
 return output;
}
const queued=row('q1'),current=row(),played=row(),planned=row();
const box={
 querySelectorAll(selector){
  if(selector.includes('queue-item'))return [queued];
  if(selector.includes('played-item'))return [played];
  if(selector.includes('planned-code-row'))return [planned];
  return [];
 },
 querySelector(selector){return selector.includes('current-program-item')?current:null}
};
const tracks={
 a:{id:'a',kind:'music',path:'C:\\Radio\\BLITZ DO DIA\\musica.mp3'},
 v:{id:'v',kind:'jingle',path:'C:\\Radio\\VINHETAS\\entrada.mp3'},
 l:{id:'l',kind:'voice',path:'C:\\Radio\\LOCUCOES\\fala.mp3'},
 p:{id:'p',kind:'bed',path:'C:\\Radio\\TRILHAS\\fundo.mp3'}
};
const folderIcons={
 choices:[['tractor','🚜','Trator'],['radio','📻','Rádio'],['microphone','🎙️','Microfone'],['bed','🎹','Trilhas'],['star','⭐','Favorito'],['music','🎵','Música']],
 chosen(folder,kind){const f=folder.toLowerCase().replaceAll('\\','/');
  if(f.endsWith('blitz do dia'))return this.override||'tractor';
  if(f.endsWith('vinhetas'))return 'radio';
  if(f.endsWith('locucoes'))return 'microphone';
  if(f.endsWith('trilhas'))return 'bed';
  return kind==='music'?'music':'radio';
 }
};
const doc={getElementById(name){return name==='queue'?box:null},createElement(){return {dataset:{},setAttribute(){}}}};
let baseCalled=false;
const context={
 window:{catarinaFolderIcons:folderIcons},document:doc,
 state:{queue:[{id:'q1',trackId:'a'}],played:[{trackId:'l',kind:'voice'}]},
 engine:{active:{track:tracks.v}},txtPlanWindow:{blocks:[{trackIds:['p'],chosenTrackIds:[]}]},
 track:id=>tracks[id],entryTrack:entry=>tracks[entry.selectedTrackId||entry.trackId],
 renderProgramQueue(){baseCalled=true}
};
vm.runInNewContext(fs.readFileSync(path.join(__dirname,'web/queue-icons-v57.js'),'utf8'),context);
assert.equal(queued.badge.textContent,'🚜','programmed Blitz song inherits the tractor');
assert.equal(played.badge.textContent,'🎙️','played locution inherits the microphone');
assert.equal(current.badge.textContent,'📻','on-air vinheta inherits the radio');
assert.equal(planned.badge.textContent,'🎹','future bed inherits the keyboard');
assert.equal(queued.badge.title,'Ícone da pasta: Trator');
folderIcons.override='star';
context.window.catarinaQueueIconRefresh();
assert.equal(queued.badge.textContent,'⭐','editing the folder immediately refreshes its queue symbol');
context.renderProgramQueue();
assert.equal(baseCalled,true,'original queue renderer must always run');
assert.equal(queued.badge.textContent,'⭐','decorator preserves new folder icon after queue re-render');
console.log('OK: 4 áreas da grade, herança de ícones e atualização ao vivo.');
