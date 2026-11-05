'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const test=require('node:test');
const read=file=>fs.readFileSync('web/'+file,'utf8');

test('vinhetas têm formulário e configurações próprios, separados da música',()=>{
 const source=read('jingle-editor-v1139.js');
 assert.match(source,/id='jingleEditorDialog'/); // dialog identity is explicit
 assert.match(source,/jingleFadeIn/);
 assert.match(source,/jingleFadeOut/);
 assert.match(source,/data-transition-kind="jingle"/);
 assert.match(source,/kind==='jingle'/);
 assert.match(source,/fadeIn,fadeOut,transitionSeconds/);
 assert.match(source,/await change\('track'/);
 assert.match(read('index.html'),/jingle-editor-v1139\.js/);
});

test('o clique direito e o editor musical direcionam vinhetas ao editor exclusivo',()=>{
 assert.match(read('audio-context-menu.js'),/catarinaOpenJingleEditor\(id\)/);
 assert.match(read('broadcast-tools.js'),/if\(chosen\.kind==='jingle'\)/);
 assert.match(read('broadcast-tools.js'),/\['music','commercial','voice','news'\]/);
});

test('a transição WASAPI não mistura fade-in na entrada da vinheta',()=>{
 const source=fs.readFileSync('media.go','utf8');
 assert.match(source,/m\.next\.track\.kind == "jingle"/);
 assert.match(source,/incomingGain = 1/);
 assert.match(source,/nL\*incomingGain/);
});
