'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');
const source=fs.readFileSync('web/app.js','utf8');
const begin=source.indexOf(' async playPause(){');
const end=source.indexOf('\n async next(',begin);
assert.ok(begin>0&&end>begin,'PLAY/PAUSA deve estar definido no motor');
const methodSource=source.slice(begin,end);

function controlledPlay(){
 let release;
 const waiting=new Promise(resolve=>{release=resolve});
 const state={pauseHold:false,settings:{}};
 const context=vm.createContext({state,renderQueue(){},playbackDone(){return false}});
 const playPause=vm.runInContext('({'+methodSource+'}).playPause',context);
 const engine={busy:false,transportBusy:false,generation:0,mode:'stopped',active:null,ensureCalls:0,nextCalls:0,routeCalls:0,
  updateUI(){},async ensure(){this.ensureCalls++;await waiting},router:{async start(){engine.routeCalls++}},async next(){this.nextCalls++}};
 return {engine,playPause:()=>playPause.call(engine),release};
}

(async()=>{
 const first=controlledPlay();
 const a=first.playPause();const b=first.playPause();
 assert.equal(first.engine.ensureCalls,1,'clique duplo nao abre o motor 2 vezes');
 assert.equal(first.engine.transportBusy,true);
 first.release();await Promise.all([a,b]);
 assert.equal(first.engine.routeCalls,1,'somente 1 abertura de saida');
 assert.equal(first.engine.nextCalls,1,'somente 1 item retirado da grade');
 assert.equal(first.engine.transportBusy,false,'trava liberada apos terminar');

 const cancelled=controlledPlay();
 const pending=cancelled.playPause();
 cancelled.engine.generation++; // STOP do operador invalida pedidos pendentes.
 cancelled.release();await pending;
 assert.equal(cancelled.engine.routeCalls,0,'STOP cancela inicio pendente');
 assert.equal(cancelled.engine.nextCalls,0,'STOP nao pode retirar musica da grade');
 assert.equal(cancelled.engine.transportBusy,false);
 console.log('PASS: duplo PLAY serializado; STOP invalida partida pendente.');
})().catch(error=>{console.error(error);process.exitCode=1});
