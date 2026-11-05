'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const read=name=>fs.readFileSync(path.join(__dirname,'web',name),'utf8');

test('mesa de audio observa apenas o painel estavel e agenda resize no proximo frame',()=>{
 const source=read('live-mixer.js');
 assert.match(source,/new ResizeObserver\(queueMixerResize\)\.observe\(mixerOwner\)/);
 assert.doesNotMatch(source,/new ResizeObserver\([^)]*\)\.observe\(panel\)/);
 assert.match(source,/if\(mixerResizeQueued\)return;/);
 assert.match(source,/requestAnimationFrame\(\(\)=>\{mixerResizeQueued=false;resizeMixer\(\)\}\)/);
});

test('reposicionamento dos modulos nao escreve estilos dentro de ResizeObserver',()=>{
 const source=read('studio-layout.js');
 const block=source.slice(source.indexOf('this.observer=new ResizeObserver('),source.indexOf('this.observer.observe(this.canvas)'));
 assert.match(block,/requestAnimationFrame\(/);
 assert.match(block,/this\.resizeQueued=true/);
 assert.match(block,/this\.resizeQueued=false/);
 assert.match(block,/width===this\.lastWidth&&height===this\.lastHeight/);
});

test('agenda pesada e limitada a 2 atualizacoes por segundo; VUs continuam rapidos',()=>{
 const source=read('app.js');
 assert.match(source,/frameTopTimers\(\)\{[^}]*<500\)return;[^}]*updateTopTimers\(this\)/);
 assert.match(source,/catarinaMixer\?\.updateMeters\(\)/);
 assert.match(source,/catarinaAnalogVU\?\.update\(this\)/);
});

test('volume e fade nativos nao dependem do retorno de status do VU',()=>{
 const source=read('native-program-official.js');
 assert.match(source,/studio\.nativeSyncVolume=syncVolume/);
 assert.match(source,/setInterval\(\(\)=>\{if\(runtime\.gradeFade\)syncVolume\(\)\},60\)/);
 assert.match(source,/runtime\.volumeBusy=true/);
 assert.match(source,/const now=performance\.now\(\);syncVolume\(\);if\(runtime\.busyPoll/);
});
