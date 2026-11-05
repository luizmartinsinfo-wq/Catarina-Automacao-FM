'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const src=name=>fs.readFileSync(path.join(__dirname,name),'utf8');

test('R4P36 saves on-air grade edits in a private journal, never in Maker TXT',()=>{
 const storage=src('operator_grade_persistence.go'),handler=src('plan_session_edits.go');
 assert.match(storage,/grade-operador\.json/);
 assert.match(storage,/os\.CreateTemp\(s\.dir/);
 assert.match(storage,/os\.Rename\(tempPath/);
 assert.match(handler,/commitOperatorGradeLocked/);
 assert.match(handler,/OriginalSignature: originalSignature/);
 assert.doesNotMatch(handler,/os\.WriteFile\(current\.File/);
});

test('Maker changes to a different block are rebased, same-block conflicts are explicit',()=>{
 const text=src('text_plan.go'),storage=src('operator_grade_persistence.go');
 const buttons=src('web/r4p33-playlist-actions.js'),operator=src('web/future-grade-operator-r4p5.js');
 assert.match(text,/reconcileOperatorGradeLocked/);
 assert.match(text,/json:"conflict,omitempty"/);
 assert.match(storage,/operatorSourceSignature\(lines\[line\]\) == edit\.OriginalSignature/);
 assert.match(storage,/edit\.Conflict = true/);
 assert.match(buttons,/dataset\.planUseGrade/);
 assert.match(buttons,/dataset\.planKeepLive/);
 assert.match(operator,/action=useGrade\?'use-grade':'keep-live'/);
 assert.match(operator,/if\(!await appConfirm/);
});

test('R4P33 auto-centering and cue preview are retained in R4P36',()=>{
 const p=src('web/programming.js');
 assert.match(p,/queueCenterDelay/);
 assert.match(p,/scrollToProgram/);
 assert.match(p,/data-plan-cue/);
 assert.match(src('web/txt-block-editor.js'),/Esta programação continuará após reiniciar/);
});
