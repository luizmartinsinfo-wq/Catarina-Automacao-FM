'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');
const played=[],calls=[];
const state={queue:[{id:'song',trackId:'m1'},{id:'tts',trackId:'@SMART:opening'},{id:'pool',trackId:'@MUSICA'}],tracks:[{id:'m1',title:'SONG'}]};
let refreshed=0;
const ctx={
 state,Date,encodeURIComponent,URL,
 document:{addEventListener(){}},
 toast:()=>{},
 track:id=>state.tracks.find(t=>t.id===id),
 engine:{async playPreview(id){played.push(id)},stopPreview(){calls.push('stop')}},
 api:async(path,payload)=>{
  assert.equal(path,'speech-command/prepare');
  assert.equal(payload.entryId,'tts');
  calls.push('prepare');
  return {track:{id:'tts-ready',title:'OPENING'}};
 },
 refresh:async()=>{state.tracks.push({id:'tts-ready'});refreshed++},
 busy:async(_button,work)=>work(),
};
vm.createContext(ctx);
vm.runInContext(fs.readFileSync('web/queue-cue.js','utf8'),ctx);
(async()=>{
 await vm.runInContext('previewProgramEntry(state.queue[0])',ctx);
 assert.deepEqual(played,['m1']);
 await vm.runInContext('previewProgramEntry(state.queue[1])',ctx);
 assert.deepEqual(played,['m1','tts-ready']);
 assert.equal(refreshed,1);
 assert.deepEqual(calls,['prepare']);
 assert.deepEqual(state.queue.map(q=>q.id),['song','tts','pool'],'cue may not remove or reorder the on-air queue');
 await assert.rejects(()=>vm.runInContext('previewProgramEntry(state.queue[2])',ctx),/seleção automática/);
 console.log('PASS v0.18: cue for programmed audio and generated TTS, isolated from the queue; no random-pool preview misleading the operator.');
})().catch(e=>{console.error(e);process.exitCode=1});
