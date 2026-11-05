const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const vm=require('node:vm');

const source=fs.readFileSync(path.join(__dirname,'web/playlist-scroll-lock-r4p31.js'),'utf8');

function futureScrollLab(){
 let blockOffset=5035;
 const block={dataset:{planKey:'GRADE|2026-11-05T21:00:00Z'},getBoundingClientRect:()=>({top:100+blockOffset-list.scrollTop})};
 const hit={closest:()=>block};
 const list={scrollTop:5000,scrollHeight:24000,clientHeight:400,isConnected:true,
  addEventListener(){},contains:node=>node===hit,
  querySelectorAll:()=>[block],
  getBoundingClientRect:()=>({top:100,bottom:500,left:20,width:320,height:400})};
 const pending=[];
 const context=vm.createContext({
  window:{renderProgramQueue(){list.scrollTop=0;blockOffset=5000},scrollToProgram(){}},
  document:{getElementById:id=>id==='queue'?list:null,elementFromPoint:()=>hit},
  requestAnimationFrame:cb=>{pending.push(cb);return 1},
  cancelAnimationFrame(){},Date,
  browsePlayed:true,queueCalendarInspecting:false,queueCenterDelay:()=>0,
  programmaticScrollUntil:0,queueScrollFrame:0,queueLastUserBrowse:0,
 });
 vm.runInContext(source,context,{filename:'playlist-scroll-lock-r4p31.js'});
 return {context,list,pending};
}

test('R4P31: restaura o mesmo bloco das 21h apos reconstruir a lista de 24h',()=>{
 const {context,list,pending}=futureScrollLab();
 context.window.renderProgramQueue();
 assert.equal(list.scrollTop,4965);
 assert.equal(pending.length,1);
 pending[0]();
 assert.equal(list.scrollTop,4965);
});

test('R4P31: centralizar continua sob controle explicito do operador',()=>{
 const {context}=futureScrollLab();
 assert.equal(context.window.catarinaFinalQueueScrollController,true);
 assert.equal(context.window.catarinaPlaylistScrollR4P31.activelyBrowsing(),true);
 context.window.scrollToProgram(true,true);
 assert.equal(context.window.catarinaPlaylistScrollR4P31.activelyBrowsing(),true);
 // browsePlayed e limpo pelo scrollToProgram verdadeiro no aplicativo.
 context.browsePlayed=false;
 assert.equal(context.window.catarinaPlaylistScrollR4P31.activelyBrowsing(),false);
});

test('R4P31: nao fazer restauracao intermediaria antes da montagem lateral',()=>{
 const compact=fs.readFileSync(path.join(__dirname,'web/queue-compact.js'),'utf8');
 assert.match(compact,/!window\.catarinaFinalQueueScrollController/);
 assert.match(compact,/lastFutureEstimateRefresh/);
 assert.match(compact,/nowForEstimate-lastFutureEstimateRefresh<60000/);
 const page=fs.readFileSync(path.join(__dirname,'web/index.html'),'utf8');
 assert.ok(page.indexOf('/playlist-scroll-lock-r4p31.js')>page.indexOf('/grade-playlist-r4p26.js'));
});
