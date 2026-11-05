const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const vm=require('node:vm');

const source=fs.readFileSync(path.join(__dirname,'web/queue-selection.js'),'utf8');

function createQueueLab({queue=['locucao','depois'],reserved='ana-castela',onRelease}={}){
 const calls=[];
 const state={queue:queue.map(id=>({id,trackId:id}))};
 const window={catarinaNativeOfficialPending:reserved?{entry:{id:reserved,trackId:reserved}}:null};
 const engine={nativeOfficial:true,active:null,nativeReleasePrepared:async()=>{
  if(!window.catarinaNativeOfficialPending)return false;
  calls.push('release');
  if(onRelease)await onRelease();
  state.queue.unshift(window.catarinaNativeOfficialPending.entry);
  window.catarinaNativeOfficialPending=null;
  return true;
 }};
 engine.nativeWithQueueEdit=async work=>{calls.push('edit');await engine.nativeReleasePrepared();return work()};
 const queueBox={querySelectorAll:()=>[]};
 const elements={queue:queueBox,queueInsertionLabel:{textContent:'',title:''},clearQueueSelection:{hidden:true}};
 const context=vm.createContext({state,window,engine,calls,browsePlayed:false,queueLastUserBrowse:0,
  change:async(endpoint,body)=>engine.nativeWithQueueEdit(async()=>{calls.push({endpoint,body});return {ok:true}}),
  toast:s=>calls.push('toast: '+s),
  renderQueue:()=>{},playbackDone:()=>false,
  $:id=>elements[id]||null,entryTrack:()=>({title:'Áudio da rádio'}),codedTitle:()=> 'Áudio da rádio',
  document:{addEventListener(){}},
 });
 vm.runInContext(source,context,{filename:'queue-selection.js'});
 return {context,calls,state};
}

test('áudio preparado aparece como 1º item normal e pode ser selecionado',()=>{
 const lab=createQueueLab();
 assert.deepEqual(Array.from(vm.runInContext('visibleQueueEntries().map(q=>q.id)',lab.context)),['ana-castela','locucao','depois']);
 assert.equal(vm.runInContext('visibleQueueEntries().length',lab.context),3);
 vm.runInContext('selectQueueEntry("ana-castela")',lab.context);
 assert.equal(vm.runInContext('selectionAnchor(selectionSnapshot()).afterId',lab.context),'ana-castela');
});

test('reserva Qt recem identificada nao aparece duas vezes na grade',()=>{
 const lab=createQueueLab({queue:['ana-castela','depois'],reserved:'ana-castela'});
 assert.deepEqual(Array.from(vm.runInContext('visibleQueueEntries().map(q=>q.id)',lab.context)),['ana-castela','depois']);
});

test('subir locução devolve primeiro o áudio WASAPI à fila verdadeira',async()=>{
 const lab=createQueueLab();
 await vm.runInContext('moveQueueUp("locucao")',lab.context);
 assert.equal(lab.calls[0],'edit');
 assert.equal(lab.calls[1],'release');
 assert.equal(lab.calls[2].endpoint,'queue');
 assert.equal(lab.calls[2].body.action,'move');
 assert.equal(lab.calls[2].body.entryId,'locucao');
 assert.equal(lab.calls[2].body.direction,-1);
});

test('sem reserva, a fila continua editável e nenhum cancelamento ocorre',async()=>{
 const lab=createQueueLab({reserved:''});
 await vm.runInContext('moveQueueUp("depois")',lab.context);
 assert.deepEqual(lab.calls.map(x=>typeof x==='string'?x:x.body.action),['edit','move']);
});

test('se o crossfade já começou, impede a mudança da ordem sem inconsistência',async()=>{
 const lab=createQueueLab({onRelease:async()=>{throw new Error('transição já iniciou')}});
 await assert.rejects(vm.runInContext('moveQueueUp("locucao")',lab.context),/transição já iniciou/);
 assert.deepEqual(lab.calls,['edit','release']);
});
