'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');

const source = fs.readFileSync('web/speech-commands.js', 'utf8');
const start = source.indexOf('function speechPreparationFacts(en){');
const end = source.indexOf('const speechQueue=new SpeechQueuePreparation();', start);
assert.ok(start >= 0 && end > start, 'preparador automático presente');
const factory = new Function(
 'state','queueSpeechDelivery','track','api','refresh','renderQueue',
 'leaseReady','engine','queueTimeline','speechAheadSeconds','toast','queueMicrotask',
 source.slice(start,end)+'; return SpeechQueuePreparation;'
);

(async () => {
 const entry = {id:'entrada_001',trackId:'@TTS:abertura'};
 const state = {queue:[entry],speechCommands:[{id:'abertura',text:'Bom dia, Rádio Catarina FM!'}],smartScripts:[]};
 let requests = 0, scheduled = 0;
 const prep = new (factory(
  state,
  ()=> 'auto',
  id=>id==='audio_001'?{id,speech:{voice:'Kore'}}:null,
  async(path,body)=>{
   assert.equal(path,'speech-command/prepare');
   assert.equal(body.entryId,entry.id);
   requests++;
   entry.speech={trackId:'audio_001',validUntil:new Date(Date.now()+86400000).toISOString(),forTime:new Date().toISOString()};
   return {track:{id:'audio_001'}};
  },
  async()=>state,
  ()=>{},
  true,
  {busy:false,automatic:false,mode:'stopped'},
  ()=>{throw Error('fila com player parado não deveria depender da timeline')},
  ()=>480,
  ()=>{},
  ()=>{scheduled++;}
 ))();
 prep.enqueueAdded([entry]);
 assert.equal(scheduled,1,'a inclusão deve agendar geração sem esperar PLAY');
 await prep.pump();
 assert.equal(requests,1,'gerou exatamente uma vez');
 assert.match(prep.status(entry),/ÁUDIO PRONTO/);
 prep.enqueueAdded([entry]);
 await prep.pump();
 assert.equal(requests,1,'recarregar/inserir mesmo item não sintetiza de novo');
 prep.statuses.set(entry.id,{type:'error'});
 assert.match(prep.status(entry),/ÁUDIO PRONTO/,'erro antigo não encobre áudio pronto');
 const live = {id:'entrada_002',trackId:'@TTS:hora'};
 state.speechCommands.push({id:'hora',text:'Agora, {{hora}}.'});
 state.queue.push(live);
 prep.enqueueAdded([live]);
 assert.equal(prep.justAdded.length,0,'hora exata só deve ser gerada no minuto correto');
 assert.equal(requests,1);
 console.log('PASS: insercao TTS dispara preparacao imediata unica e respeita dados que vencem.');
})().catch(error=>{console.error(error);process.exitCode=1;});
