'use strict';
// Minimal DOM/event simulation for the new Studio prompt library.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');

const events={};
const nodes=new Map();
const el=id=>{
 if(!nodes.has(id))nodes.set(id,{id,value:'',innerHTML:'',textContent:'',scrollTop:0,hidden:false,tabIndex:0,attrs:{},setAttribute(name,value){this.attrs[name]=value},focus(){}});
 return nodes.get(id);
};
const state={smartScripts:[
 {id:'open',name:'Abertura',program:'Bom Dia 87',position:1,code:'ABERTURA',policy:'fresh',presetId:'voice',text:'Hoje vamos começar.'},
 {id:'weather',name:'Previsão do tempo',program:'Bom Dia 87',position:2,code:'TEMPO',policy:'reuse',text:'{{tempo}}'},
 {id:'pet',name:'Minuto Pet',program:'Chega Mais',position:3,code:'PET',policy:'fresh',text:'Cães e gatos'}
 ],speechCommands:[{id:'clock',name:'Hora e Data',code:'DATA',type:'text'}],ttsPresets:[{id:'voice',voice:'Kore',name:'Ingrid'}],queue:[]};
const calls=[],dropCalls=[];
const ctx={
 state,$:el,Date,localStorage:{values:{},getItem(key){return this.values[key]},setItem(key,val){this.values[key]=val}},
 window:{lastAudioDropAt:0},
 document:{addEventListener(name,handler){(events[name]||=[]).push(handler)},querySelectorAll(){return []}},
 esc:s=>String(s??'').replaceAll('&','&amp;').replaceAll('"','&quot;').replaceAll('<','&lt;'),
 sortedProgramPrompts:scripts=>[...scripts].sort((a,b)=>a.program.localeCompare(b.program,'pt-BR')||a.position-b.position),
 commandVoiceLabel:command=>command.id==='clock'?'Locutor do horário':'',
 programReference:id=>id.startsWith('@SMART:')||id.startsWith('@TTS:'),
 track:()=>null,
 insertQueueReferences:async refs=>{calls.push([...refs]);return {entries:[{id:'queued-1'}]}},
 change:async(...args)=>{dropCalls.push(args);return {}},
 showView:async()=>{},smartLoadScript:()=>{},renderSmartDJ:()=>{},openSpeechCommand:()=>{},toast:()=>{},
 smartDirty:false,smartSelected:'',confirm:()=>true,
};
vm.createContext(ctx);
vm.runInContext(fs.readFileSync('web/prompt-library.js','utf8'),ctx);
vm.runInContext(fs.readFileSync('web/studio-tools.js','utf8'),ctx);
vm.runInContext(fs.readFileSync('web/dragdrop.js','utf8'),ctx);

async function dispatch(name,target,extra={}){
 const event={target,detail:1,key:'',preventDefault(){this.prevented=true},...extra};
 for(const handler of events[name]||[])await handler(event);
 return event;
}
const tile=(id,kind='div',child=false)=>({
 dataset:{dragCommand:id},
 closest(selector){
  if(selector==='button')return child?{id:'edit'}:kind==='button'?this:null;
  if(selector.includes('[data-drag-command]'))return this;
  return null;
 },
 matches(selector){return selector.includes('[data-drag-command]')}
});
(async()=>{
 el('studioPromptSearch').value='';
 vm.runInContext('renderStudioPromptShelf()',ctx);
 const html=el('studioPromptShelf').innerHTML;
 assert.match(html,/Bom Dia 87/);
 assert.match(html,/Chega Mais/);
 assert.match(html,/data-drag-command="@SMART:weather"/);
 assert.match(html,/data-drag-command="@TTS:clock"/);
 assert.match(html,/Reutilizar áudio/);
 assert.match(html,/Novo áudio/);
 assert.match(html,/Kore/);
 assert.equal(el('studioPromptCount').textContent,'3 prompt(s) · 1 comando(s)');
 const before=html;
 vm.runInContext('renderStudioPromptShelf()',ctx);
 assert.equal(el('studioPromptShelf').innerHTML,before);
 el('studioPromptSearch').value='chega mais';
 await dispatch('input',{id:'studioPromptSearch'});
 assert.match(el('studioPromptShelf').innerHTML,/@SMART:pet/);
 assert.doesNotMatch(el('studioPromptShelf').innerHTML,/@SMART:open/);
 el('studioPromptSearch').value='';
 await dispatch('input',{id:'studioPromptSearch'});
 vm.runInContext('setStudioToolTab("prompts")',ctx);
 assert.equal(el('studioPromptsPane').hidden,false);
 assert.equal(el('studioCommandsPane').hidden,true);
 assert.equal(el('studioButtonsPane').hidden,true);
 assert.equal(ctx.localStorage.values['catarina.studio-tools-tab.v1'],'prompts');
 await dispatch('dblclick',tile('@SMART:open'));
 await dispatch('dblclick',tile('@TTS:clock','button'));
 await dispatch('dblclick',tile('@SMART:pet','div',true)); // Editar button must not insert
 assert.equal(JSON.stringify(calls),JSON.stringify([['@SMART:open'],['@TTS:clock']]));
 await dispatch('keydown',tile('@SMART:weather'),{key:'Enter',repeat:false});
 assert.equal(JSON.stringify(calls.at(-1)),JSON.stringify(['@SMART:weather']));
 // Real dragstart payload and a drop onto the top half of the 2nd queue row.
 const dragData={data:{},types:[],setData(type,value){this.data[type]=value;this.types=Object.keys(this.data)},getData(type){return this.data[type]||''}};
 const dragged=tile('@SMART:pet');
 await dispatch('dragstart',dragged,{dataTransfer:dragData});
 assert.equal(JSON.parse(dragData.data['application/x-catarina-command']).trackId,'@SMART:pet');
 state.queue=[{id:'a',trackId:'m1'},{id:'b',trackId:'m2'}];
 const row={dataset:{entry:'b'},getBoundingClientRect(){return {top:100,height:40}}};
 const firstRow={dataset:{entry:'a'},getBoundingClientRect(){return {top:60,height:40}}};
 const list=el('queue');list.getBoundingClientRect=()=>({left:0,right:300,top:0,bottom:500});list.querySelector=()=>null;list.querySelectorAll=()=>[firstRow,row];
 const dropTarget={closest(selector){if(selector==='.cart[data-cart]')return null;if(selector==='.queue-panel')return {};if(selector==='.queue-item[data-entry]')return row;return null}};
 await dispatch('drop',dropTarget,{dataTransfer:dragData,clientX:100,clientY:105,stopPropagation(){}});
 assert.equal(dropCalls.length,1);
 assert.equal(dropCalls[0][0],'queue');
 assert.equal(JSON.stringify(dropCalls[0][1]),JSON.stringify({action:'add',trackIds:['@SMART:pet'],beforeId:'b'}));
 console.log('PASS v0.19: searchable/grouped prompt list, @SMART/@TTS references, policies, saved tabs, double-click, Enter and actual drag/drop insertion before queue row; Editar excluded.');
})().catch(error=>{console.error(error);process.exitCode=1});
