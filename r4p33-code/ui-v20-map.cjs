'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');
const html=fs.readFileSync('web/index.html','utf8');
for(const id of ['textPlanEnabled','textPlanPath','mapPlanEnabled','mapPlanPath','chooseMapPlan','checkMapPlan','mapPlanStatus','mapPlanPreview','mapPlanSample']){
 assert.equal((html.match(new RegExp('id="'+id+'"','g'))||[]).length,1,'missing or duplicated '+id);
}
const ui=new Map();
function $(id){if(!ui.has(id))ui.set(id,{value:'',checked:false,innerHTML:'',textContent:'',className:'',hidden:false,classList:{toggle(){}},insertAdjacentHTML(){}});return ui.get(id)}
const sent=[];
const state={tracks:[],settings:{textPlanEnabled:true,textPlanPath:'D:\\Radio\\GRADE',mapPlanEnabled:true,mapPlanPath:'D:\\Radio\\MAPA',clockVoice:'',autoInterleave:false,voiceBedEnabled:false,voiceBedNews:false}};
const day=new Date().getDay();
const block=(kind,ref)=>({at:'22:15',days:[day],hardStart:false,blockKind:kind,trackIds:[ref]});
const events={};
const ctx={
 state,$,voiceList:[],document:{addEventListener(name,handler){(events[name]||=[]).push(handler)}},
 api:async(name,payload)=>{
  sent.push([name,payload]);
  if(name==='text-plan')return {enabled:true,day:'SABADO',file:'D:\\Radio\\GRADE\\SABADO.txt',blocks:[block('', '@MUSICA')]};
  if(name==='map-plan')return {enabled:true,day:'SABADO',file:'D:\\Radio\\MAPA\\SABADO.txt',blocks:[block('commercial','@HC')]};
  if(name==='map-plan/check')return {blocks:[block('commercial','@HC')]};
  if(name==='pick-folder')return {path:'D:\\Radio\\MAPA2'};
  throw Error('Unexpected '+name);
 },
 esc:String,commandVoiceLabel:()=>'',codedTitle:t=>t.title,track:id=>({title:id,kind:'music'}),blockKindForRefs:()=> 'musical',toast(){},
 busy:async(_b,handler)=>handler(),
};
vm.createContext(ctx);
vm.runInContext(fs.readFileSync('web/automation.js','utf8'),ctx);
(async()=>{
 vm.runInContext('renderAutomationSettings()',ctx);
 assert.equal($('textPlanPath').value,'D:\\Radio\\GRADE');
 assert.equal($('mapPlanPath').value,'D:\\Radio\\MAPA');
 assert.equal($('mapPlanEnabled').checked,true);
 await vm.runInContext('refreshTextPlan()',ctx);
 assert.match($('textPlanStatus').textContent,/GRADE/);
 assert.match($('mapPlanStatus').textContent,/MAPA/);
 assert.match($('mapPlanPreview').innerHTML,/block-kind-commercial/);
 assert.match($('textPlanPreview').innerHTML,/block-kind-musical/);
 for(const h of events.click||[])await h({target:{closest(){return {id:'checkMapPlan'}}}});
 assert(sent.some(([name,payload])=>name==='map-plan/check'&&payload.path==='D:\\Radio\\MAPA'));
 console.log('PASS v0.20: distinct GRADE/MAPA UI fields, previews, commercial classification and MAPA validation path.');
})().catch(e=>{console.error(e);process.exitCode=1});
