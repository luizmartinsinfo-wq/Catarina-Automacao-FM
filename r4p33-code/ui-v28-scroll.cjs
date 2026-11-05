'use strict';
const assert=require('node:assert/strict'),fs=require('node:fs'),vm=require('node:vm');
const listeners=new Map();
const box={id:'queue',scrollTop:700,clientHeight:500,style:{setProperty(){}},querySelector(selector){return selector==='.current-program-item,.program-hold'?this.anchor:null},getBoundingClientRect(){return {top:100}}};
box.anchor={getBoundingClientRect(){return {top:200,height:60}}};
const ctx={document:{addEventListener(event,fn){listeners.set(event,fn)}},$:id=>id==='queue'?box:box.anchor,
 cancelAnimationFrame(){},requestAnimationFrame(){return 1},Date,console};
vm.createContext(ctx);vm.runInContext(fs.readFileSync('web/programming.js','utf8'),ctx);
vm.runInContext('browsePlayed=true;scrollToProgram()',ctx);
assert.equal(box.scrollTop,700,'automatic follow must not take over mouse navigation');
vm.runInContext('scrollToProgram(true)',ctx);
assert.notEqual(box.scrollTop,700,'explicit Em execução must return to current item');
box.scrollTop=900;
vm.runInContext('programmaticScrollUntil=0; browsePlayed=true',ctx);
listeners.get('scroll')({target:box});
assert.equal(vm.runInContext('browsePlayed',ctx),true,'manual scroll remains active after scrolling past the current item');
console.log('PASS v0.28 scroll fix: mouse navigation remains in control; Em execução recenters on demand.');
