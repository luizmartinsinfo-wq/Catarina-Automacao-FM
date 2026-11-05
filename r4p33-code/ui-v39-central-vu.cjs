'use strict';
const assert=require('node:assert/strict'),fs=require('node:fs'),vm=require('node:vm');
const html=fs.readFileSync('web/index.html','utf8'),app=fs.readFileSync('web/app.js','utf8'),program=fs.readFileSync('web/programming.js','utf8');
assert.match(html,/id="mainStereoVU"/);assert.match(html,/data-vu="left"/);assert.match(html,/data-vu="right"/);
assert.match(html,/id="queueCenterDelay"/);assert.match(html,/id="backToCurrent"/);
assert.match(app,/createChannelSplitter\(2\)/);assert.match(app,/window\.catarinaAnalogVU\?\.update\(this\)/);
assert.match(program,/followApproachingChange/);assert.match(program,/scrollToProgram\(true\)/);

// Os dois VUs devem responder DIFERENTEMENTE ao áudio medido em L e R.
const hosts=['left','right'].map(()=>{
 const elements={'.vu-scale':{innerHTML:''},'.vu-needle':{style:{}}};
 return {elements,classes:new Set(),attrs:{},querySelector:name=>elements[name],classList:{toggle(){}},setAttribute(key,value){this.attrs[key]=value}};
});
const labels=[{textContent:''},{textContent:''}];
const vuContext={window:{},document:{querySelector:sel=>hosts[sel.includes('left')?0:1],getElementById:id=>labels[id==='vuLeftDB'?0:1]},Float32Array,Math,Number,Set};
vm.createContext(vuContext);vm.runInContext(fs.readFileSync('web/analog-vu.js','utf8'),vuContext);
const analyserWith=v=>({node:{getFloatTimeDomainData(data){data.fill(v)}},data:new Float32Array(1024)});
const engine={ctx:{state:'running'},stereoMeters:[analyserWith(.6),analyserWith(.1)]};
for(let i=0;i<4;i++)vuContext.window.catarinaAnalogVU.update(engine);
const angle=host=>Number(host.elements['.vu-needle'].style.transform.match(/[-\d.]+/)[0]);
assert.ok(angle(hosts[0])>angle(hosts[1]),'O ponteiro L deve subir mais que o R quando L recebe sinal maior');
assert.ok(Number(hosts[0].attrs['aria-valuenow'])>Number(hosts[1].attrs['aria-valuenow']));
assert.match(hosts[0].elements['.vu-scale'].innerHTML,/vu-tick/);
engine.stereoMeters=[analyserWith(0),analyserWith(0)];vuContext.window.catarinaAnalogVU.update(engine);
assert.equal(labels[0].textContent,'−∞ dB');

// O tempo padrão é 5 s e o operador pode escolher outro intervalo ou só a troca.
const saved=new Map(),selector={value:'',id:'queueCenterDelay'};
const box={clientHeight:400,scrollTop:50,style:{values:{},setProperty(k,v){this.values[k]=v}},querySelector:()=>({getBoundingClientRect:()=>({top:240,height:70})}),getBoundingClientRect:()=>({top:0})};
const doc={getElementById:id=>id==='queueCenterDelay'?selector:null,addEventListener(){}};
const programContext={window:{},document:doc,localStorage:{getItem:key=>saved.has(key)?saved.get(key):null,setItem:(key,v)=>saved.set(key,v)},cancelAnimationFrame(){},Date,Set,Math,Number,$:id=>id==='queue'?box:{},currentView:'studio'};
vm.createContext(programContext);vm.runInContext(program,programContext);
assert.equal(vm.runInContext('queueCenterDelay()',programContext),5);
assert.equal(selector.value,'5');
vm.runInContext('scrollToProgram(true)',programContext);
assert.equal(box.scrollTop,50+240-(400-70)/2);
assert.equal(box.style.values['--queue-leading-space'],'212px');
vm.runInContext('setQueueCenterDelay(10)',programContext);
assert.equal(vm.runInContext('queueCenterDelay()',programContext),10);
vm.runInContext('browsePlayed=true;queueLastUserBrowse=Date.now()-11000;',programContext);
vm.runInContext("followProgramPosition({mode:'playing',active:{track:{id:'music'}}})",programContext);
assert.equal(vm.runInContext('browsePlayed',programContext),false,'Deve centralizar automaticamente após a espera');
vm.runInContext('setQueueCenterDelay(0);browsePlayed=true;queueLastUserBrowse=Date.now()-11000;',programContext);
vm.runInContext("followProgramPosition({mode:'playing',active:{track:{id:'music'}}})",programContext);
assert.equal(vm.runInContext('browsePlayed',programContext),true,'Em só na troca, não deve centralizar pelo temporizador');
console.log('PASS v0.39: VUs L/R reais, leitura estéreo independente, centralização com 5 s padrão, ajustes e botão imediato.');
