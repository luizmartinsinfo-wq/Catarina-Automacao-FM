'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');
const html=fs.readFileSync('web/index.html','utf8');
for(const id of ['studioPlanHours','studioPlanRefresh','studioPlanJump','textPlanHours','textPlanEmergency','detectTXTDirectories','txtWindowSummary']){
 assert.equal((html.match(new RegExp('id="'+id+'"','g'))||[]).length,1,'missing or duplicate '+id);
}
for(const n of ['1','2','3','12','24'])assert(html.includes('<option value="'+n+'">'+n+' hora'),n+'h not configured');
const controls=new Map();
function $(id){if(!controls.has(id))controls.set(id,{value:'',checked:false,innerHTML:'',textContent:'',className:'',hidden:false,classList:{toggle(){},add(){}},insertAdjacentHTML(){}});return controls.get(id)}
const state={tracks:[],queue:[],settings:{textPlanEnabled:true,textPlanPath:'D:\Radio\GRADE',mapPlanEnabled:true,mapPlanPath:'D:\Radio\MAPA',planHours:24,autoFill:false,clockVoice:'',autoInterleave:false,voiceBedEnabled:false,voiceBedNews:false}};
let renderCalls=0;
const ctx={state,$,voiceList:[],document:{addEventListener(){}},renderQueue(){renderCalls++},api:async name=>{
 if(name==='plan-window')return {hours:24,blocks:[{source:'GRADE',at:'2026-10-24T22:00:00-03:00',trackIds:['@HC']}],warnings:[]};
 throw Error('unexpected api '+name);
}};
vm.createContext(ctx);
vm.runInContext(fs.readFileSync('web/automation.js','utf8'),ctx);
vm.runInContext('renderAutomationSettings()',ctx);
assert.equal($('textPlanHours').value,'24');
assert.equal($('studioPlanHours').value,'24');
assert.equal($('textPlanEmergency').checked,false);
(async()=>{
 await vm.runInContext('refreshPlanWindow()',ctx);
 assert.match($('txtWindowSummary').textContent,/1 bloco/);
 assert.match($('txtWindowSummary').textContent,/24h/);
 assert.equal(renderCalls,1);
 console.log('PASS v0.22: future TXT load, horizon controls, emergency mode and queue refresh.');
})().catch(e=>{console.error(e);process.exitCode=1});
