const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');

const html=fs.readFileSync('web/index.html','utf8');
const visual=fs.readFileSync('web/cart-visual-r4p19.js','utf8');
const css=fs.readFileSync('web/cart-visual-r4p19.css','utf8');

test('R4P19: visual dos botoes carrega depois do motor e das regras de LOOP',()=>{
  assert.ok(html.indexOf('/carts.js')<html.indexOf('/cart-visual-r4p19.js'));
  assert.ok(html.indexOf('/cart-clear-v2m.js')<html.indexOf('/cart-visual-r4p19.js'));
  assert.match(visual,/const originalRender=renderCarts/);
  assert.match(visual,/renderCarts=function\(\)\{originalRender\(\);decorate\(\)\}/);
});

test('R4P19: progresso vem da posicao real do audio, respeitando o trecho',()=>{
  assert.match(visual,/audio\.currentTime-segment\.start/);
  assert.match(visual,/segment\.end-segment\.start/);
  assert.match(visual,/requestAnimationFrame\(frame\)/);
  assert.match(visual,/if\(!engine\?\.overlayTrack&&!window\.catarinaCartPoly\?\.anyPlaying\(\)\)return/);
});

test('R4P19: onda estilizada, duracao e LOOP identificados por botao',()=>{
  assert.match(visual,/cart-v-wave-fill/);
  assert.match(visual,/cart-v-time/);
  assert.match(visual,/↻ LOOP/);
  assert.match(css,/\.cart-v-progress/);
  assert.match(css,/\.cart-playing/);
  assert.match(css,/data-columns="3"/);
});
