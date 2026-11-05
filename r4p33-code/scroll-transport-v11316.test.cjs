const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const vm=require('node:vm');

const read=file=>fs.readFileSync(path.join(__dirname,'web',file),'utf8');

test('a janela TXT só solicita novo desenho quando blocos/sources mudam',()=>{
 const source=read('automation.js');
 const begin=source.indexOf('function planWindowPaintSignature(');
 const end=source.indexOf('\nlet txtNextCheckAt',begin);
 assert.ok(begin>=0&&end>begin);
 const signature=vm.runInNewContext(source.slice(begin,end)+'\nplanWindowPaintSignature;');
 const original={hours:24,from:'2026-10-31T08:30:00-03:00',until:'2026-11-01T08:30:00-03:00',blocks:[{at:'2026-10-31T09:00:00-03:00',trackIds:['001']}],warnings:[],sources:[{source:'GRADE',total:1}]};
 const polled={...original,from:'2026-10-31T08:31:00-03:00',until:'2026-11-01T08:31:00-03:00'};
 assert.equal(signature(original),signature(polled));
 assert.notEqual(signature(original),signature({...polled,blocks:[{...polled.blocks[0],trackIds:['002']}] }));
 assert.match(source,/if\(state&&windowChanged\)renderQueue\(\)/);
});

test('DESATIVADO bloqueia centralização automática mesmo forçada por mudança de faixa',()=>{
 const source=read('programming.js');
 const pos=source.indexOf('function scrollToProgram(');
 const until=source.indexOf('\nfunction followApproachingChange',pos);
 assert.ok(pos>=0&&until>pos);
 const box={
  scrollTop:200,clientHeight:350,lastElementChild:null,
  getBoundingClientRect:()=>({top:100,bottom:450}),
  querySelector:()=>null,
  style:{setProperty(){}},
 };
 const anchor={getBoundingClientRect:()=>({top:240,bottom:300,height:60})};
 const ctx=vm.createContext({
  queueCenterDelay:()=>-1,queueCalendarInspecting:false,browsePlayed:true,
  queueScrollFrame:0,queueTrailingSpace:26,queueAutoCenterArmed:true,
  cancelAnimationFrame(){},
  $:id=>id==='queue'?box:id==='programAnchor'?anchor:null,
  Date,
 });
 vm.runInContext(source.slice(pos,until),ctx);
 vm.runInContext('scrollToProgram(true)',ctx);
 assert.equal(box.scrollTop,200);
 vm.runInContext('scrollToProgram(true,true)',ctx);
 assert.equal(box.scrollTop,334);
});

test('atalho T e botão CENTRALIZAR permanecem ações manuais explícitas',()=>{
 assert.match(read('programming.js'),/backToCurrent'\)\)scrollToProgram\(true,true\)/);
 assert.match(read('keyboard-shortcuts.js'),/case 'center':scrollToProgram\(true,true\)/);
 assert.match(read('queue-calendar.js'),/returnButton\.addEventListener\('click',\(\)=>scrollToProgram\(true,true\)\)/);
});

test('cinco comandos mantêm destaque equivalente com PAUSA sem brilho permanente',()=>{
 const css=read('transport-contrast-v11316.css');
 const html=read('index.html');
 assert.match(html,/transport-contrast-v11316\.css/);
 for(const cls of ['play','next','center','stop'])assert.match(css,new RegExp('button\\.v56-command-'+cls));
 assert.match(css,/button#queueQuickPause/);
 assert.match(css,/box-shadow:inset 0 1px #ffffff2b,0 3px 9px #0006!important/);
 assert.match(css,/html\.catarina-theme-active/);
});

test('altura do TOCANDO AGORA fica estavel antes de anexar a barra de progresso',()=>{
 const css=read('queue-progress-v58.css');
 assert.match(css,/\.queue-list \.current-program-item\s*\{position:relative;padding-bottom:25px!important\}/);
 assert.doesNotMatch(css,/\.queue-list \.current-program-item:has\(\.catarina-current-progress\)\s*\{/);
});
