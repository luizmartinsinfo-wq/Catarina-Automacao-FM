const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const read=name=>fs.readFileSync(path.join(__dirname,'web',name),'utf8');

test('VU da pre-escuta e dos botoes tem polling rapido sem requisicoes concorrentes',()=>{
 const cue=read('native-audio-lab.js'),buttons=read('native-cart-integration.js');
 assert.match(cue,/if\(!nativeCueTrack\|\|cueLevelBusy\)return/);
 assert.match(buttons,/if\(!activeNative\|\|cartLevelBusy\)return/);
 assert.match(cue,/catarinaMixer\?\.updateMeters\?\.\(\)/);
 assert.match(buttons,/catarinaMixer\?\.updateMeters\?\.\(\)/);
 assert.match(cue,/\},90\);/);
 assert.match(buttons,/\},90\);/);
});

test('VU da grade e geral repinta fora do relogio de 100ms da grade',()=>{
 assert.match(read('app.js'),/setInterval\(\(\)=>window\.catarinaMixer\?\.updateMeters\(\),50\)/);
 assert.match(read('native-program-official.js'),/catarinaNativeOfficialLevels=\{[^\n]+\};\s*window\.catarinaNativeOfficialSourceLevels=\{[^\n]+\};\s*window\.catarinaMixer\?\.updateMeters\?\.\(\)/);
 const css=read('mixer-vu-v11314.css');
 assert.match(css,/transition:width 35ms linear/);
 assert.match(read('index.html'),/mixer-vu-v11314\.css/);
});

test('reiniciar interface volta ao estudio antes do reload e conserva o audio WASAPI',()=>{
 const app=read('app.js');
 const restart=app.slice(app.indexOf("case 'restartInterface':"),app.indexOf("case 'restartInterface':")+1900);
 assert.match(restart,/window\.history\.replaceState\(null,'',window\.location\.pathname\+window\.location\.search\+'#studio'\)/);
 assert.ok(restart.indexOf('window.history.replaceState')<restart.indexOf('window.location.reload()'));
 assert.match(restart,/sessionStorage\.setItem\('catarina\.interface-restart-state'/);
});
