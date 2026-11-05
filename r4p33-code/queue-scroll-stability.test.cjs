const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const vm=require('node:vm');

const source=fs.readFileSync(path.join(__dirname,'web/programming.js'),'utf8');

function scrollLab(stored='5',hover=false){
 const queue={matches:()=>hover,contains:()=>false};
 const storage={value:stored};
 const context=vm.createContext({
  $:id=>id==='queue'?queue:null,
  document:{activeElement:null,addEventListener(){},getElementById(){return null},querySelector(){return null}},
  localStorage:{getItem:()=>storage.value,setItem(_key,value){storage.value=value}},
  currentView:'studio',
 });
 vm.runInContext('let selectedQueueID="";let didCenter=false;',context);
 vm.runInContext(source,context,{filename:'programming.js'});
 vm.runInContext('scrollToProgram=()=>{didCenter=true};browsePlayed=true;queueAutoCenterArmed=true;queueLastUserBrowse=Date.now()-9000;',context);
 return context;
}

test('retorno após 5 segundos funciona mesmo com uma linha selecionada',()=>{
 const ctx=scrollLab();
 vm.runInContext('selectedQueueID="item-da-fila";',ctx);
 vm.runInContext('followProgramPosition({mode:"playing",active:{track:{}}});',ctx);
 assert.equal(vm.runInContext('didCenter',ctx),true);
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

test('mouse sobre a grade não bloqueia o retorno configurado após inatividade',()=>{
 const ctx=scrollLab('5',true);
 vm.runInContext('selectedQueueID="";',ctx);
 vm.runInContext('followProgramPosition({mode:"playing",active:{track:{}}});',ctx);
 assert.equal(vm.runInContext('didCenter',ctx),true);
});

test('Só na troca centraliza na próxima faixa, e não a cada atualização do relógio',()=>{
 const ctx=scrollLab('0');
 vm.runInContext('browsePlayed=true;',ctx);
 assert.equal(vm.runInContext('shouldCenterOnTrackChange(false,{track:{},"entry":{} },"playing")',ctx),false);
 assert.equal(vm.runInContext('shouldCenterOnTrackChange(true,{track:{},"entry":{} },"playing")',ctx),true);
 assert.equal(vm.runInContext('shouldCenterOnTrackChange(true,{track:{},"entry":{} },"paused")',ctx),false);
 assert.match(source,/if\(shouldCenterOnTrackChange\(entryChanged,current,engine\.mode\)\)/);
 assert.match(source,/scrollToProgram\(true,true\)/);
});

test('desativado impede retorno na troca e no relógio',()=>{
 const ctx=scrollLab('-1');
 vm.runInContext('browsePlayed=true;',ctx);
 assert.equal(vm.runInContext('shouldCenterOnTrackChange(true,{},"playing")',ctx),false);
 vm.runInContext('followProgramPosition({mode:"playing",active:{track:{}}});',ctx);
 assert.equal(vm.runInContext('didCenter',ctx),false);
});

test('o calendário e o arraste suspendem centralização enquanto o operador trabalha',()=>{
 const ctx=scrollLab('3');
 vm.runInContext('queueCalendarInspecting=true;',ctx);
 vm.runInContext('followProgramPosition({mode:"playing",active:{track:{}}});',ctx);
 assert.equal(vm.runInContext('didCenter',ctx),false);
 vm.runInContext('queueCalendarInspecting=false;queueDragInProgress=true;',ctx);
 vm.runInContext('followProgramPosition({mode:"playing",active:{track:{}}});',ctx);
 assert.equal(vm.runInContext('didCenter',ctx),false);
 vm.runInContext('queueDragInProgress=false;',ctx);
 vm.runInContext('followProgramPosition({mode:"playing",active:{track:{}}});',ctx);
 assert.equal(vm.runInContext('didCenter',ctx),true);
});

test('o retorno automático só dispara uma vez até a próxima interação',()=>{
 const ctx=scrollLab('3');
 vm.runInContext('followProgramPosition({mode:"playing",active:{track:{}}});',ctx);
 assert.equal(vm.runInContext('didCenter',ctx),true);
 vm.runInContext('didCenter=false;followProgramPosition({mode:"playing",active:{track:{}}});',ctx);
 assert.equal(vm.runInContext('didCenter',ctx),false);
});

test('ao sair de DESATIVADO para 5 s a contagem é rearmada',()=>{
 const ctx=scrollLab('-1');
 vm.runInContext('browsePlayed=true;queueAutoCenterArmed=false;setQueueCenterDelay(5);',ctx);
 assert.equal(vm.runInContext('queueCenterDelay()',ctx),5);
 assert.equal(vm.runInContext('queueAutoCenterArmed',ctx),true);
 assert.equal(vm.runInContext('queueLastUserBrowse>0',ctx),true);
});
