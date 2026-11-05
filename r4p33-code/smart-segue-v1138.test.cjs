'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');
const test=require('node:test');

function lab(settings={music:{crossfade:1.5},jingle:{crossfade:0},commercial:{crossfade:0}}){
 const called=[];
 const context=vm.createContext({state:{settings:{transitions:settings}},window:{catarinaLiveWave:{trailingQuietLead:(...args)=>{called.push(args);return 4.2}}},console});
 vm.runInContext(fs.readFileSync('web/audio-playback.js','utf8'),context);
 const value=(expression)=>vm.runInContext(expression,context);
 return {value,called};
}

test('vinheta com crossfade de 0 não impede sobreposição musical padrão de 2s',()=>{
 const {value}=lab();
 assert.equal(value('transitionOverlap({kind:"music"},{kind:"jingle"})'),2);
 assert.equal(value('transitionOverlap({kind:"music"},{kind:"music"})'),2);
 assert.equal(value('transitionAttack({kind:"jingle"},2)'),0);
 assert.equal(value('transitionOverlap({kind:"music",edit:{transitionSeconds:0}},{kind:"jingle"})'),0);
});

test('SEGUE usa cauda de silêncio; edição manual tem prioridade e respeita IN/OUT',()=>{
 const {value,called}=lab();
 const music='{id:"faixa-1",kind:"music",duration:180,edit:{in:20,out:160}}';
 assert.equal(value(`trackSegue(${music},160,{kind:"jingle"})`),155.8);
 assert.equal(value(`trackSegue({kind:"music",duration:120,edit:{segue:117}},120,{kind:"jingle"})`),117);
 assert.equal(value('trackSegue({kind:"music",duration:120,edit:{transitionSeconds:0}},120,{kind:"jingle"})'),120);
 assert.equal(called[0][0],'faixa-1');
 assert.equal(called[0][1],160);
 assert.equal(called[0][2],20);
});

test('o cue automático também funciona quando o próximo item tem sobreposição zero',()=>{
 const {value}=lab();
 assert.equal(value('transitionOverlap({kind:"music"},{kind:"commercial"})'),0);
 assert.equal(value('automaticSegueLead({kind:"music",id:"faixa",duration:180},{kind:"commercial"})'),4.2);
 const app=fs.readFileSync('web/app.js','utf8');
 assert.match(app,/overlap>0\|\|autoSegue>0\|\|manualSegue/);
});
