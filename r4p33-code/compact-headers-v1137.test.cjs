'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const test=require('node:test');

const web=path.join(__dirname,'web');
const css=fs.readFileSync(path.join(web,'studio-compact-headers-v1137.css'),'utf8');
const html=fs.readFileSync(path.join(web,'index.html'),'utf8');

test('a folha compacta carrega depois dos estilos antigos',()=>{
 const compact=html.lastIndexOf('/studio-compact-headers-v1137.css');
 const previous=html.lastIndexOf('/grade-rules.css');
 assert.equal(compact>previous,true);
 assert.equal(html.lastIndexOf('/theme-v1137.css')>compact,true);
});

test('os tres modulos das fotos tem cabecalho compacto sem remover alcas',()=>{
 for(const target of ['.cart-panel .module-title','.mixer-panel .module-title','.explorer-panel-head']){
  assert(css.includes(target),`Regra para ${target}`);
 }
 assert.match(css,/min-height:38px/);
 assert.match(css,/min-height:25px/);
 assert.match(css,/\.module-grip/);
 assert.doesNotMatch(css,/\.module-grip\s*\{[^}]*display:\s*none/);
});

test('as opcoes de botoes e faders sao preservadas',()=>{
 for(const id of ['configureCarts','studioCommandsTab','studioPromptsTab','studioReadingsTab','studioButtonsTab']){
  assert(html.includes(`id="${id}"`),`${id} existe`);
 }
 assert.match(fs.readFileSync(path.join(web,'live-mixer.js'),'utf8'),/id="mixerOrientation"/);
 assert.match(css,/\.studio-tool-tabs button/);
 assert.match(css,/#mixerOrientation/);
});

test('configuracoes compactas mantem titulo acessivel e controle original',()=>{
 assert.match(html,/id="configureCarts"[^>]*title="Configurar botões"[^>]*aria-label="Configurar botões"[^>]*>⚙<\/button>/);
 assert.match(html,/id="configureClockCommand"[^>]*title="Configurar hora certa HC"[^>]*aria-label="Configurar hora certa HC"[^>]*>⚙<\/button>/);
 assert.match(css,/#configureCarts\s*\{/);
 assert.match(css,/#configureClockCommand\s*\{/);
});

test('estado de reproducao aparece sobre o grafico sem uma faixa de cabecalho',()=>{
 assert.match(html,/id="playStatus"[^>]*role="status"[^>]*aria-live="polite"/);
 assert.match(css,/\.playout-panel>\.panel-head\.module-title\s*\{[^}]*height:0/s);
 assert.match(css,/\.playout-panel #playStatus\s*\{[^}]*position:absolute/s);
 assert.match(css,/\.playout-panel>\.panel-head\.module-title \.module-grip\s*\{/);
});
