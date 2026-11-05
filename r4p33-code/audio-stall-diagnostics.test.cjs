'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');

function watchdog(isOnAir=()=>true){
 const events={},warn=[],recovered=[],intervals=new Map();let now=0,seq=0;
 const audio={paused:false,readyState:4,currentTime:15,ended:false,seeking:false,addEventListener:(event,fn)=>{(events[event]??=[]).push(fn)}};
 const deck={audio,started:true,logged:false,entry:{id:'linha-1'},track:{id:'faixa-1',title:'Faixa teste'}};
 const ctx=vm.createContext({window:{},Date:{now:()=>now},setInterval:(fn,ms)=>{assert.equal(ms,1000);const id=++seq;intervals.set(id,fn);return id},clearInterval:id=>intervals.delete(id)});
 vm.runInContext(fs.readFileSync('web/audio-stall-diagnostics.js','utf8'),ctx);
 const dispose=ctx.window.catarinaInstallStallWatch(deck,s=>warn.push(s),s=>recovered.push(s),isOnAir);
 return {audio,deck,warn,recovered,intervals,dispose,
  fire(event){for(const fn of events[event]||[])fn()},
  advance(seconds){for(let t=0;t<seconds;t++){now+=1000;for(const fn of intervals.values())fn()}}
 };
}

const stuck=watchdog();stuck.advance(1);stuck.advance(3);
assert.equal(stuck.warn.length,1,'decoder travado sem evento waiting deve alertar');
assert.match(stuck.warn[0],/Faixa teste/);
stuck.advance(9);
assert.equal(stuck.recovered.length,1,'12 segundos sem progresso permitem recuperacao automatica');
stuck.advance(20);
assert.equal(stuck.recovered.length,1,'recuperacao ocorre uma vez por falha');

const progressing=watchdog();progressing.advance(1);
for(let n=0;n<20;n++){progressing.audio.currentTime+=0.2;progressing.advance(1)}
assert.equal(progressing.warn.length,0,'audio lento mas progredindo nao deve ser pulado');
assert.equal(progressing.recovered.length,0);

const resumed=watchdog();resumed.advance(4);resumed.audio.currentTime+=2;resumed.fire('timeupdate');resumed.advance(4);
assert.equal(resumed.recovered.length,0,'progresso volta a zerar a tolerancia');
assert.equal(resumed.warn.length,2,'novo travamento pode alertar outra vez');
resumed.audio.paused=true;resumed.fire('pause');resumed.advance(20);
assert.equal(resumed.recovered.length,0,'PAUSA explicita nao pode ser interpretada como falha');

const changed=watchdog();changed.advance(8);changed.deck.entry={id:'linha-2'};changed.audio.currentTime=0;changed.advance(5);
assert.equal(changed.recovered.length,0,'troca de entrada reinicia o tempo de falha');

const seeking=watchdog();seeking.advance(1);seeking.audio.seeking=true;seeking.fire('seeking');seeking.advance(30);
assert.equal(seeking.recovered.length,0,'um seek nao concluido nao deve forcar salto');
seeking.audio.seeking=false;seeking.audio.currentTime=30;seeking.fire('seeked');seeking.advance(1);
assert.equal(seeking.warn.length,0,'seek concluido reinicia a observacao');

const ended=watchdog();ended.advance(1);ended.audio.ended=true;ended.fire('ended');ended.advance(20);
assert.equal(ended.recovered.length,0,'fim natural nunca pode ser considerado travamento');
ended.dispose();assert.equal(ended.intervals.size,0,'observador libera seu intervalo ao encerrar');

let onAir=true;const fading=watchdog(()=>onAir);fading.advance(1);fading.advance(2);onAir=false;fading.advance(20);
assert.equal(fading.recovered.length,0,'deck antigo de crossfade nao pode provocar recuperacao');
onAir=true;fading.advance(2);assert.equal(fading.warn.length,0,'volta ao ar observa uma nova janela de progresso');

console.log('PASS: watchdog detecta congelamento silencioso, preserva PAUSA, progresso, SEEK e trocas da grade.');
