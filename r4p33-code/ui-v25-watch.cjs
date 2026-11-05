'use strict';
const assert=require('node:assert/strict'),fs=require('node:fs'),vm=require('node:vm');
const html=fs.readFileSync('web/index.html','utf8'),server=fs.readFileSync('server.go','utf8'),ui=fs.readFileSync('web/app.js','utf8');
assert.match(html,/VERSÃO PILOTO · 0\.29\.0/);
assert.match(html,/id="txtRefreshCountdown"/);
assert.match(server,/POST \/api\/txt-scan/);
assert.match(server,/POST \/api\/played\/clear/);
assert.match(ui,/case 'clearPlayed'/);
const elements=new Map();
function $(id){if(!elements.has(id))elements.set(id,{textContent:'',classList:{toggle(){},add(){}},title:''});return elements.get(id)}
let redraw=0,alert='';
const window={hours:3,blocks:[],warnings:[],sources:[{source:'GRADE',day:'DOMINGO',file:'C:\\GRADE\\DOMINGO.txt',total:5,inQueue:3,remaining:0},{source:'MAPA',day:'DOMINGO',file:'C:\\MAPA\\MAPA.txt',total:2,inQueue:1,remaining:0}]};
const ctx={$,state:{settings:{textPlanEnabled:true,mapPlanEnabled:true}},api:async()=>window,renderQueue(){redraw++},toast:s=>alert=s,document:{addEventListener(){}}};
vm.createContext(ctx);
vm.runInContext(fs.readFileSync('web/automation.js','utf8'),ctx);
(async()=>{
 await vm.runInContext('refreshPlanWindow()',ctx);
 assert.match($('txtWindowSummary').textContent,/7 horários TXT lidos/);
 assert.match($('txtWindowSummary').textContent,/4 na fila/);
 assert.match($('txtWindowSummary').textContent,/0 bloco\(s\) futuros/);
 assert.match($('txtWindowSummary').title,/DOMINGO: 5 horários/);
 assert.ok(redraw>0);
 vm.runInContext('handleTXTWatch({checked:true,checkCount:2,checkedAt:new Date().toISOString(),nextCheckAt:new Date(Date.now()+5000).toISOString(),changed:["GRADE · DOMINGO"],replaced:1})',ctx);
 assert.match($('txtRefreshCountdown').textContent,/TXT em [45] s/);
 assert.match(alert,/GRADE · DOMINGO/);
 console.log('PASS v0.25: version badge, TXT watcher/countdown, loaded-vs-queued-vs-future status and clear-played endpoint.');
})().catch(e=>{console.error(e);process.exitCode=1});
