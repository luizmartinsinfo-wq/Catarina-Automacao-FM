'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const root=__dirname;
const editor=fs.readFileSync(path.join(root,'web','prompt-quick-editor-r4p41.js'),'utf8');
const css=fs.readFileSync(path.join(root,'web','prompt-quick-editor-r4p41.css'),'utf8');
const smart=fs.readFileSync(path.join(root,'web','smart-dj.js'),'utf8');
const index=fs.readFileSync(path.join(root,'web','index.html'),'utf8');
test('editor de prompt é modal independente sem navegação para Ajustes',()=>{
 assert.match(editor,/dialog\.showModal\(\)/);
 assert.match(editor,/body\.append\(form\)/);
 assert.match(editor,/marker\.after\(form\)/);
 assert.doesNotMatch(editor.replace(/^\s*\/\/.*$/gm,''),/showView\(/);
 assert.match(editor,/event\.stopImmediatePropagation\(\)/);
});
test('botão novo, editar e TTS permanecem no Estúdio',()=>{
 assert.match(editor,/createStudioPrompt/);
 assert.match(editor,/promptEdit/);
 assert.match(editor,/promptTtsEdit/);
 assert.match(editor,/openSpeechCommand\(id\)/);
});
test('salvar só fecha após sucesso e mantém cancelamento seguro',()=>{
 assert.match(editor,/catarina:smart-saved/);
 assert.match(smart,/dispatchEvent\(new CustomEvent\('catarina:smart-saved'/);
 assert.match(editor,/signature\(\)!==openingSnapshot/);
});
test('tamanho centrado e arquivos carregados',()=>{
 assert.match(css,/#studioMenuDialog/);
 assert.match(css,/translate\(-50%,-50%\)/);
 assert.match(index,/prompt-quick-editor-r4p41\.js/);
 assert.match(index,/prompt-quick-editor-r4p41\.css/);
});
