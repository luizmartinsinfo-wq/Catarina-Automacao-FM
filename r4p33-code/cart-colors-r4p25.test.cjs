'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const web=file=>fs.readFileSync(path.join(__dirname,'web',file),'utf8');

test('cor escolhida ocupa o fundo inteiro dos cartoes, inclusive em hover',()=>{
 const css=web('cart-colors-r4p25.css');
 assert.match(css,/\.cart-visual\.cart-colored\s*\{/);
 assert.match(css,/background:\s*linear-gradient\(/);
 assert.match(css,/var\(--cart-tone\) 72%/);
 assert.match(css,/\.cart-visual\.cart-colored:hover/);
 assert.doesNotMatch(css,/\bopacity:\s*0?\.[0-5]\s*;\s*\}/);
});

test('cores personalizadas permanecem por botao e a folha de cores prevalece ao final',()=>{
 const cart=web('carts.js');
 const index=web('index.html');
 assert.match(cart,/\$\{color\?'cart-colored':''\}/);
 assert.match(cart,/--cart-tone:/);
 assert.ok(index.indexOf('cart-status-r4p24.css')<index.indexOf('cart-colors-r4p25.css'));
 assert.match(web('cart-colors-r4p25.css'),/\.cart-visual\.cart-colored\s*\{/);
});

test('a cor de fundo nao afeta cartoes sem cor ou os indicadores de reproducao',()=>{
 const css=web('cart-colors-r4p25.css');
 assert.doesNotMatch(css,/(?:\.cart-empty|\.cart\.empty)\s*\{/);
 assert.doesNotMatch(css,/\.cart-v-status\s*\{/);
 assert.doesNotMatch(css,/\.cart-loop-led\s*\{/);
 assert.match(web('cart-status-r4p24.css'),/\.cart-playing \.cart-loop-led/);
});
