const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const html=fs.readFileSync(path.join(__dirname,'web/index.html'),'utf8');
const css=fs.readFileSync(path.join(__dirname,'web/mixer-faders-v11311.css'),'utf8');
const code=fs.readFileSync(path.join(__dirname,'web/live-mixer.js'),'utf8');

test('estilo novo substitui estilos antigos e apresenta trilha real de volume',()=>{
 assert.ok(html.indexOf('mixer-faders-v11311.css')>html.indexOf('studio-tweaks-v11310.css'));
 assert.match(css,/::-webkit-slider-runnable-track/);
 assert.match(css,/::-webkit-slider-thumb/);
 assert.match(css,/::-moz-range-track/);
 assert.match(css,/::-moz-range-thumb/);
 assert.match(css,/var\(--fader-fill,100%\)/);
});

test('fader horizontal e vertical tem trilha e cursor integrados',()=>{
 assert.match(css,/appearance:none/);
 assert.match(css,/data-orientation="vertical"[\s\S]*rotate\(-90deg\)/);
 assert.match(css,/data-orientation="horizontal"/);
 assert.match(code,/input\.style\.setProperty\('--fader-fill',input\.value\+'%'\)/);
});

test('painel compacto nao esmaga faders verticais e preserva preferencia',()=>{
 assert.match(code,/Math\.max\(72,Math\.min\(160,faderHeight\)\)/);
 assert.doesNotMatch(code,/if\(faderHeight<82\).*setOrientation\('horizontal'\)/);
 assert.match(code,/localStorage\.setItem\('catarina-mixer-orientation',orientation\.value\)/);
 assert.match(code,/setOrientation\('vertical'\)/);
});
