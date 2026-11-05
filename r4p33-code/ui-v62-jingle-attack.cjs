'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');

const playback=fs.readFileSync('web/audio-playback.js','utf8');
const app=fs.readFileSync('web/app.js','utf8');
const context={state:{settings:{crossfade:1.5,fadeIn:.1,fadeOut:1,transitions:{
 music:{crossfade:2,fadeIn:.1,fadeOut:1},jingle:{crossfade:0,fadeIn:0,fadeOut:0}
}}},Number,Math};
vm.createContext(context);
vm.runInContext(playback,context);
const music={kind:'music',edit:{transitionSeconds:2}};
const jingle={kind:'jingle'};
const overlap=context.transitionOverlap(music,jingle);
assert.equal(overlap,2,'sobreposição individual da música permanece válida');
assert.equal(context.transitionAttack(jingle,overlap),0,'vinheta entra seca, mesmo durante a mistura');
assert.equal(context.transitionAttack(jingle,0),0,'vinheta sem mistura também entra seca');
assert.equal(context.transitionAttack({kind:'jingle',edit:{fadeIn:.7}},overlap),.7,'Fade In individual explícito é respeitado');
assert.equal(context.transitionAttack({kind:'music'},2),2,'crossfade musical continua suave');
context.state.settings.transitions.jingle.fadeIn=.3;
assert.equal(context.transitionAttack(jingle,overlap),.3,'ajuste personalizado da categoria continua válido');
assert.match(app,/const attack=transitionAttack\(d\.track,fade\)/,'o player usa a regra corrigida');
assert.match(app,/setValueAtTime\(attack>0\?0:1,this\.ctx\.currentTime\)/,'vinheta sem ataque começa audível antes do play');
console.log('PASS v0.62: vinheta entra seca com sobreposição e mantém fades configurados manualmente.');
