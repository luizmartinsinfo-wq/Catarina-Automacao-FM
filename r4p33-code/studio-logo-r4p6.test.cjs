'use strict';
const {test}=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const web=fs.readFileSync(path.join(__dirname,'web/studio-logo-r4p6.js'),'utf8');
const css=fs.readFileSync(path.join(__dirname,'web/studio-logo-r4p6.css'),'utf8');
const html=fs.readFileSync(path.join(__dirname,'web/index.html'),'utf8');
const backend=fs.readFileSync(path.join(__dirname,'studio_logo.go'),'utf8');

test('Aparência contém escolher, salvar, trocar por novo arquivo e remover',()=>{
 assert.match(web,/hub\.panes\.appearance\.append\(panel\)/);
 assert.match(web,/type="file" accept="image\/png,\.png"/);
 assert.match(web,/studioLogoSave/);
 assert.match(web,/studioLogoRemove/);
 assert.match(web,/method:'DELETE'/);
});

test('logo visual não tem botões no Estúdio e respeita os VUs',()=>{
 assert.match(web,/header\.insertBefore\(logo,titles\|\|header\.firstChild\)/);
 assert.match(web,/logo\.draggable=false/);
 assert.match(css,/pointer-events:none/);
 assert.match(css,/object-fit:contain/);
 assert.doesNotMatch(web,/logo\.addEventListener\(['"]click/);
});

test('imagem fica armazenada no perfil sem alterar outros cadastros',()=>{
 assert.match(backend,/studioLogoName = "logo-estudio\.png"/);
 assert.match(backend,/filepath\.Join\(a\.store\.dir, studioLogoName\)/);
 assert.match(backend,/png\.Decode\(/);
 assert.match(html,/studio-logo-r4p6\.css/);
 assert.match(html,/studio-logo-r4p6\.js/);
});
