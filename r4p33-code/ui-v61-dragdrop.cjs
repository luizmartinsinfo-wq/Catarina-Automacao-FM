'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');

const listeners={};
const makeNode=(name,top=0,height=0)=>({
 name,dataset:{entry:name},classes:new Set(),
 classList:{add() {},remove() {}},
 getBoundingClientRect(){return {left:30,right:480,top,height,bottom:top+height}},
 scrollIntoView(){this.scrolled=true}
});
const rows=[makeNode('a',200,60),makeNode('b',300,60),makeNode('c',400,60)];
for(const row of rows)row.classList={add(c){row.classes.add(c)},remove(...cs){cs.forEach(c=>row.classes.delete(c))}};
const queue=makeNode('queue');queue.classList={add(c){queue.classes.add(c)},remove(...cs){cs.forEach(c=>queue.classes.delete(c))}};
queue.getBoundingClientRect=()=>({left:30,right:480,top:100,bottom:600});
const start={getBoundingClientRect:()=>({top:155})};
const planned={getBoundingClientRect:()=>({top:545})};
queue.querySelector=selector=>selector==='#programAnchor'?start:selector==='.planned-heading'?planned:null;
queue.querySelectorAll=selector=>selector==='.queue-item[data-entry]'?rows:[];
const cart=makeNode('cart');
const doc={
 addEventListener(type,fn){listeners[type]=fn},
 querySelectorAll(){return [queue,cart,...rows]}
};
const posted=[],messages=[],selected=[];
const state={queue:rows.map(row=>({id:row.name}))};
const ctx={document:doc,window:{lastAudioDropAt:0},state,$:id=>id==='queue'?queue:null,Date,
 track:()=>({id:'song'}),programReference:()=>false,folderDragInfo:()=>({path:'x'}),
 browsePlayed:false,selectQueueEntry(id){selected.push(id)},
 change:async(endpoint,payload)=>{posted.push({endpoint,payload});return {entries:[]}},
 api:async()=>({trackIds:['song']}),toast:(message,error)=>messages.push({message,error})};
vm.createContext(ctx);
vm.runInContext(fs.readFileSync('web/dragdrop.js','utf8'),ctx);
const data={types:['application/x-catarina-track'],getData(type){return type==='application/x-catarina-track'?JSON.stringify({trackId:'song'}):''},dropEffect:''};
const onTarget={closest(selector){if(selector==='.queue-panel')return queue;if(selector==='.cart[data-cart]')return null;return null}};
const header={closest(selector){return selector==='.queue-panel'?queue:null}};
const event=(target,y,x=160)=>({target,clientX:x,clientY:y,dataTransfer:{...data},prevented:false,preventDefault(){this.prevented=true},stopPropagation(){this.stopped=true}});
const assertPosition=(y,want,side)=>{
 const e=event(onTarget,y);listeners.dragover(e);
 assert.equal(e.prevented,true);
 assert.equal(queue.classes.has('audio-drop-target'),false,'o painel inteiro não deve receber destaque');
 if(want){assert.equal(rows.find(row=>row.name===want)?.classes.has(side),true,'marcador deve acompanhar a posição geométrica')}
 return e;
};
(async()=>{
 // Cursor sobre a cabeça do bloco, NÃO sobre a linha do áudio B.
 assertPosition(282,'b','drop-before');
 const dropHeader=event(header,282);await listeners.drop(dropHeader);
 assert.equal(posted.length,1);
 assert.equal(posted[0].payload.beforeId,'b','cabeçalho deve inserir antes de B, não no fim');

 // Soltura entre A e B respeita a mesma linha mesmo mudando o alvo DOM.
 assertPosition(245,'b','drop-before');
 const dropGap=event(onTarget,245);await listeners.drop(dropGap);
 assert.equal(posted[1].payload.beforeId,'b');

 // A metade inferior do último áudio representa fim da fila de execução.
 assertPosition(450,'c','drop-after');
 const dropEnd=event(onTarget,450);await listeners.drop(dropEnd);
 assert.equal(posted[2].payload.beforeId,'');

 // O painel inteiro, os controles e os horários futuros NÃO são pontos válidos.
 const outside=event(header,70);listeners.dragover(outside);
 assert.equal(outside.dataTransfer.dropEffect,'none');
 await listeners.drop(event(header,70));
 assert.equal(posted.length,3,'soltar no cabeçalho do painel não pode adicionar no fim');
 const future=event(onTarget,555);listeners.dragover(future);
 assert.equal(future.dataTransfer.dropEffect,'none');
 await listeners.drop(event(onTarget,555));
 assert.equal(posted.length,3,'soltar num bloco futuro não pode adicionar na fila por engano');
 assert(messages.some(m=>m.error),'soltura inválida deve avisar o operador');

 // Alvo acima do primeiro item da fila: inserir antes do primeiro.
 assertPosition(175,'a','drop-before');
 await listeners.drop(event(onTarget,175));
 assert.equal(posted[3].payload.beforeId,'a');

 // Clique abaixo do primeiro bloco histórico NÃO deve enviar para a fila.
 const played=event(onTarget,125);listeners.dragover(played);
 assert.equal(played.dataTransfer.dropEffect,'none');

 // A inclusão precisa deixar o único item novo em destaque e à vista.
 const addedRow=makeNode('novo',470,42);
 ctx.change=async(endpoint,payload)=>{posted.push({endpoint,payload});state.queue.push({id:'novo'});rows.push(addedRow);return {entries:[{id:'novo'}]}};
 await listeners.drop(event(onTarget,285));
 assert.equal(selected.at(-1),'novo');
 assert.equal(addedRow.scrolled,true,'o áudio inserido deve ficar visível após o arraste');

 const css=fs.readFileSync('web/dragdrop-v61.css','utf8');
 assert.match(css,/\.queue-item\.drop-before::before/);
 assert.match(fs.readFileSync('web/index.html','utf8'),/\/dragdrop-v61\.css/);
 console.log('PASS v0.61: alvo geométrico coincide com linha; sem seleção geral ou inserção fora da lista.');
})().catch(err=>{console.error(err);process.exitCode=1});
