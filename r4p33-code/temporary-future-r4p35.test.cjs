const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');

const read=name=>fs.readFileSync(path.join(__dirname,'web',name),'utf8');

test('R4P35: operator changes in future GRADE/MAPA never call persistent TXT editor',()=>{
 for(const name of ['future-grade-operator-r4p5.js','txt-block-editor.js','queue-selection.js']){
  const source=read(name);
  assert.match(source,/plan-block\/live-edit/,name+' must use runtime edit');
  assert.doesNotMatch(source,/api\('plan-block\/edit'/,name+' must not rewrite TXT');
 }
 assert.match(read('future-grade-operator-r4p5.js'),/data-plan-reset/);
 assert.match(read('r4p33-playlist-actions.js'),/data-plan-reset/);
});

test('R4P35: temporary block is displayed as temporary, without changing location or center',()=>{
 const ui=read('programming.js');
 assert.match(ui,/block\.temporary\?'TEMPORÁRIO'/);
 assert.match(ui,/TXT original preservado|TXT preservado/);
 assert.match(ui,/queueCenterDelay\(\)/);
 assert.match(ui,/scrollToProgram\(entryChanged\)/);
 assert.match(read('txt-block-editor.js'),/txtBlockHard'\)\.disabled=true/);
});
