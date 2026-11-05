'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');
const html=fs.readFileSync('web/index.html','utf8');
const settings=fs.readFileSync('web/folder-settings.js','utf8');
const stamp=fs.readFileSync('web/stamps.js','utf8');
const keyboard=fs.readFileSync('web/keyboard-shortcuts.js','utf8');
assert.doesNotMatch(html,/id="explorerAddress"/,'operator view must not expose full Windows path');
assert.match(settings,/pathInput\.id='explorerAddress'/,'manual path only in Ajustes');
assert.match(html,/<div class="explorer-tools"><div class="explorer-nav-buttons">.*id="explorerSearch"/s,'arrows and search on the same line');
assert.match(html,/id="deckAStamp"/);
assert.match(stamp,/CARIMBO NO AR/);
assert.match(stamp,/MÚSICA COM CARIMBO/);
assert.match(stamp,/CARIMBO APLICADO/);
assert.match(keyboard,/engine\.stopAll\(\)/);
assert.match(keyboard,/scrollToProgram\(true\)/);
assert.match(keyboard,/change\('settings',\{\.\.\.state\.settings,shortcuts\}\)/);

const listeners={};
const row=id=>({dataset:{entry:id},scrollIntoView(){this.scrolled=true},focus(){this.focused=true}});
const rows=[row('a'),row('b'),row('c')];
const queue={contains:target=>rows.includes(target),querySelectorAll:()=>rows};
let renders=0;
const sandbox={
 state:{queue:rows.map(r=>({id:r.dataset.entry}))},currentView:'studio',engine:{active:null},browsePlayed:false,
 playbackDone:()=>false,renderQueue:()=>{renders++},$:id=>id==='queue'?queue:{textContent:'',hidden:false},
 document:{body:{},documentElement:{},querySelector:()=>null,addEventListener:(type,callback)=>{(listeners[type]??=[]).push(callback)}},
 window:{},CSS:{escape:x=>x},Date,Promise,console
};
vm.createContext(sandbox);vm.runInContext(fs.readFileSync('web/queue-selection.js','utf8'),sandbox);
const keydown=listeners.keydown.at(-1);
const key=(name,target=sandbox.document.body)=>{
 let prevented=false;keydown({key:name,target,altKey:false,ctrlKey:false,metaKey:false,shiftKey:false,
 preventDefault(){prevented=true},stopPropagation(){},});return prevented;
};
assert.equal(key('ArrowDown'),true);
assert.equal(vm.runInContext('selectedQueueID',sandbox),'a');
assert.equal(key('ArrowDown',rows[0]),true);
assert.equal(vm.runInContext('selectedQueueID',sandbox),'b');
assert.equal(key('ArrowUp',rows[1]),true);
assert.equal(vm.runInContext('selectedQueueID',sandbox),'a');
assert.equal(rows[0].scrolled,true);
assert.equal(rows[0].focused,true);
const input={closest:sel=>sel.includes('input')?{}:null};
assert.equal(key('ArrowDown',input),false,'typing a field must not change insertion row');
assert.equal(vm.runInContext('selectedQueueID',sandbox),'a');
assert.equal(renders,3);
console.log('PASS v0.33: explorer compact, stamp status, keyboard shortcuts, queue Up/Down navigation.');
