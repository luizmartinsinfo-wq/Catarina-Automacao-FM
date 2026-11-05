'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const vm=require('node:vm');
const web=path.join(__dirname,'web');

function setup(){
 const elements={};
 function element(id){
  return elements[id]||(elements[id]={id,open:false,textContent:'',value:'',hidden:false,events:{},classList:{toggle(){}},setAttribute(){},addEventListener(type,handler){this.events[type]=handler},focus(){},select(){},querySelector(selector){return element(selector)},showModal(){this.open=true},close(){this.open=false}});
 }
 const dialog=element('operator-dialog');
 dialog.querySelector=selector=>element(selector);
 const window={};
 const document={createElement:()=>dialog,body:{append(){}},querySelector:()=>null};
 vm.runInNewContext(fs.readFileSync(path.join(web,'studio-dialogs-r4p29.js'),'utf8'),{document,window,queueMicrotask,Promise});
 return {dialog,window,element};
}

test('confirmação visual mantém event loop livre e não usa diálogo nativo',async()=>{
 const {dialog,window,element}=setup();
 const decision=window.appConfirm('Deseja encerrar?',{title:'Encerrar Catarina',danger:true,confirmLabel:'Encerrar'});
 assert.equal(dialog.open,true);
 assert.equal(element('#catarinaOperatorTitle').textContent,'Encerrar Catarina');
 assert.equal(element('#catarinaOperatorAccept').textContent,'Encerrar');
 let timerExecuted=false;
 await new Promise(resolve=>setImmediate(()=>{timerExecuted=true;resolve()}));
 assert.equal(timerExecuted,true,'Um popup aberto não suspende o relógio do navegador');
 element('#catarinaOperatorCancel').events.click();
 assert.equal(await decision,false);
 assert.equal(dialog.open,false);
});

test('confirmar e editar texto funcionam sem confirm() nem prompt()',async()=>{
 const {dialog,window,element}=setup();
 const first=window.appConfirm('Parar tudo?');
 const second=window.appPrompt('Nome da aba','BOTÕES 1',{maxLength:24});
 assert.equal(dialog.open,true);
 element('#catarinaOperatorAccept').events.click();
 assert.equal(await first,true);
 await Promise.resolve();
 assert.equal(element('#catarinaOperatorInput').value,'BOTÕES 1');
 element('#catarinaOperatorInput').value='VINHETAS';
 element('#catarinaOperatorAccept').events.click();
 assert.equal(await second,'VINHETAS');
});

test('todos os avisos do estúdio passam pelo componente personalizado',()=>{
 const scripts=fs.readdirSync(web).filter(name=>name.endsWith('.js'));
 for(const script of scripts){
  const source=fs.readFileSync(path.join(web,script),'utf8');
  assert.doesNotMatch(source,/\b(?:window\.)?(?:confirm|prompt|alert)\s*\(\s*['"`]/,script+' usa janela nativa');
 }
 const html=fs.readFileSync(path.join(web,'index.html'),'utf8');
 assert.match(html,/studio-dialogs-r4p29\.js/);
 assert.match(html,/studio-dialogs-r4p29\.css/);
 assert.match(fs.readFileSync(path.join(web,'future-grade-operator-r4p5.js'),'utf8'),/await save\(block,updated,choices\)/);
});
