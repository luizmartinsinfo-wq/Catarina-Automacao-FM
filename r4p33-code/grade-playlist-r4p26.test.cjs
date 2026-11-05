'use strict';
const test=require('node:test'),assert=require('node:assert/strict');
const fs=require('node:fs'),path=require('node:path');
const web=name=>fs.readFileSync(path.join(__dirname,'web',name),'utf8');

test('grade playlist permite consultar qualquer horario das proximas 24 horas',()=>{
 const js=web('grade-playlist-r4p26.js');
 assert.match(js,/for\(let h=1;h<=24;h\+\+\)/);
 assert.match(js,/id="gradePlaylistHour"/);
 assert.match(js,/function jumpToHour\(iso\)/);
 assert.match(js,/\.sort\(\(a,b\)=>a\.at-b\.at\)/);
 assert.match(js,/gradePlaylistNow/);
});

test('consulta nao chama PLAY, STOP ou mutacoes na fila oficial',()=>{
 const js=web('grade-playlist-r4p26.js');
 assert.doesNotMatch(js,/engine\.(?:playPause|stop|next|advance)/);
 assert.doesNotMatch(js,/change\('queue'/);
 assert.match(js,/queueCalendarInspecting=true/);
 assert.match(js,/browsePlayed=true/);
});

test('cada item musical ou comercial mostra horario previsto destacado',()=>{
 const js=web('grade-playlist-r4p26.js'),css=web('grade-playlist-r4p26.css');
 assert.match(js,/\.planned-code-row/);
 assert.match(js,/\.queue-item\[data-entry\]/);
 assert.match(js,/grade-playlist-clock/);
 assert.match(css,/\.grade-playlist-clock/);
 assert.match(js,/decorateQueueTimes\(true\)/);
 assert.match(web('index.html'),/grade-playlist-r4p26\.js/);
});
