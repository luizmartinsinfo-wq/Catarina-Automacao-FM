'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');

function setup(){
 const env={ids:['oficial','cue'],fail:false};
 const warnings=[],lost=[],timers=[];
 class FakeAudio{
  constructor(){this.paused=false;this.pauses=0}
  addEventListener(){}
  pause(){this.pauses++;this.paused=true}
  async setSinkId(id){this.sinkId=id}
 }
 const context={
  Audio:FakeAudio,
  document:{addEventListener(){}},
  navigator:{mediaDevices:{addEventListener(){},async enumerateDevices(){if(env.fail)throw Error('driver busy');return env.ids.map(deviceId=>({kind:'audiooutput',deviceId}))}}},
  console:{warn(...args){warnings.push(args)}},
  setTimeout(fn){timers.push(fn);return timers.length}
 };
 const source=fs.readFileSync('web/routing.js','utf8');
 const AudioRoutes=vm.runInNewContext(source+'\nAudioRoutes',context);
 const routing=new AudioRoutes({createMediaStreamDestination(){return {stream:{}}}},(name,msg)=>lost.push({name,msg}));
 routing.buses.official.id='oficial';routing.buses.cue.id='cue';
 return {env,routing,warnings,lost,timers};
}

test('falha ao enumerar placas não silencia a grade nem os outros canais',async()=>{
 const {env,routing,lost,warnings}=setup();env.fail=true;
 await routing.checkDevices();
 assert.equal(routing.buses.official.audio.pauses,0);
 assert.equal(routing.buses.cue.audio.pauses,0);
 assert.equal(lost.length,0);
 assert.equal(warnings.length,1);
 await routing.checkDevices();assert.equal(warnings.length,1);
});

test('desaparecimento temporário de placa não interrompe a transmissão',async()=>{
 const {env,routing,lost,timers}=setup();
 env.ids=['cue'];await routing.checkDevices();
 assert.equal(routing.buses.official.audio.pauses,0);
 assert.equal(lost.length,0);
 assert.equal(timers.length,1);
 env.ids=['oficial','cue'];await routing.checkDevices();
 assert.equal(routing.buses.official.audio.pauses,0);
 assert.equal(lost.length,0);
});

test('desconexão confirmada interrompe somente o canal afetado',async()=>{
 const {env,routing,lost}=setup();
 env.ids=['oficial'];await routing.checkDevices();
 assert.equal(routing.buses.cue.audio.pauses,0);
 await routing.checkDevices();
 assert.equal(routing.buses.cue.audio.pauses,1);
 assert.equal(routing.buses.official.audio.pauses,0);
 assert.equal(lost.length,1);
 assert.equal(lost[0].name,'cue');
 await routing.checkDevices();assert.equal(lost.length,1);
});
