'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');
const path=require('node:path');

const js=fs.readFileSync(path.join(__dirname,'web/speech-commands.js'),'utf8');
const from=js.indexOf('function speechPreparationFacts(en){');
const to=js.indexOf('const speechQueue=new SpeechQueuePreparation();',from);
assert.ok(from>=0&&to>from,'classe de preparacao encontrada');

function worker(rows,scripts=[]){
 const calls=[];
 const now=Date.now();
 const context={
  state:{smartScripts:scripts,speechCommands:[]},
  engine:{automatic:true,busy:false,mode:'playing'},
  leaseReady:true,
  queueTimeline:()=>({looping:false,rows}),
  queueSpeechDelivery:()=> 'auto',
  track:id=>id==='audio_a'?{id}:null,
  speechAheadSeconds:()=>8*60,
  Date,Math,Map,Number,RegExp,
  renderQueue:()=>{},api:async()=>({}),refresh:async()=>{},
  toast:()=>{}
 };
 vm.createContext(context);
 vm.runInContext(js.slice(from,to)+';this.Worker=SpeechQueuePreparation;',context);
 const w=new context.Worker();
 w.prepare=async(id,at)=>calls.push({id,at});
 return {w,calls,now};
}

test('R4P44 prepara o segundo TTS quando o primeiro ja esta pronto',async()=>{
 const now=Date.now();
 const rows=[
  {entry:{id:'a',trackId:'@SMART:a',speech:{trackId:'audio_a',validUntil:new Date(now+720000).toISOString(),forTime:new Date(now+90000).toISOString()}},seconds:90},
  {entry:{id:'b',trackId:'@SMART:b'},seconds:200}
 ];
 const {w,calls}=worker(rows,[{id:'a',text:'Abertura'}, {id:'b',text:'Saudacao'}]);
 await w.pump();
 assert.equal(calls.length,1);
 assert.equal(calls[0].id,'b');
});

test('R4P44 deixa a hora dinamica perto da entrada',async()=>{
 const {w,calls}=worker([{entry:{id:'h',trackId:'@SMART:h'},seconds:240}],[{id:'h',mode:'prompt',text:'Diga a {{hora}}'}]);
 await w.pump();
 assert.equal(calls.length,0);
});

test('R4P44 prepara texto estavel dentro da janela de 8 minutos',async()=>{
 const {w,calls}=worker([{entry:{id:'a',trackId:'@SMART:a'},seconds:420}],[{id:'a',mode:'prompt',text:'Uma mensagem positiva'}]);
 await w.pump();
 assert.equal(calls.length,1);
 assert.equal(calls[0].id,'a');
});

test('R4P44 respeita comando manual e bloqueio de duracao',async()=>{
 const rows=[{entry:{id:'a',trackId:'@SMART:a'},seconds:80}, {entry:{id:'b',trackId:'@SMART:b'},seconds:120,blocked:true}];
 const {w,calls}=worker(rows,[{id:'a',text:'A'},{id:'b',text:'B'}]);
 await w.pump();
 assert.deepEqual(calls.map(x=>x.id),['a']);
});
