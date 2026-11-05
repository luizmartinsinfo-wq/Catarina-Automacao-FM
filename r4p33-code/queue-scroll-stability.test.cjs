const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const vm=require('node:vm');

const source=fs.readFileSync(path.join(__dirname,'web/programming.js'),'utf8');

function scrollLab(stored='5'){
 const queue={matches:()=>false,contains:()=>false};
 const context=vm.createContext({
  $:id=>id==='queue'?queue:null,
  document:{activeElement:null,addEventListener(){},getElementById(){return null}},
  localStorage:{getItem:()=>stored,setItem(){}},
  currentView:'studio',
 });
 vm.runInContext('let selectedQueueID="";let didCenter=false;',context);
 vm.runInContext(source,context,{filename:'programming.js'});
 vm.runInContext('scrollToProgram=()=>{didCenter=true};browsePlayed=true;queueAutoCenterArmed=true;queueLastUserBrowse=Date.now()-9000;',context);
 return context;
}

test('operador selecionando itens não é puxado ao TOCANDO AGORA após 5 segundos',()=>{
 const ctx=scrollLab();
 vm.runInContext('selectedQueueID="item-da-fila";',ctx);
 vm.runInContext('followProgramPosition({mode:"playing",active:{track:{}}});',ctx);
 assert.equal(vm.runInContext('didCenter',ctx),false);
});

test('sem seleção ou ponteiro sobre a grade, retorno automático configurado ainda funciona',()=>{
 const ctx=scrollLab();
 vm.runInContext('followProgramPosition({mode:"playing",active:{track:{}}});',ctx);
 assert.equal(vm.runInContext('didCenter',ctx),true);
 assert.equal(vm.runInContext('queueAutoCenterArmed',ctx),false);
});

test('rolagem sintética após redesenhar a grade não dispara retorno automático repetido',()=>{
 const ctx=scrollLab();
 vm.runInContext('queueAutoCenterArmed=false;didCenter=false;followProgramPosition({mode:"playing",active:{track:{}}});',ctx);
 assert.equal(vm.runInContext('didCenter',ctx),false);
});

test('configuração padrão não força rolagem por temporizador',()=>{
 const ctx=scrollLab(null);
 vm.runInContext('followProgramPosition({mode:"playing",active:{track:{}}});',ctx);
 assert.equal(vm.runInContext('queueCenterDelay()',ctx),0);
 assert.equal(vm.runInContext('didCenter',ctx),false);
});

test('centralização perto da transição respeita a navegação manual',()=>{
 const ctx=scrollLab();
 vm.runInContext('followApproachingChange({mode:"playing",active:{track:{}}});',ctx);
 assert.equal(vm.runInContext('didCenter',ctx),false);
});

test('centralização desativada nunca ativa o retorno por temporizador',()=>{
 const ctx=scrollLab('-1');
 vm.runInContext('browsePlayed=true;queueAutoCenterArmed=true;queueLastUserBrowse=Date.now()-9000;',ctx);
 vm.runInContext('followProgramPosition({mode:"playing",active:{track:{}}});',ctx);
 assert.equal(vm.runInContext('didCenter',ctx),false);
});

test('redesenho da grade restaura a posição sem somar a rolagem antiga de novo',()=>{
 const compact=fs.readFileSync(path.join(__dirname,'web/queue-compact.js'),'utf8');
 const ctx=vm.createContext({document:{querySelector:()=>null},renderProgramQueue(){},updateTopTimers(){}});
 vm.runInContext(compact,ctx,{filename:'queue-compact.js'});
 // 400px antes do render; Chromium pode manter 400px ou zerar ao trocar o DOM.
 assert.equal(vm.runInContext('queueStableScrollTarget(0,1100,30)',ctx),1070);
 assert.equal(vm.runInContext('queueStableScrollTarget(400,700,30)',ctx),1070);
 assert.match(compact,/queueCenterDelay\(\)<0\|\|browsePlayed/);
 assert.match(fs.readFileSync(path.join(__dirname,'web/queue-scroll-v11315.css'),'utf8'),/overflow-anchor:none/);
});
