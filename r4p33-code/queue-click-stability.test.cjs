const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const vm=require('node:vm');

test('clicar em um item apenas troca seleção, sem reconstruir lista ou rolar',()=>{
 const source=fs.readFileSync(path.join(__dirname,'web/queue-selection.js'),'utf8');
 const state={queue:[{id:'audio-1',trackId:'trilha-1'}]};
 const selected=[];
 const row={dataset:{entry:'audio-1'},classList:{toggle(cls,on){selected.push([cls,on])}}};
 const button={dataset:{selectEntry:'audio-1'},setAttribute(){},textContent:''};
 const box={scrollTop:427,querySelectorAll(selector){
  if(selector==='[data-entry],[data-playing-entry]')return [row];
  if(selector==='[data-select-entry]')return [button];
  return [];
 }};
 const elements={queue:box,queueInsertionLabel:{textContent:'',title:''},clearQueueSelection:{hidden:true}};
 const context=vm.createContext({
  state,engine:{nativeOfficial:false,active:null},txtPlanWindow:{blocks:[]},
  $:id=>elements[id],document:{addEventListener(){}},
  codedTitle:()=> 'Minha música',entryTrack:()=>({title:'Minha música'}),
  browsePlayed:false,queueLastUserBrowse:0,renderQueue(){throw Error('A lista inteira foi redesenhada!')}
 });
 vm.runInContext(source,context,{filename:'queue-selection.js'});
 vm.runInContext("selectQueueEntry('audio-1')",context);
 assert.equal(box.scrollTop,427);
 assert.ok(selected.some(([cls,on])=>cls==='queue-selected'&&on));
 assert.equal(button.textContent,'●');
 assert.equal(elements.queueInsertionLabel.textContent,'INSERIR APÓS: Minha música');
});

test('selecionar um áudio do TXT futuro pinta a linha e o círculo imediatamente',()=>{
 const source=fs.readFileSync(path.join(__dirname,'web/queue-selection.js'),'utf8');
 const selected=[];
 const choose={dataset:{selectPlan:'0:1'},setAttribute(name,value){this[name]=value},textContent:'○'};
 const row={dataset:{planRow:'0',planPosition:'1'},classList:{toggle(cls,on){selected.push([cls,on])}},querySelector:()=>choose};
 const box={scrollTop:318,querySelectorAll(selector){
  return selector==='.planned-code-row[data-plan-row]'?[row]:[];
 }};
 const elements={queue:box,queueInsertionLabel:{textContent:'',title:''},clearQueueSelection:{hidden:true}};
 const context=vm.createContext({
  state:{queue:[]},engine:{nativeOfficial:false,active:null},
  txtPlanWindow:{blocks:[{source:'GRADE',at:'2026-11-03T00:00:00-03:00',file:'03-11-2026.txt',revision:'hash',codes:['M001','V0032']}]},
  $:id=>elements[id],document:{addEventListener(){}},browsePlayed:false,queueLastUserBrowse:0,
  entryTrack:()=>null,codedTitle:()=>'',
  renderQueue(){throw Error('Clique não deve redesenhar a GRADE')}
 });
 vm.runInContext(source,context,{filename:'queue-selection.js'});
 vm.runInContext('selectPlannedAudio(0,1)',context);
 assert.equal(box.scrollTop,318);
 assert.ok(selected.some(([cls,on])=>cls==='queue-plan-selected'&&on));
 assert.equal(choose.textContent,'●');
 assert.equal(choose['aria-pressed'],'true');
 assert.match(elements.queueInsertionLabel.textContent,/INSERIR APÓS: V0032/);
});
