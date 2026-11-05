'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');

const source=fs.readFileSync('web/app.js','utf8');
const start=source.indexOf(' async hardAdvance(){');
const end=source.indexOf('\n async saveDuration(',start);
assert.ok(start>0&&end>start,'o comando de avanço deve existir');
const hardAdvance=vm.runInNewContext('({'+source.slice(start,end)+'}).hardAdvance',{
 state:{pauseHold:false},clearTimeout:()=>{}
});

test('NEXT no WebAudio mantém vinheta atual até a próxima música começar',async()=>{
 let finishCalls=0,release;
 const waiting=new Promise(resolve=>{release=resolve});
 const old={track:{id:'vinheta'},segment:{loop:false}};
 const following={track:{id:'musica'}};
 const engine={nativeOfficial:false,mode:'playing',busy:false,generation:0,active:old,fadeTimer:0,
  decks:[old],finish(){finishCalls++},async next(crossfade){
   assert.equal(crossfade,false);
   assert.equal(this.active,old,'vinheta segue no ar durante o preparo da nova música');
   await waiting;
   this.active=following;
  }
 };
 const advancing=hardAdvance.call(engine);
 assert.equal(engine.mode,'playing');
 assert.equal(engine.active,old,'o operador não deve ouvir silêncio enquanto carrega');
 assert.equal(finishCalls,0);
 release();await advancing;
 assert.equal(engine.active,following);
 assert.equal(finishCalls,0,'o método next é dono do encerramento após o novo PLAY');
});
