const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');

const html = fs.readFileSync('web/index.html', 'utf8');
const js = fs.readFileSync('web/explorer.js', 'utf8');
const css = fs.readFileSync('web/explorer-compact.css', 'utf8');

test('R4P18: controla lista compacta, duracao e navegacao com IDs unicos', () => {
  for (const id of ['explorerSearch', 'explorerLayout', 'explorerDurationToggle',
    'explorerPreview', 'cueStop', 'explorerBack', 'explorerForward',
    'explorerUp', 'explorerHome']) {
    assert.equal((html.match(new RegExp(`id="${id}"`, 'g')) || []).length, 1, id);
  }
});

test('R4P18: CUE no topo, busca no rodape e linhas de 23px', () => {
  assert.ok(html.indexOf('id="explorerPreview"') < html.indexOf('id="explorerItems"'));
  assert.ok(html.indexOf('id="explorerSearch"') > html.indexOf('id="explorerItems"'));
  assert.match(css, /\.file-list \.file-item\{[^}]*height:23px/);
  assert.match(css, /\.file-list \.file-duration\{[^}]*text-align:right/);
});

test('R4P21: lista como padrao e duplo clique retorna ao acesso rapido', () => {
  assert.match(js, /layout:'list'/);
  assert.match(js, /localStorage\.getItem\('catarina\.explorer\.layout'\)/);
  assert.match(js, /localStorage\.setItem\('catarina\.explorer\.layout'/);
  assert.match(js, /async function explorerDoubleBack\(\)\{[\s\S]*?await browseFolder\('','push'\)/);
  assert.doesNotMatch(js, /explorer-double-back-hint/);
});

test('R4P20: pastas da raiz preservam tamanho e layout independentes dos arquivos', () => {
  assert.match(js, /rootLayout:'icons'/);
  assert.match(js, /shortcutRoot\?\(explorer\.rootLayout==='list'\?'file-list explorer-shortcut-root'/);
  assert.match(css, /\.explorer-shortcut-root\.file-list \.file-item\{/);
});
