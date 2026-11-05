'use strict';
const test=require('node:test'),assert=require('node:assert/strict');
const fs=require('node:fs'),path=require('node:path'),vm=require('node:vm');

const web=name=>fs.readFileSync(path.join(__dirname,'web',name),'utf8');
const programming=web('programming.js');
const grade=web('grade-playlist-r4p26.js');
const scrollLock=web('playlist-scroll-lock-r4p31.js');
const from=grade.indexOf("for(const type of ['wheel','touchstart'])list.addEventListener");
const until=grade.indexOf(" nowButton.addEventListener('click',restoreNow);",from);
assert.ok(from>=0&&until>from,'o listener real de rolagem da grade deve existir');
const realWheelHandler=grade.slice(from,until);

function lab(delay){
 const queueListeners={};
 const current={
  getBoundingClientRect:()=>({top:195,bottom:255,height:60}),
  closest(){return this},
 };
 const box={
  scrollTop:480,clientHeight:400,scrollHeight:5000,isConnected:true,lastElementChild:null,
  style:{setProperty(){}},
  getBoundingClientRect:()=>({top:100,bottom:500,left:10,width:350,height:400}),
  querySelector:selector=>selector.includes('current-program-item')?current:null,
  querySelectorAll:()=>[],
  contains:()=>false,
  addEventListener(type,fn){(queueListeners[type]??=[]).push(fn)},
 };
 const document={
  getElementById:id=>id==='queue'?box:null,
  addEventListener(){},
  querySelector:()=>null,
  elementFromPoint:()=>current,
  activeElement:null,
 };
 const context=vm.createContext({
  document,$:id=>id==='queue'?box:id==='programAnchor'?current:null,
  localStorage:{getItem:()=>delay,setItem(){}},
  currentView:'studio',list:box,
  cancelAnimationFrame(){},requestAnimationFrame:()=>1,
  Date,
 });
 context.window=context;
 vm.runInContext('let selectedQueueID="";',context);
 vm.runInContext(programming,context,{filename:'programming.js'});
 vm.runInContext(scrollLock,context,{filename:'playlist-scroll-lock-r4p31.js'});
 vm.runInContext(realWheelHandler,context,{filename:'grade-playlist-r4p26-wheel.js'});
 return {
  context,box,
  wheel(){for(const fn of queueListeners.wheel||[])fn({target:box})},
  eval(code){return vm.runInContext(code,context)},
 };
}

test('R4P33: rolagem comum não ativa consulta permanente do calendário',()=>{
 const x=lab('5');
 x.wheel();
 assert.equal(x.eval('browsePlayed'),true);
 assert.equal(x.eval('queueAutoCenterArmed'),true);
 assert.equal(x.eval('queueCalendarInspecting'),false);
});

test('R4P33: com 5 s, voltar ao TOCANDO AGORA após a rolagem real',()=>{
 const x=lab('5');
 x.wheel();
 x.eval('queueLastUserBrowse=Date.now()-7000');
 const original=x.box.scrollTop;
 x.eval('followProgramPosition({mode:"playing",active:{track:{}}})');
 assert.ok(x.box.scrollTop!==original,'a centralização deve efetivamente mover a rolagem');
 assert.equal(x.eval('browsePlayed'),false);
 assert.equal(x.eval('window.catarinaPlaylistScrollR4P31.activelyBrowsing()'),false);
});

test('R4P33: Só na troca volta após mudança de áudio, sem puxar a cada segundo',()=>{
 const x=lab('0');
 x.wheel();
 assert.equal(x.eval('queueCalendarInspecting'),false);
 assert.equal(x.eval('shouldCenterOnTrackChange(false,{},"playing")'),false);
 assert.equal(x.eval('shouldCenterOnTrackChange(true,{},"playing")'),true);
 assert.match(programming,/if\(shouldCenterOnTrackChange\(entryChanged,current,engine\.mode\)\)/);
});

test('R4P33: DESATIVADO protege a rolagem; T continua manual',()=>{
 const x=lab('-1');
 x.wheel();
 assert.equal(x.eval('queueAutoCenterArmed'),false);
 assert.equal(x.eval('shouldCenterOnTrackChange(true,{},"playing")'),false);
 const original=x.box.scrollTop;
 x.eval('queueLastUserBrowse=Date.now()-9000;followProgramPosition({mode:"playing",active:{track:{}}})');
 assert.equal(x.box.scrollTop,original);
 x.eval('scrollToProgram(true,true)');
 assert.notEqual(x.box.scrollTop,original);
});

test('busca explícita pelo horário continua protegida até comando de retorno',()=>{
 const seek=grade.slice(grade.indexOf('function jumpToHour(iso)'),grade.indexOf('function decorateTimes()'));
 assert.match(seek,/queueCalendarInspecting=true/);
});

test('base R4P33: pré-escuta original não foi movida nem substituída pela R4P34',()=>{
 const html=web('index.html');
 assert.match(html,/<div class="queue-cue-bar">/);
 assert.doesNotMatch(html,/queue-cue-player-r4p34/);
});
