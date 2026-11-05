'use strict';
const test=require('node:test'),assert=require('node:assert/strict');
const fs=require('node:fs'),path=require('node:path');
const source=name=>fs.readFileSync(path.join(__dirname,name),'utf8');

test('R4P33 renders all future blocks without the old 500-block cutoff',()=>{
 const p=source('web/programming.js'),server=source('text_plan.go');
 assert.match(p,/future\.forEach\(\(block,bi\)=>/);
 assert.doesNotMatch(p,/future\.slice\(0,500\)/);
 assert.match(server,/if hours < 24 \{/);
});

test('future MAPA and GRADE have the same edit, drag, preview, remove and move actions',()=>{
 const p=source('web/programming.js'),operator=source('web/future-grade-operator-r4p5.js');
 const addition=source('web/r4p33-playlist-actions.js');
 assert.match(p,/editable=Date\.parse\(block\.at\)>Date\.now\(\)/);
 assert.match(p,/\$\{editable\?'draggable/);
 assert.match(p,/data-plan-remove-item/);
 assert.match(p,/data-plan-cue/);
 assert.match(operator,/\['GRADE','MAPA'\]\.includes\(block\?\.source\)/);
 assert.match(operator,/source:block\.source/);
 assert.match(operator,/block\.source!==payload\.source/);
 assert.match(operator,/chosenTrackIds/);
 assert.match(addition,/dataset\.planMoveItem/);
 assert.match(source('txt_editor.go'),/q\.Source != "GRADE" && q\.Source != "MAPA"/);
});

test('extra selection circles are absent but clicking rows still selects a position',()=>{
 const selection=source('web/queue-selection.js'),future=source('web/future-selection.js');
 assert.match(selection,/function queueSelectButton\(id\)\{return ''\}/);
 assert.doesNotMatch(future,/document\.createElement\('button'\)/);
 assert.match(future,/selectPlannedAudio/);
 assert.match(selection,/row\.classList\.toggle\('queue-plan-selected',selected\)/);
});

test('controls remain visible and future commercial blocks share live queue layout',()=>{
 const css=source('web/r4p33-playlist.css');
 const html=source('web/index.html');
 assert.match(css,/\.planned-block\.block-kind-commercial::before/);
 assert.match(css,/flex-wrap:wrap!important/);
 assert.match(css,/\.queue-planned-actions\[open\]/);
 assert.match(css,/\.planned-row-move/);
 assert.match(html,/r4p33-playlist\.css/);
 assert.match(html,/r4p33-playlist-actions\.js/);
});

test('editing the future preserves exact audio choices on a move or removal',()=>{
 const operator=source('web/future-grade-operator-r4p5.js');
 const editor=source('web/txt-block-editor.js');
 assert.match(operator,/const choices=\[\.\.\.\(block\.chosenTrackIds\|\|\[\]\)\];choices\.splice\(position,1\)/);
 assert.match(operator,/await save\(block,updated,choices\)/);
 assert.match(editor,/chosenTrackIds:\[\.\.\.\(block\.chosenTrackIds\|\|\[\]\)\]/);
 assert.match(editor,/chosenTrackIds:txtBlockDraft\.chosenTrackIds/);
});
