'use strict';
process.env.TZ='America/Sao_Paulo';
const assert=require('node:assert/strict'),fs=require('node:fs'),vm=require('node:vm');
const html=fs.readFileSync('web/index.html','utf8');
assert.match(html,/VERSÃO PILOTO · 0\.29\.0/);
const state={queue:[
 {id:'c1',trackId:'commercial',blockId:'txt-com',blockName:'Bloco comercial · 09:00',blockKind:'commercial',scheduledAt:'2026-10-24T09:00:00-03:00'},
 {id:'added',trackId:'song',blockId:'txt-com',blockName:'Bloco comercial · 09:00',blockKind:'commercial',scheduledAt:'2026-10-24T09:00:00-03:00'},
 {id:'c2',trackId:'commercial',blockId:'txt-com',blockName:'Bloco comercial · 09:00',blockKind:'commercial',scheduledAt:'2026-10-24T09:00:00-03:00'},
 {id:'m1',trackId:'song',blockId:'txt-music',blockName:'Grade musical · 09:00',blockKind:'musical',scheduledAt:'2026-10-24T09:00:00-03:00'}
]};
const ctx={state,engine:{active:null},entryTrack:e=>({kind:e.trackId==='commercial'?'commercial':'music'}),esc:s=>String(s)};
vm.createContext(ctx);
vm.runInContext(fs.readFileSync('web/block-groups.js','utf8'),ctx);
assert.equal(vm.runInContext('entryBlockKind(state.queue[1])',ctx),'commercial','Inserted song must use its commercial block styling');
assert.equal(vm.runInContext('queueGroupKey(state.queue[0])===queueGroupKey(state.queue[1])&&queueGroupKey(state.queue[1])===queueGroupKey(state.queue[2])',ctx),true,'Insertion must not create another block heading');
assert.equal(vm.runInContext('queueGroupKey(state.queue[2])!==queueGroupKey(state.queue[3])',ctx),true,'The next musical block keeps its own heading');
const heading=vm.runInContext('queueBlockHeading(state.queue[0])',ctx);
assert.match(heading,/BLOCO COMERCIAL/);
assert.match(heading,/09:00/);
console.log('PASS v0.26: equal-time commercial/musical grouping, inserted audio inherits original block and version badge.');
