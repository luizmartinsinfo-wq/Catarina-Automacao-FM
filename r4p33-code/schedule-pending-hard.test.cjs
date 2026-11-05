'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');

test('bloco programado recupera prioridade depois de erro no carregamento',()=>{
 const source=fs.readFileSync('web/audio-playback.js','utf8');
 const shouldResume=vm.runInNewContext(source+'\nshouldResumePendingSchedule');
 assert.equal(shouldResume(true,'playing',false),true,'troca de bloco durante a música');
 assert.equal(shouldResume(true,'stopped',false),true,'erro na carga não cancela o bloco programado');
 assert.equal(shouldResume(true,'held',false),false,'PAUSA deve continuar esperando PLAY');
 assert.equal(shouldResume(true,'stopped',true),false,'segurar PAUSA impede início automático');
 assert.equal(shouldResume(false,'stopped',false),false,'modo manual não dispara o automático');
 assert.equal(shouldResume(false,'playing',false),false);
 const app=fs.readFileSync('web/app.js','utf8');
 assert.match(app,/if\(this\.pendingHard\)\{this\.pendingHard=false;if\(shouldResumePendingSchedule\(this\.automatic,this\.mode,state\?\.pauseHold\)\)setTimeout\(\(\)=>this\.hardAdvance\(\),0\)/);
 assert.match(app,/async hardAdvance\(\).*if\(this\.busy\)\{this\.pendingHard=true;return\}/);
});
