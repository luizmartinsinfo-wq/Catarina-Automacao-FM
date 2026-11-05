const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const html=fs.readFileSync('web/index.html','utf8');
const explorer=fs.readFileSync('web/explorer.js','utf8');
const css=fs.readFileSync('web/explorer-layout-r4p20.css','utf8');
const carts=fs.readFileSync('web/carts.js','utf8');
const visual=fs.readFileSync('web/cart-visual-r4p19.js','utf8');

test('R4P20: botoes de pre-escuta na unica barra de navegacao',()=>{
 const toolbar=html.slice(html.indexOf('<div class="explorer-tools">'),html.indexOf('<div id="explorerBreadcrumbs"'));
 for(const id of ['explorerBack','explorerForward','explorerUp','explorerHome','explorerPreview','cueStop','explorerAdd'])assert.ok(toolbar.includes(`id="${id}"`));
 assert.match(css,/\.explorer-tools \.explorer-cue-controls\{/);
 assert.match(css,/flex-wrap:nowrap/);
});
test('R4P20: tamanho dos icones da raiz mantido; somente gaps e altura reduzidos',()=>{
 assert.match(explorer,/rootLayout:'icons'/);
 assert.match(css,/\.explorer-shortcut-root\.file-icons \.file-icon svg\{width:65px;height:52px;\}/);
 assert.match(css,/column-gap:10px;row-gap:0/);
 assert.match(css,/min-height:71px;height:auto/);
});
test('R4P20: escolhe e salva icone individual no dialogo existente',()=>{
 assert.match(carts,/function renderCartIconChoices\(icon\)/);
 assert.match(carts,/renderCartIconChoices\(o.icon\|\|''\)/);
 assert.match(carts,/icon=\$\('cartEditIcon'\)\.value/);
 assert.match(carts,/cartChange\(index,\{trackId:id,label,shortcut,loop,color,icon,next,outputDevice\}\)/);
 assert.match(visual,/glyphs\[opt.icon\]\?opt.icon/);
});
test('R4P20: vinhetas curtas usam decimos e atualizacao de 33ms',()=>{
 assert.match(visual,/if\(total<10\)/);
 assert.match(visual,/length>0&&length<=6\?33:90/);
 assert.match(visual,/audio.currentTime-segment.start/);
});
