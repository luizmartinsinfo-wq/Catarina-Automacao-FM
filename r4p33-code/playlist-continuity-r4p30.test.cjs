const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');

const read=file=>fs.readFileSync(path.join(__dirname,'web',file),'utf8');

test('R4P30: a consulta manual nao e interrompida por mudancas automaticas de audio',()=>{
 const source=read('programming.js');
 assert.match(source,/\(browsePlayed\|\|queueCalendarInspecting\)&&!operatorRequested\)return/);
 assert.match(source,/scrollToProgram\(true,true\)/);
});

test('R4P30: manter as linhas futuras do TXT no DOM quando so a fila ao vivo muda',()=>{
 const source=read('programming.js');
 assert.match(source,/futureDOMKey===lastFutureDOMKey/);
 assert.match(source,/document\.createDocumentFragment\(\)/);
 assert.match(source,/if\(futureNodes\)box\.append\(futureNodes\)/);
 assert.match(source,/futureEnabled&&!reuseFuture/);
});

test('R4P30: decoradores nao duplicam botoes ao reutilizar os blocos futuros',()=>{
 assert.match(read('queue-block-controls.js'),/if\(element\.querySelector\('\.operator-block-actions'\)\)continue/);
 assert.match(read('queue-lateral-v2l.js'),/controls&&!head\.querySelector\('\.queue-planned-actions'\)/);
});

test('R4P30: busca de blocos para previsao passa a ter indice linear',()=>{
 const source=read('queue-compact.js');
 assert.match(source,/const blockIndex=new Map\(/);
 assert.match(source,/const index=blockIndex\.get\(key\)/);
});
