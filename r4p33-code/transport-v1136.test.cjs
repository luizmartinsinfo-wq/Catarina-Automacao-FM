'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const test=require('node:test');

const web=path.join(__dirname,'web');
const transport=fs.readFileSync(path.join(web,'transport-v56.js'),'utf8');
const style=fs.readFileSync(path.join(web,'transport-v56.css'),'utf8');
const app=fs.readFileSync(path.join(web,'app.js'),'utf8');
const native=fs.readFileSync(path.join(web,'native-program-official.js'),'utf8');

test('os cinco comandos mantem PLAY/PAUSAR e pausa arrastavel separados',()=>{
 const positions=['[\'play\'','[\'next\'','[\'queueQuickPause\'','[\'backToCurrent\'','[\'stop\''].map(token=>transport.indexOf(token));
 assert(positions.every(position=>position>=0),'Todos os comandos devem existir');
 assert(positions.every((position,index)=>index===0||position>positions[index-1]),'Ordem dos cinco comandos');
 assert.doesNotMatch(transport,/pausePlayback/);
 assert.match(transport,/pauseDrag/);
 assert.match(transport,/label=playing\?'PAUSAR FILA'/);
});

test('PLAY funciona como toggle: pausar ao tocar e retomar depois',()=>{
 assert.match(app,/case 'play':await engine\.playPause\(\)/);
 assert.doesNotMatch(app,/case 'pausePlayback'/);
 assert.match(app,/this\.active\.audio\.pause\(\);this\.mode='paused'/);
 assert.match(transport,/picture=playing\?'pause':'play'/);
 assert.match(native,/action:'pause',session:runtime\.session/);
 assert.match(native,/action:'resume',session:runtime\.session/);
});

test('altura e espacamento compactos, cinco colunas e nome da pausa ocultavel',()=>{
 assert.match(style,/grid-template-columns:repeat\(5,minmax\(0,1fr\)\);gap:4px/);
 assert.match(style,/min-height:46px;aspect-ratio:auto/);
 assert.doesNotMatch(style,/v56-icons-only[^\n]*#queueQuickPause \.v56-command-name\{display:block/);
 assert.doesNotMatch(style,/#queueQuickPause \.v56-command-name\{display:block!important/);
 assert.match(style,/\.v56-icons-only \.queue-panel \.v56-command-name\{display:none!important\}/);
});

test('PARAR TUDO so executa apos confirmar, exceto panico deliberado',()=>{
 const start=app.indexOf("case 'stop':");
 const end=app.indexOf("case 'clearQueue':",start);
 const handler=app.slice(start,end);
 assert.match(handler,/if\(!await appConfirm\('Deseja realmente PARAR TODAS AS REPRODUÇÕES\?/);
 assert(handler.indexOf('await appConfirm(')<handler.indexOf('engine.stopAll()'));
});
