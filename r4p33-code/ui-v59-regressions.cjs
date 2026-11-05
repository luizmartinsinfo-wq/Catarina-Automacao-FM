'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');

async function testQuickPauseIcon(){
 const source=fs.readFileSync('web/app.js','utf8');
 const start=source.indexOf('async function busy(');
 const end=source.indexOf('\nasync function claimLease(',start);
 assert.ok(start>=0&&end>start,'rotina busy encontrada');
 const context=vm.createContext({toast(message){throw new Error(message)}});
 vm.runInContext(source.slice(start,end),context);
 const button={
  innerHTML:'<svg class="v56-icon">mãozinha</svg><span class="v56-command-name">PAUSA</span>',
  disabled:false,attributes:new Map(),
  classList:{contains:name=>name==='v56-command',add(){},remove(){}},
  setAttribute(name,value){this.attributes.set(name,value)},
  removeAttribute(name){this.attributes.delete(name)},
 };
 const original=button.innerHTML;
 await context.busy(button,async()=>{
  assert.equal(button.disabled,true);
  assert.equal(button.innerHTML,original,'ícone visível durante a inserção');
  assert.equal(button.attributes.get('aria-busy'),'true');
 });
 assert.equal(button.disabled,false);
 assert.equal(button.innerHTML,original,'mãozinha e texto preservados após inserir PAUSA');
 assert.equal(button.attributes.has('aria-busy'),false);
}

function testStaleSearch(){
 const source=fs.readFileSync('web/explorer.js','utf8');
 const end=source.indexOf('\nfunction folderName(');
 assert.ok(end>0,'inicialização do explorador encontrada');
 const field={value:'CARLOS SOUZA',autocomplete:'on',listeners:{},addEventListener(event,fn){this.listeners[event]=fn}};
 const events={},intervals=new Map();let canceled=0,rendered=0,nextInterval=0;
 const context=vm.createContext({
  document:{getElementById:id=>id==='explorerSearch'?field:null},
  window:{addEventListener:(event,fn)=>events[event]=fn},
  cancelExplorerSearch:()=>canceled++,renderExplorer:()=>rendered++,
  setInterval:fn=>{const id=++nextInterval;intervals.set(id,fn);return id},
  clearInterval:id=>intervals.delete(id),setTimeout:()=>1,
 });
 vm.runInContext(source.slice(0,end),context);
 assert.equal(field.value,'','limpa busca persistida na abertura');
 assert.equal(field.autocomplete,'off');
 vm.runInContext('explorer.loaded=true',context);
 field.value='CARLOS SOUZA';events.pageshow();
 assert.equal(field.value,'','limpa busca restaurada pelo Edge após carregar a janela');
 assert.equal(canceled,1);assert.equal(rendered,1);
 field.value='CARLOS SOUZA';intervals.get(nextInterval)();
 assert.equal(field.value,'','limpa preenchimento tardio, mesmo depois do pageshow');
 field.listeners.keydown();field.value='NOVA PESQUISA';
 assert.equal(intervals.size,0,'desliga a limpeza assim que o operador começa a digitar');
 assert.equal(field.value,'NOVA PESQUISA','não apaga a pesquisa intencional');
 const html=fs.readFileSync('web/index.html','utf8');
 assert.match(html,/id="explorerSearch"[^>]*autocomplete="off"/,'evita autofill ainda na marcação HTML');
}

(async()=>{
 await testQuickPauseIcon();testStaleSearch();
 console.log('OK: ícone de PAUSA preservado e pesquisa limpa na abertura.');
})().catch(error=>{console.error(error);process.exitCode=1});
