'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const test=require('node:test');

const read=name=>fs.readFileSync(require('node:path').join(__dirname,'web',name),'utf8');

test('barra de TOCANDO AGORA permite WASAPI e envia SEEK ao motor nativo',()=>{
 const queue=read('queue-progress-v58.js');
 const native=read('native-program-official.js');
 assert.match(queue,/typeof e\.nativeSeek==='function'/);
 assert.match(queue,/if\(e\.nativeOfficial\)\s*\{[^}]*seekPending=/s);
 assert.match(queue,/e\.nativeSeek\(target-start,d\.entry\.id\)/);
 assert.match(native,/action:'seek',session,entryId:entryID,positionSec:seconds/);
});

test('forma de onda e barra recebem uma posição suavizada, sem alterar o relógio WASAPI',()=>{
 const native=read('native-program-official.js');
 const wave=read('live-waveform.js');
 const queue=read('queue-progress-v58.js');
 assert.match(native,/studio\.nativeDisplayElapsed=function\(d\)/);
 assert.match(native,/const advance=!runtime\.progressPaused&&studio\.mode==='playing'/);
 assert.match(wave,/engine\.nativeDisplayElapsed\?\.\(active\)/);
 assert.match(queue,/e\.nativeDisplayElapsed\?\.\(d\)/);
});
