'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');
const handlers={};
const row=(id,top,height=60)=>({dataset:{entry:id},getBoundingClientRect:()=>({top,height})});
const rows=[row('primeiro',120),row('segundo',180),row('terceiro',240)];
const list={getBoundingClientRect:()=>({left:20,right:520,top:100,bottom:360}),querySelector:selector=>selector==='.planned-heading'?{getBoundingClientRect:()=>({top:320})}:null,querySelectorAll:selector=>selector==='.queue-item[data-entry]'?rows:[]};
const document={addEventListener:(name,fn)=>{(handlers[name]??=[]).push(fn)},querySelectorAll:()=>[]};
const ctx=vm.createContext({document,$:id=>id==='queue'?list:null,AUDIO_DND:null,console});
vm.runInContext(fs.readFileSync('web/dragdrop.js','utf8'),ctx);
const position=(x,y)=>vm.runInContext(`queueDropPosition({clientX:${x},clientY:${y}})`,ctx);
assert.equal(position(100,130).beforeId,'primeiro');
assert.equal(position(100,172).beforeId,'segundo');
assert.equal(position(100,224).beforeId,'terceiro');
assert.equal(position(100,302).beforeId,'','release after last audio appends');
assert.equal(position(100,328),null,'planned TXT blocks cannot receive manual drop');
assert.equal(position(550,190),null,'outside grade is rejected');

// Future blocks (24-hour GRADE/MAPA) are valid when the operator drops onto
// an editable row. Both halves of the row must result in exact positions.
const futureRow={dataset:{planRow:'0',planPosition:'1'},getBoundingClientRect:()=>({top:326,height:30})};
list.contains=element=>element===futureRow;
ctx.txtPlanWindow={blocks:[{source:'GRADE',at:new Date(Date.now()+3600000).toISOString(),codes:['A','B','C'],revision:'r1'}]};
const target={closest:selector=>selector.startsWith('.planned-code-row')?futureRow:null};
assert.equal(vm.runInContext('queueDropPosition',ctx)({clientX:100,clientY:331,target}).insertAt,1,'first half inserts before');
assert.equal(vm.runInContext('queueDropPosition',ctx)({clientX:100,clientY:353,target}).insertAt,2,'second half inserts after');
ctx.txtPlanWindow.blocks[0].disabled=true;
assert.equal(vm.runInContext('queueDropPosition',ctx)({clientX:100,clientY:353,target}),null,'disabled future block is protected');
console.log('PASS: live and future drop boundaries agree with their visible rows.');
