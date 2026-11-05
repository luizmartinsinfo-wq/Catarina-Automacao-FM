'use strict';
const assert=require('node:assert/strict'),fs=require('node:fs'),vm=require('node:vm');
const html=fs.readFileSync('web/index.html','utf8');
assert.match(html,/queue-compact\.js/);assert.match(html,/queue-compact\.css/);
assert.match(html,/id="readingBed"/);assert.match(html,/id="liveReadingBed"/);
const context={document:{querySelector(){return null}},
 entryTrack:e=>({kind:e.trackId==='reading'?'reading':'music',duration:e.trackId==='short'?30:90}),
 trackDuration:t=>t.duration,programLoop:()=>false,timerText:s=>`${Math.floor(s/60)}:${String(s%60).padStart(2,'0')}`,
 renderProgramQueue(){},updateTopTimers(){}};
vm.createContext(context);vm.runInContext(fs.readFileSync('web/queue-compact.js','utf8'),context);
const total=vm.runInContext('queueBlockTotal([{trackId:"short"},{trackId:"long"}])',context);
assert.equal(total.total,120);assert.equal(total.missing,0);assert.equal(total.manual,false);
const manual=vm.runInContext('queueBlockTotal([{trackId:"short"},{trackId:"@PAUSA"}])',context);
assert.equal(manual.total,30);assert.equal(manual.manual,true);
console.log('PASS v0.28: block duration sums, variable-length pause and compact queue assets.');
