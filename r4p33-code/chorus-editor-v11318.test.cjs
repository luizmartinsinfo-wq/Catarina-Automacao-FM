'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const source=file=>fs.readFileSync('web/'+file,'utf8');

test('clique direito passa o ID ao editor, reconstruindo a lista antes de selecionar',()=>{
 const menu=source('audio-context-menu.js'),editor=source('broadcast-tools.js');
 assert.match(menu,/catarinaOpenChorusForTrack\(id\)/);
 assert.match(editor,/function openChorus\(requestedId=null\)/);
 assert.match(editor,/const selected=requestedId===null\?previous:requestedId/);
 assert.match(editor,/\.value=songs\.some\(t=>t\.id===selected\)/);
 assert.match(editor,/openChorus\(id\)/);
 assert.match(editor,/\$\('chorusTrack'\)\.disabled=requestedId!==null/);
});

test('edição individual fica separada da edição geral nos Ajustes',()=>{
 const ui=source('studio-v52-chorus-editor.js');
 assert.match(ui,/data-v52-tab="refrain"/);
 assert.match(ui,/data-v52-tab="trim"/);
 assert.match(ui,/data-v52-tab="transition"/);
 assert.match(ui,/panel\.append\(batch\);settingsCard\.after\(panel\)/);
 assert.match(ui,/Somente este áudio será alterado/);
 assert.match(source('index.html'),/studio-v52-chorus-editor\.js/);
});
