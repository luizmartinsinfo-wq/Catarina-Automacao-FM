'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');
const state={tracks:[],speechCommands:[],smartScripts:[],audioFolders:[]};
const ctx={
 state,document:{addEventListener(){}},
 track:id=>state.tracks.find(t=>t.id===id),
 speechEntryTrack:()=>null,smartEntryTrack:()=>null,folderTrack:()=>null,
};
vm.createContext(ctx);
vm.runInContext(fs.readFileSync('web/automation.js','utf8'),ctx);
const missing=vm.runInContext('entryTrack({trackId:"@PENDENTE:FARMACIA"})',ctx);
assert.equal(missing.kind,'missing');
assert.match(missing.title,/ARQUIVO NÃO ENCONTRADO/);
assert.equal(missing.code,'FARMACIA');
const empty=vm.runInContext('entryTrack({trackId:"@VAZIO:22:45"})',ctx);
assert.equal(empty.kind,'missing');
assert.match(empty.title,/BLOCO VAZIO/);
state.tracks.push({id:'registered1',code:'FARMACIA',kind:'commercial',title:'Farmácia cadastrada'});
const registered=vm.runInContext('entryTrack({trackId:"@PENDENTE:FARMACIA"})',ctx);
assert.equal(registered.id,'registered1');
assert.equal(registered.kind,'commercial');
console.log('PASS v0.21: empty-hour and pending-code labels are visible, with a late registered commercial shown automatically.');
