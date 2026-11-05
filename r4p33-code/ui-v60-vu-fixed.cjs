'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');

const source=fs.readFileSync('web/vu-customizer.js','utf8');
const html=fs.readFileSync('web/index.html','utf8');
const css=fs.readFileSync('web/vu-customizer.css','utf8');
assert.doesNotMatch(html,/<b>CATARINA<\/b>/,'sem nome CATARINA nos medidores');
assert.doesNotMatch(source,/createElement\('button'\)/,'sem botões de mover, cadeado ou engrenagem');
assert.doesNotMatch(source,/vuLockSetting|data-vu-setting="position"|pointerdown/,'sem ajustes de posição ou arrasto');
assert.doesNotMatch(css,/\.vu-(?:move|gear|lock)(?:\s|,|\{)/,'sem estilos de ícones obsoletos');

const added={};const prefWrites=[];const dummy={};
const rect=()=>({left:0,right:100,top:0,bottom:60,width:100,height:60});
const create=(id='')=>({
 id,dataset:{},innerHTML:'',className:'',style:{removeProperty(){}},
 classList:{remove(){},toggle(){}},parentElement:null,
 append(child){child.parentElement=this;this.lastChild=child},
 before(child){child.parentElement=this},
 querySelector(selector){return selector==='#vuRestore'?restore:null},
 addEventListener(event,fn){added[id+':'+event]=fn},
 scrollIntoView(){},getBoundingClientRect:rect,
});
const restore=create('restore');
const host=create('mainStereoVU');
host.querySelectorAll=()=>['left','right'].map(side=>{
 const needle={style:{}},label={textContent:''};
 return {
  classList:{toggle(){}},setAttribute(){},
  querySelector(selector){
   if(selector==='.vu-dial')return {after(){}};
   if(selector==='.vu-needle')return needle;
   if(selector==='.vu-foot strong')return label;
  },
 };
});
const player=create('player');
player.querySelector=selector=>selector==='.seek'?dummy:selector==='.transport'?create('transport'):null;
const topbar=create('topbar');
topbar.insertBefore=child=>{child.parentElement=topbar;topbar.dock=child};
const settings=create('settings');
const sensitivity={textContent:''};
const inputs=['model','palette','sensitivity'].map(v=>({dataset:{vuSetting:v},value:''}));
const stored=JSON.stringify({position:'free',locked:false,model:'dark',palette:'blue',sensitivity:7,x:100,y:100});
const context=vm.createContext({
 document:{
  getElementById:id=>id==='mainStereoVU'?host:id==='vuSensitivityText'?sensitivity:null,
  querySelector:selector=>selector==='.playout-panel'?player:selector==='.topbar'?topbar:selector==='#view-settings .settings-grid'?settings:null,
  querySelectorAll:()=>inputs,
  createElement:tag=>{const el=create(tag);if(tag==='div')el.firstElementChild={style:{}};return el},
 },
 localStorage:{getItem:key=>key==='catarina.vu.options.v42'?stored:null,setItem:(k,v)=>prefWrites.push(JSON.parse(v))},
 window:{catarinaAnalogVU:{}},
 requestAnimationFrame:()=>0,
});
vm.runInContext(source,context);
assert.equal(host.parentElement,topbar.dock,'VU fixo na barra superior');
assert.equal(context.window.catarinaAnalogVU.preferences().position,'topbar','posição antiga livre não é restaurada');
assert.equal(context.window.catarinaAnalogVU.preferences().locked,true);
assert.equal(host.dataset.model,'dark','modelo antigo preservado');
assert.equal(host.dataset.palette,'blue','cor antiga preservada');
assert.equal(inputs[0].value,'dark');
assert.match(settings.lastChild.innerHTML,/data-vu-setting="model"/);
assert.match(settings.lastChild.innerHTML,/data-vu-setting="palette"/);
assert.match(settings.lastChild.innerHTML,/data-vu-setting="sensitivity"/);
added['article:input']({target:{dataset:{vuSetting:'model'},value:'led'}});
assert.equal(host.dataset.model,'led','modelo LED selecionável nos Ajustes');
assert.equal(host.parentElement,topbar.dock,'trocar modelo não move o VU');
assert.equal(prefWrites.at(-1).position,'topbar');
added['restore:click']();
assert.equal(host.dataset.model,'retro','restaurar repõe o medidor retrô');
assert.equal(host.parentElement,topbar.dock);
console.log('OK: VU sem marca ou ícones extras, fixo e com modelos/cores nos Ajustes.');
