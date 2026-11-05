'use strict';
const assert=require('node:assert/strict'),fs=require('node:fs'),vm=require('node:vm');
const buttonEvents={},documentEvents={},calls=[],classes=()=>({add(){},remove(){},toggle(){}});
const rows=[
 {dataset:{entry:'um'},getBoundingClientRect:()=>({top:220,height:60}),classList:classes()},
 {dataset:{entry:'dois'},getBoundingClientRect:()=>({top:280,height:60}),classList:classes()},
 {dataset:{entry:'tres'},getBoundingClientRect:()=>({top:340,height:60}),classList:classes()}
];
const button={draggable:true,classList:classes(),addEventListener(type,fn){buttonEvents[type]=fn},
 setPointerCapture(){this.captured=true},hasPointerCapture(){return this.captured},releasePointerCapture(){this.captured=false}};
const list={scrollTop:0,classList:classes(),querySelectorAll(){return rows},getBoundingClientRect(){return {left:100,right:450,top:200,bottom:580,height:380}}};
const document={querySelector(){return null},body:{classList:classes(),append(){}},createElement(){return {style:{},classList:classes(),setAttribute(){},remove(){}}},addEventListener(type,fn){documentEvents[type]=fn}};
const context={document,window:{addEventListener(){}},$:()=>list,requestAnimationFrame:()=>1,cancelAnimationFrame(){},
 change:async(route,body)=>calls.push({route,body}),toast(){},insertQueueReferences(){},Date,Math};
context.$=id=>id==='queueQuickPause'?button:list;
vm.runInNewContext(fs.readFileSync('web/pause-pointer-drag.js','utf8'),context);
(async()=>{
assert.equal(button.draggable,false,'main PAUSA button must allow pointer dragging');
const pt=(x,y)=>({pointerId:7,button:0,isPrimary:true,currentTarget:button,clientX:x,clientY:y,preventDefault(){},stopPropagation(){}});
buttonEvents.pointerdown(pt(150,130));
buttonEvents.pointermove(pt(230,280));
assert.equal(context.window.quickPauseTargetAt(230,285),'dois');
await Promise.resolve(buttonEvents.pointerup(pt(230,285)));
assert.equal(calls.length,1);
assert.equal(calls[0].route,'queue');
assert.deepEqual(Array.from(calls[0].body.trackIds),['@PAUSA']);
assert.equal(calls[0].body.beforeId,'dois');
buttonEvents.pointerdown(pt(150,130));buttonEvents.pointermove(pt(230,345));
await Promise.resolve(buttonEvents.pointerup(pt(230,345)));
assert.equal(calls.length,2,'dragging the single + PAUSA button must insert again');
assert.equal(calls[1].body.beforeId,'tres');
let duplicateClickStopped=false;
documentEvents.click({target:{closest:()=>button},preventDefault(){},stopImmediatePropagation(){duplicateClickStopped=true}});
assert.equal(duplicateClickStopped,true,'synthesized post-drag click must be ignored');
buttonEvents.pointerdown(pt(150,130));buttonEvents.pointermove(pt(700,150));await Promise.resolve(buttonEvents.pointerup(pt(700,150)));
assert.equal(calls.length,2,'releasing outside queue must not add PAUSA');
assert.doesNotMatch(fs.readFileSync('web/broadcast-tools.js','utf8'),/queue-pause-drag|⠿ ARRASTAR/,'no second drag control in queue header');
assert.match(fs.readFileSync('web/studio-layout.js','utf8'),/e\.target\.closest\('\.queue-head-actions,\[data-drag-command\]'\)/);
console.log('PASS v0.30.2: single PAUSA control drags without selection, no duplicate click, outside drops ignored.');
})().catch(error=>{console.error(error);process.exitCode=1});
