'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');
const html=fs.readFileSync('web/index.html','utf8');
for(const id of ['txtBlockDialog','txtBlockForm','txtBlockTitle','txtBlockItems','txtBlockCode','txtCodeSuggestions','txtBlockAdd','txtBlockSave']){
 assert.equal((html.match(new RegExp('id="'+id+'"','g'))||[]).length,1,'missing/duplicated '+id);
}
assert.match(html,/txt-block-editor.js/);
const elements=new Map();
function $(id){if(!elements.has(id))elements.set(id,{value:'',textContent:'',innerHTML:'',scrollTop:0,clientHeight:650,style:{setProperty(){}},classList:{toggle(){}},dataset:{},showModal(){this.open=true},close(){this.open=false},focus(){},addEventListener(){},querySelector(){return null},querySelectorAll(){return []}});return elements.get(id)}
const block={source:'MAPA',kind:'commercial',at:'2026-10-25T00:30:00-03:00',file:'D:\Radio\MAPA\MAPA.txt',revision:'abc',codes:['HC','FARMACIA','VHT'],trackIds:['@HC','@PENDENTE:FARMACIA','@VINHETA'],hardStart:false};
const state={tracks:[],queue:[],played:[],audioFolders:[],speechCommands:[],smartScripts:[],settings:{mapPlanEnabled:true,textPlanEnabled:false}};
const ctx={state,$,txtPlanWindow:{hours:24,blocks:[block],warnings:[]},document:{addEventListener(){}},engine:{active:null,mode:'stopped'},COMMANDS:{'@HC':{title:'Hora certa',kind:'voice'},'@VINHETA':{title:'Vinheta',kind:'jingle'}},entryTrack:e=>e.trackId.startsWith('@PENDENTE')?{title:'ARQUIVO NÃO ENCONTRADO · FARMACIA',kind:'missing',code:'FARMACIA'}:{title:e.trackId==='@HC'?'Hora certa':'Vinheta',kind:'voice',code:e.trackId.slice(1)},codedTitle:t=>t?.title||'Inexistente',trackDuration:()=>0,duration:()=> '--:--',esc:s=>String(s).replace(/&/g,'&amp;').replace(/</g,'&lt;'),normalizeQueueSelection(){},updateQueueSelectionStatus(){},metadataProbe:null,requestAnimationFrame:()=>0,cancelAnimationFrame(){},toast(){}};
vm.createContext(ctx);
vm.runInContext(fs.readFileSync('web/programming.js','utf8'),ctx);
vm.runInContext('renderProgramQueue()',ctx);
const queue=$('queue').innerHTML;
assert.equal((queue.match(/class="planned-code-row/g)||[]).length,3,'codes should appear on separate lines');
assert.match(queue,/COMERCIAL · \d{2}:\d{2}/);
assert.match(queue,/ARQUIVO NÃO ENCONTRADO · FARMACIA/);
assert.match(queue,/data-plan-edit="0"/);
vm.runInContext(fs.readFileSync('web/txt-block-editor.js','utf8'),ctx);
vm.runInContext('openTXTBlockEditor(0)',ctx);
assert.equal($('txtBlockDialog').open,true);
vm.runInContext('moveTXTCode(2,0)',ctx);
assert.deepEqual(JSON.parse(vm.runInContext('JSON.stringify(txtBlockDraft.codes)',ctx)),['VHT','HC','FARMACIA']);
$('txtBlockCode').value='MERCADO';
vm.runInContext('insertTXTCode()',ctx);
assert.deepEqual(JSON.parse(vm.runInContext('JSON.stringify(txtBlockDraft.codes)',ctx)),['VHT','MERCADO','HC','FARMACIA']);
assert.match($('txtBlockItems').innerHTML,/data-txt-remove/);
console.log('PASS v0.23: commercial time header expands to one row per code, missing codes visible, editor reorders and inserts.');
