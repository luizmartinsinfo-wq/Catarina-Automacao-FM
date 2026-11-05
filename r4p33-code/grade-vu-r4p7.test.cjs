'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const read=name=>fs.readFileSync(path.join(__dirname,'web',name),'utf8');

test('VU WASAPI da GRADE recebe o fator dinâmico do fade nativo',()=>{
 assert.match(read('native-program-official.js'),/studio\.nativeGradeFactor=gradeFactor/);
 assert.match(read('live-mixer.js'),/engine\.nativeGradeFactor\?\.\(\)/);
 assert.match(read('live-mixer.js'),/meter==='grade'[\s\S]*?s\.gradeVolume\?\?1\)\*fade/);
});

test('medidor WebAudio continua depois do ganho da grade, antes do mestre AR',()=>{
 const app=read('app.js');
 assert.match(app,/this\.program\.connect\(this\.gradeGain\)\.connect\(this\.master\)/);
 assert.match(app,/this\.gradeGain\.connect\(this\.gradeMeter\)/);
});
