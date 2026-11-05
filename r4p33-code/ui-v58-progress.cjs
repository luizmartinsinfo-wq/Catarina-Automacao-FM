'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');
const makeElement=()=>({
 dataset:{},attrs:{},style:{},children:[],handlers:{},isConnected:true,
 setAttribute(key,value){this.attrs[key]=value},
 append(...children){for(const child of children){child.parentElement=this;this.children.push(child)}},
 addEventListener(key,listener){(this.handlers[key]??=[]).push(listener)},
 getBoundingClientRect(){return {left:100,width:100}},
 setPointerCapture(pointerId){this.captured=pointerId},
 hasPointerCapture(pointerId){return this.captured===pointerId},
 releasePointerCapture(){this.captured=undefined},
 classList:{toggle(){},add(){},remove(){}},
});
let card=makeElement();card.dataset.playingEntry='item-7';
const menu=makeElement();
let renderCalls=0;
class AudioEngine{
 frame(){this.frameCalls=(this.frameCalls||0)+1}
}
const engine=new AudioEngine();
engine.active={entry:{id:'item-7'},track:{id:'audio-7'},audio:{currentTime:0,duration:120}};
engine.mode='playing';
let animationFrameId=0;
const pendingFrames=[];
const data=new Map();const body=makeElement();const window={};
const sandbox={
 document:{querySelector:selector=>selector.includes('queue-tools-menu')?menu:card,createElement:makeElement,body,addEventListener(){}},
 AudioEngine,engine,window,leaseReady:true,
 localStorage:{getItem:key=>data.get(key)??null,setItem:(key,value)=>data.set(key,value)},toast(){},
 renderProgramQueue:()=>{renderCalls++},
 playbackStart:()=>0,playbackLength:()=>120,
 requestAnimationFrame:callback=>{pendingFrames.push(callback);return ++animationFrameId},
};
vm.runInNewContext(fs.readFileSync('web/queue-progress-v58.js','utf8'),sandbox);
let bar=card.children.at(-1),fill=bar.children[0];
assert.equal(fill.style.width,'0.000%','começa vazia');
engine.active.audio.currentTime=60;engine.frame();
assert.equal(fill.style.width,'50.000%','acompanha a metade da música');
engine.active.audio.currentTime=60.04;pendingFrames.shift()();
assert.equal(fill.style.width,'50.033%','atualiza até frações de segundo, sem saltos de 0,08%');
engine.mode='paused';engine.frame();
assert.equal(fill.style.width,'50.033%','permanece no lugar durante pausa');
engine.mode='playing';engine.active.audio.currentTime=120;engine.frame();
assert.equal(fill.style.width,'100.000%','termina cheia');
assert.equal(bar.attrs.role,'progressbar','o controle fica bloqueado por padrão');
assert.equal(window.catarinaQueueSeekTo(.2),false,'não muda a transmissão com a trava');
const checkbox=menu.children[0].children[1];
checkbox.checked=true;checkbox.handlers.change[0]();
assert.equal(bar.attrs.role,'slider','libera o controle nas Ferramentas');
assert.equal(window.catarinaQueueSeekTo(.5),true,'permite avançar ao meio');
assert.equal(engine.active.audio.currentTime,60);
const pointer=(x)=>({pointerId:3,button:0,isPrimary:true,clientX:x,preventDefault(){},stopPropagation(){}});
bar.handlers.pointerdown[0](pointer(120));bar.handlers.pointermove[0](pointer(175));
assert.equal(fill.style.width,'75.000%','arrastar visualiza a nova posição');
assert.equal(engine.active.audio.currentTime,60,'não muda o ar antes de soltar');
bar.handlers.pointerup[0](pointer(175));
assert.equal(engine.active.audio.currentTime,90,'aplica a posição ao soltar o mouse');
checkbox.checked=false;checkbox.handlers.change[0]();
assert.equal(window.catarinaQueueSeekTo(.1),false,'volta a bloquear');
card.isConnected=false;card=makeElement();card.dataset.playingEntry='item-7';
sandbox.renderProgramQueue();bar=card.children.at(-1);fill=bar.children[0];
assert.equal(fill.style.width,'75.000%','retoma a posição após redesenhar a grade');
assert.equal(renderCalls,1);
assert.equal(bar.attrs.role,'progressbar');
console.log('OK: andamento, pausa, trava, clique, arraste e redesenho da grade.');
