'use strict';
const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');

const root = __dirname;
const index = fs.readFileSync(path.join(root, 'web/index.html'), 'utf8');
const css = fs.readFileSync(path.join(root, 'web/studio-density-v1138.css'), 'utf8');

test('compactacao carrega depois dos temas e cabecalhos', () => {
  const compact = index.indexOf('/studio-density-v1138.css');
  assert.ok(compact > index.indexOf('/studio-compact-headers-v1137.css'));
  assert.ok(compact > index.indexOf('/theme-v1137.css'));
});

test('grade compacta item comum, proximo, atual, passado e divisores', () => {
  for (const selector of ['.queue-item', '.queue-item.next-highlight',
    '.current-program-item', '.played-item', '.queue-block-heading', '.planned-code-row']) {
    assert.ok(css.includes(selector), `${selector} sem regra compacta`);
  }
  assert.match(css, /\.queue-item\s*\{\s*min-height:45px;/);
  assert.match(css, /\.queue-item\.next-highlight\s*\{\s*min-height:52px;/);
  assert.match(css, /\.current-program-item\s*\{\s*min-height:64px;/);
});

test('barra de progresso e controles nao sao ocultados', () => {
  assert.match(css, /\.current-program-item:has\(\.catarina-current-progress\)\s*\{\s*padding-bottom:19px!important/);
  assert.match(css, /\.queue-list \.catarina-current-progress\s*\{[^}]*height:8px/);
  assert.match(css, /\.queue-actions \.mini,[\s\S]*\.queue-cue-button\s*\{\s*min-height:25px/);
  assert.doesNotMatch(css, /display\s*:\s*none\s*!important/);
});

test('grafico perde apenas respiros e preserva os componentes', () => {
  assert.match(css, /\.playout-panel\s*\{\s*padding-bottom:0!important/);
  assert.match(css, /\.player-controls-row\s*\{\s*padding-bottom:2px!important/);
  assert.doesNotMatch(css, /\.live-wave-backdrop\s*\{/);
});
