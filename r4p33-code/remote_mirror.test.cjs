'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const read=path=>fs.readFileSync(path,'utf8');

test('R4P40 screen viewer is responsive for Safari iPhone without a second playout',()=>{
 const html=read('web/remote-screen-r4p40.html');
 const viewer=read('web/remote-screen-r4p40.js');
 assert.match(html,/name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover"/);
 assert.match(html,/remote-screen-r4p40\.js/);
 assert.match(viewer,/fetch\('\/api\/screen-frame/);
 assert.doesNotMatch(viewer,/\/api\/(?:tick|queue|lease|native-audio)/);
});

test('R4P40 shares only the operator-selected window and posts frames from local studio',()=>{
 const source=read('web/remote-mirror-r4p40.js');
 assert.match(source,/navigator\.mediaDevices\.getDisplayMedia/);
 assert.match(source,/surface&&surface!=='window'&&surface!=='browser'/);
 assert.match(source,/fetch\('\/api\/remote-frame'/);
 assert.match(source,/X-Playout-Owner/);
 assert.match(source,/audio:false/);
 assert.match(read('web/index.html'),/remote-mirror-r4p40\.js/);
});
