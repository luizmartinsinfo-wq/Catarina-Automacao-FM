const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const vm=require('node:vm');

test('block deletion uses one WASAPI queue edit transaction, not two nested ones',()=>{
 const source=fs.readFileSync(path.join(__dirname,'web/queue-block-controls.js'),'utf8');
 const section=source.split('async function operateQueueBlock(')[1].split('async function startQueueEntry(')[0];
 assert.match(section,/await change\('queue',/);
 assert.doesNotMatch(section,/if\s*\(typeof engine\.nativeWithQueueEdit/);
});

test('queue redraw is held while an operator drags a song and resumes on release',()=>{
 const source=fs.readFileSync(path.join(__dirname,'web/app.js'),'utf8');
 const snippet=source.match(/function renderQueue\(\)\{[\s\S]*?\n\}/)?.[0];
 assert.ok(snippet,'renderQueue function must exist');
 const renders=[];
 const ui={catarinaQueueDragging:true};
 const context=vm.createContext({window:ui,renderProgramQueue:()=>renders.push('queue')});
 vm.runInContext(snippet,context);
 vm.runInContext('renderQueue()',context);
 assert.equal(renders.length,0,'do not rebuild draggable rows in the middle of a drag');
 assert.equal(ui.catarinaQueueNeedsRender,true);
 ui.catarinaQueueDragging=false;
 vm.runInContext('renderQueue()',context);
 assert.deepEqual(renders,['queue']);
 assert.equal(ui.catarinaQueueNeedsRender,false);
});

test('dragged queue is not rendered with stale data while its drop edit is still pending',()=>{
 const source=fs.readFileSync(path.join(__dirname,'web/dragdrop.js'),'utf8');
 assert.match(source,/if\(window\.catarinaQueueNeedsRender&&!audioDropBusy\)renderQueue\(\)/);
 assert.match(source,/finally\{audioDropBusy=false;window\.lastAudioDropAt=Date\.now\(\);if\(window\.catarinaQueueNeedsRender&&!window\.catarinaQueueDragging\)renderQueue\(\)\}/);
});
