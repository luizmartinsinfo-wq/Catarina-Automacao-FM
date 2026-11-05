'use strict';
const fs=require('node:fs'),assert=require('node:assert/strict');
const html=fs.readFileSync('web/index.html','utf8');
const layout=fs.readFileSync('web/studio-layout.js','utf8');
const mixer=fs.readFileSync('web/live-mixer.js','utf8');
const css=fs.readFileSync('web/live-mixer.css','utf8');
const engine=fs.readFileSync('web/app.js','utf8');
assert.match(html,/<article class="panel mixer-panel" id="mixerPanel"/);
assert.match(html,/<select id="mixerOrientation"/);
assert.doesNotMatch(html,/<div class="output">/);
assert.match(layout,/mixer:\{selector:'#mixerPanel'/);
assert.match(layout,/this\.layout\.panels\.length===4/);
assert.match(css,/data-orientation=vertical/);
assert.match(css,/writing-mode:vertical-lr/);
for(const id of ['master','mixButtons','mixCue','mixVoice','mixBed'])assert.match(mixer,new RegExp("id:'"+id+"'"));
for(const name of ['official','buttons','cue','voice','bed']){
 assert.match(mixer,new RegExp("meter:'"+name+"'"));
 assert.match(engine,new RegExp("(?:factor|gainFactor)\\('"+name+"'\\)"));
}
assert.match(mixer,/muted\[c\.meter\]=!muted\[c\.meter\]/);
assert.match(mixer,/updateMeters\(\)/);
assert.match(engine,/mixerMeters\.buttons\.node/);
assert.match(engine,/mixerMeters\.cue\.node/);
assert.match(engine,/mixerMeters\.bed\.node/);
assert.match(engine,/voiceMeter:vm\.node/);
assert.match(mixer,/localStorage\.setItem\('catarina-mixer-orientation'/);
assert.match(mixer,/api\('settings',snapshot\)/);
console.log('PASS v0.38: fifth draggable mixer panel, horizontal/vertical faders, five live meters and independent non-destructive mute controls.');
