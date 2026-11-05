'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');

test('prepara música atrás de TTS e refrão sem pular barreiras ou executar o comando',()=>{
 let started=0,stopped=0;
 class FakeAudio{
  constructor(){started++}
  load(){}
  removeAttribute(){stopped++}
 }
 const state={queue:[
  {id:'tts',trackId:'@SMART:drop'},
  {id:'refrain',trackId:'@REFRAO'},
  {id:'song-entry',trackId:'song'}
 ]};
 const engine={mode:'playing',busy:false,active:{track:{id:'previous'},audio:{paused:false},segment:{loop:false}}};
 const context=vm.createContext({
  Audio:FakeAudio,state,leaseReady:true,
  playbackRemaining:()=>10,
  entryTrack:e=>e.trackId==='song'?{id:'song',kind:'music'}:null,
  encodeURIComponent
 });
 vm.runInContext(fs.readFileSync('web/next-audio-warmup.js','utf8'),context);
 context.engine=engine;
 const prime=()=>vm.runInContext('primeNextAudioAhead(engine)',context);
 prime();assert.equal(started,1,'MP3 atrás de TTS e @REFRAO deve ser carregado');
 assert.equal(state.queue.length,3,'nenhum comando é removido');
 prime();assert.equal(started,1,'repetir tick não cria outro preload');
 state.queue.splice(1,0,{id:'pause',trackId:'@PAUSA'});
 prime();assert.equal(started,1,'PAUSA impede procurar a música seguinte');
 assert.equal(stopped,1,'preload anterior é liberado na barreira');
 state.queue.splice(1,1,{id:'reading',trackId:'@LEITURA:aviso'});
 prime();assert.equal(started,1,'leitura ao vivo impede o preload');
 state.queue.splice(1,1);
 state.queue[0].trackId='@TTS:boletim';
 prime();assert.equal(started,2,'comando @TTS também permite aquecer música');
});
