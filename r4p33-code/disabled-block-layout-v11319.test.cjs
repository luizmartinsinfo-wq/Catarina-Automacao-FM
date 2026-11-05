'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');
const read=name=>fs.readFileSync('web/'+name,'utf8');

test('blocos desativados permanecem como cartões na grade original',()=>{
 const code=read('queue-block-controls.js');
 assert.match(code,/keepDisabledBlocksInPlace\(box\)/);
 assert.match(code,/state\?\.disabledBlockAnchors/);
 assert.match(code,/anchor\.afterId/);
 assert.match(code,/anchor\.beforeId/);
 assert.match(code,/operator-inline-disabled/);
 assert.match(code,/plan\.disabled/);
 assert.match(code,/nativeWithQueueEdit\(edit\)/);
});

test('desativar e restaurar preservam a posição e não deixam áudio desativado na fila de playout',()=>{
 const source=fs.readFileSync('disabled_block_anchors.go','utf8');
 const plan=fs.readFileSync('plan_queue_controls.go','utf8');
 assert.match(source,/func rememberDisabledBlockAnchor/);
 assert.match(source,/func restoreDisabledBlockAtAnchor/);
 assert.match(plan,/restoreDisabledBlockAtAnchor\(st, key, entries\)/);
 assert.match(read('queue-block-controls.css'),/operator-inline-disabled/);
});

test('R4P22: após a passagem o bloco cinza fica ANTES do vizinho em JÁ TOCOU',()=>{
 const src=read('queue-block-controls.js');
 const snippet='function keepDisabledBlocksInPlace(box){'+src.split(' function keepDisabledBlocksInPlace(box){')[1].split('\n renderProgramQueue=function')[0];
 const card={classList:{add(){}},dataset:{}};
 const afterPlayed={dataset:{playedKey:'after'}};
 const beforePlayed={dataset:{playedKey:'before'}};
 const inserts=[];
 const box={
  querySelectorAll:selector=>selector.includes('played-item')?[beforePlayed,afterPlayed]:selector.includes('planned-block')?[card]:[],
  querySelector:()=>null,
  insertBefore:(item,target)=>inserts.push([item,target])
 };
 const context={state:{disabledBlockAnchors:{'txt-13/2026-11-03':{beforeId:'before',afterId:'after',position:5}}},
  txtPlanWindow:{blocks:[{disabled:true,scheduleId:'txt-13',at:'2026-11-03T10:00:00-03:00'}]},
  planIndexOf:()=>0};
 vm.runInNewContext(snippet,context);
 context.keepDisabledBlocksInPlace(box);
 assert.equal(inserts.length,1);
 assert.equal(inserts[0][0],card);
 assert.equal(inserts[0][1],afterPlayed);
});
