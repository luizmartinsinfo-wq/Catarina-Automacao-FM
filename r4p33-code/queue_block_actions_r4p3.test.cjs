const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');

const ui=fs.readFileSync(path.join(__dirname,'web/queue-block-controls.js'),'utf8');
const css=fs.readFileSync(path.join(__dirname,'web/queue-block-controls.css'),'utf8');

test('R4P22: blocos musicais e comerciais usam apenas desativar e ativar',()=>{
 assert.match(ui,/button\('Ⅱ Desativar','disableQueueBlock'/);
 assert.match(ui,/button\('Ⅱ Desativar','planOperate','disable:/);
 assert.match(ui,/button\('↺ Ativar','planOperate','enable:/);
 assert.doesNotMatch(ui,/data-remove-queue-block|removeQueueBlock|archiveRemovedBlocks/);
 assert.doesNotMatch(ui,/Excluir bloco|button\('✕ Excluir'/);
 assert.doesNotMatch(css,/operator-removed-archive/);
 assert.match(ui,/keepDisabledBlocksInPlace\(box\)/);
});

test('R4P22: desativado fica cinza com itens visíveis; exclusão individual permanece',()=>{
 const programming=fs.readFileSync(path.join(__dirname,'web/programming.js'),'utf8');
 assert.match(css,/\.planned-block\.operator-plan-disabled\{[^}]*#8595a9/);
 assert.match(css,/\.operator-plan-disabled \.planned-code-row\{opacity:/);
 assert.doesNotMatch(css,/\.operator-plan-disabled \.planned-code-row\{[^}]*display:none/);
 assert.match(programming,/data-queue="remove"/);
 assert.match(ui,/action:'remove',entryId:selected\.id/);
});
