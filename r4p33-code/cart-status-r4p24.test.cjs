'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const web=file=>fs.readFileSync(path.join(__dirname,'web',file),'utf8');

test('TOCANDO, LOOP, GRADE e ações seguintes ocupam um único selo sem sobreposição',()=>{
 const js=web('cart-visual-r4p19.js');
 const css=web('cart-status-r4p24.css');
 assert.match(js,/const follow=opt\.loop\?'↻ LOOP':opt\.next\?\(CART_FOLLOW_LABELS\[opt\.next\]/);
 assert.match(js,/const stateLabel=playing\?'▶ TOCANDO'\+\(follow\?' · '\+follow:''\):''/);
 assert.match(css,/\.cart-playing \.cart-loop-led,/);
 assert.match(css,/\.cart-playing \.cart-next-indicator/);
 assert.match(css,/\.cart-next-on/);
 assert.match(web('index.html'),/cart-status-r4p24\.css/);
});

test('CUE progressiva não aquece MP3 inteiro enquanto operador passa o mouse',()=>{
 assert.match(web('native-audio-lab.js'),/if\(\/\\\.mp3\$\/i\.test\(item\.path\)\)return/);
});

test('Pré-escuta em arquivos já cadastrados evita novo cadastro e recarga da rádio',()=>{
 const js=web('explorer.js');
 assert.match(js,/if\(registered\)\{await engine\.playPreview\(registered\.id\);return\}/);
});
