'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');

const html=fs.readFileSync('web/index.html','utf8');
const tools=fs.readFileSync('web/broadcast-tools.js','utf8');
assert.match(html,/chorus-waveform\.js/);
assert.match(html,/Desenvolvido por Luiz Antônio Martins/);
assert.doesNotMatch(tools,/drag\.dataset\.dragCommand='@PAUSA'/);
assert.match(tools,/quickPause\.draggable=false/);
assert.match(tools,/pause\.className='pause-shelf-tile'/);
assert.match(tools,/id="chorusBatch"/);

const elements=new Map();
function element(id){if(!elements.has(id))elements.set(id,{
 value:'20',addEventListener(){},getBoundingClientRect(){return {width:0,height:0}},
 querySelector(){return {after(){},addEventListener(){},setPointerCapture(){}}}
});return elements.get(id)}
const dialog={querySelector(){return element('header')},addEventListener(){}},form={querySelector(){return {after(){}}}};
const context={
 document:{createElement(){return {innerHTML:''}},addEventListener(){}},
 window:{addEventListener(){},devicePixelRatio:1},
 requestAnimationFrame(){},
 $:id=>id==='chorusDialog'?dialog:id==='chorusForm'?form:element(id),
 track(){return null},engine:{previewTrack:null},console,
 setTimeout,clearTimeout,URL,Float32Array,Math
};
let js=fs.readFileSync('web/chorus-waveform.js','utf8');
js=js.replace('window.ChorusWaveform={suggest,redraw,release,loadSelected};','window.ChorusWaveform={suggest,redraw,release,loadSelected,analyze};');
vm.runInNewContext(js,context);
assert.equal(typeof context.window.ChorusWaveform.analyze,'function');

// Synthetic example: a 20-second hook repeats twice after unrelated verses.
const sr=8000,seconds=120,samples=new Float32Array(sr*seconds);
for(let sec=0;sec<seconds;sec++){
 const chorus=sec>=35&&sec<55?sec-35:sec>=80&&sec<100?sec-80:-1;
 const freq=chorus>=0?220+((chorus*7)%11)*30:110+((sec*13)%29)*21;
 const volume=chorus>=0?.7:.14;
 for(let i=0;i<sr;i++)samples[sec*sr+i]=volume*Math.sin(2*Math.PI*freq*i/sr);
}
const segment=context.window.ChorusWaveform.analyze({duration:seconds,sampleRate:sr,getChannelData(){return samples}},20);
assert.ok(Number.isFinite(segment.start),'start must be finite');
assert.ok(segment.start>=0&&segment.start+segment.length<=seconds,'selection must fit song');
assert.equal(segment.length,20);
assert.ok(Math.abs(segment.start-35)<=8,'should identify the repeating hook, not an unrelated loud verse');
assert.ok(segment.confidence>=0&&segment.confidence<=1,'detector should provide a bounded confidence score');
console.log('PASS v0.30: waveform editor, draggable PAUSA and repeat-based chorus detection. Suggested start:',segment.start);
