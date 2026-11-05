'use strict';
// Browser-free regression of the Smart DJ UI state and insertion actions.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');

const elements=new Map();
function el(id){
 if(!elements.has(id))elements.set(id,{value:'',innerHTML:'',textContent:'',disabled:false,checked:false,hidden:false,focus(){},querySelectorAll(){return []}});
 return elements.get(id);
}
const scripts=[{id:'pet',code:'DROP_PET',name:'Minuto Pet',mode:'template',policy:'reuse',text:'Olá, mundo!',presetId:'voz'}];
const state={smartScripts:scripts,smartAuto:{enabled:false,interval:3},tracks:[],queue:[]};
let currentView='smart',selectedQueueID='',scheduled=false,queued=false,scrolled=false;
el('queue').querySelectorAll=()=>state.queue.map(q=>({dataset:{entry:q.id},scrollIntoView(){scrolled=true}}));
const ctx={
 state,$:el,blockTracks:[],
 esc:s=>String(s??''),
 document:{addEventListener(){}},
 toast(){},
 speechPresetOptions:()=>'<option value="voz">Kore</option>',
 bedOptions:()=>'<option value="">Trilha padrão</option>',
 track:id=>state.tracks.find(t=>t.id===id),
 api:async path=>{
  assert.equal(path,'smart/generate');
  const t={id:'tts-pet-1',title:'Locutor Inteligente · Minuto Pet',kind:'voice'};
  state.tracks.push(t);return {track:t};
 },
 refresh:async()=>vm.runInContext('renderSmartDJ()',ctx),
 insertQueueReferences:async ids=>{
  assert(['tts-pet-1','@SMART:pet'].includes(ids[0]));
  const id=ids[0]==='@SMART:pet'?'command':'queued';
  state.queue.push({id,trackId:ids[0]});queued=true;
  await vm.runInContext('renderSmartDJ()',ctx);
  return {entries:[{id}]};
 },
 showView:async v=>{currentView=v},
 selectQueueEntry:id=>{selectedQueueID=id},
 requestAnimationFrame:callback=>callback(),
 openSchedule:()=>{scheduled=true},
 renderBlock:()=>{},
 encodeURIComponent,
};
vm.createContext(ctx);
vm.runInContext(fs.readFileSync('web/smart-dj.js','utf8'),ctx);
(async()=>{
 await vm.runInContext('renderSmartDJ()',ctx);
 assert.equal(el('smartName').value,'Minuto Pet');
 assert.equal(el('smartCode').value,'DROP_PET');
 assert.equal(el('smartPolicy').value,'reuse');
 assert.equal(vm.runInContext('smartCommandTracks()[0].id',ctx),'@SMART:pet');
 el('smartResultText').value='O Minuto Pet está no ar!';
 await vm.runInContext('smartGenerateAudio()',ctx);
 assert.match(el('smartGenerated').innerHTML,/data-smart-queue/);
 assert.match(el('smartGenerated').innerHTML,/data-smart-schedule/);
 assert.equal(el('smartResultText').value,'O Minuto Pet está no ar!','refresh must not erase the draft');
 await vm.runInContext('renderSmartDJ()',ctx);
 assert.match(el('smartGenerated').innerHTML,/data-smart-queue/,'refresh must not erase generated audio');
 await vm.runInContext('smartQueueGenerated()',ctx);
 assert.equal(queued,true);
 assert.equal(currentView,'studio');
 assert.equal(selectedQueueID,'queued');
 assert.equal(scrolled,true);
 vm.runInContext('smartScheduleGenerated()',ctx);
 assert.equal(scheduled,true);
 assert.equal(el('scheduleTrack').value,'tts-pet-1');
 assert.equal(vm.runInContext('blockTracks',ctx)[0],'tts-pet-1');
 await vm.runInContext('smartInsertCommand("pet")',ctx);
 assert.equal(state.queue.at(-1).trackId,'@SMART:pet');
 assert.equal(selectedQueueID,'command');
 vm.runInContext('smartScheduleCommand("pet")',ctx);
 assert.equal(el('scheduleTrack').value,'@SMART:pet');
 assert.equal(vm.runInContext('blockTracks',ctx)[0],'@SMART:pet');
 assert.match(el('smartProgramList').innerHTML,/data-smart-insert="pet"/,'program list must show the command');
 assert.equal(vm.runInContext('smartCommandTracks()[0].bedId',ctx),'','bed defaults to automatic settings');
 console.log('PASS v0.18: prompt program list, cue integration groundwork, direct command insertion, timed schedule, fixed TTS workflow, draft persists.');
})().catch(error=>{console.error(error);process.exitCode=1});
