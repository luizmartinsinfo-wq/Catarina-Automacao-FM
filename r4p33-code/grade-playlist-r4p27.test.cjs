'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const vm=require('node:vm');
const web=name=>fs.readFileSync(path.join(__dirname,'web',name),'utf8');

function cueHarness(){
 const played=[];
 const tracks={
  'real-music':{id:'real-music',kind:'music',path:'C:\\Musicas\\musica.mp3'},
  'real-jingle':{id:'real-jingle',kind:'jingle',path:'C:\\Vinhetas\\vinheta.mp3'},
 };
 const block={source:'GRADE',at:'2026-11-04T21:00:00-03:00',trackIds:['@MUSICA','real-jingle'],chosenTrackIds:['real-music',''],playIndices:[0,1]};
 const context={
  document:{addEventListener(){}},
  engine:{playPreview:async id=>played.push(id)},
  txtPlanWindow:{blocks:[block]},
  entryTrack:({trackId,selectedTrackId})=>tracks[selectedTrackId||trackId]||{id:trackId,kind:'missing'},
  track:id=>tracks[id],
 };
 vm.runInNewContext(web('queue-cue.js'),context);
 const button=(position,key=block.source+'|'+block.at)=>({dataset:{planCue:'0:'+position},closest:()=>({dataset:{planKey:key}})});
 return {context,block,played,button};
}

test('pre-escuta funciona diretamente na musica de um bloco futuro, sem iniciar AR',async()=>{
 const {context,played,button}=cueHarness();
 await context.previewPlannedAudio(button(0));
 await context.previewPlannedAudio(button(1));
 assert.deepEqual(played,['real-music','real-jingle']);
 assert.doesNotMatch(web('queue-cue.js').match(/async function previewPlannedAudio\([\s\S]*?\n\}/)?.[0]||'',/engine\.(?:playPause|stop|next|advance)/);
});

test('pre-escuta futura nunca toca uma linha descartada, dinamica ou desatualizada',async()=>{
 const {context,block,played,button}=cueHarness();
 await assert.rejects(()=>context.previewPlannedAudio(button(0,'GRADE|outra-data')),/programação mudou/);
 block.playIndices=[1];
 await assert.rejects(()=>context.previewPlannedAudio(button(0)),/não faz parte/);
 block.playIndices=[0,1];block.chosenTrackIds[0]='';
 await assert.rejects(()=>context.previewPlannedAudio(button(0)),/ainda não foi definido/);
 assert.deepEqual(played,[]);
});

test('cada item futuro tem comando de ouvir e horario proprio para buscar na playlist',()=>{
 const programming=web('programming.js');
 const times=web('queue-compact.js');
 const playlist=web('grade-playlist-r4p26.js');
 const css=web('grade-playlist-r4p26.css');
 assert.match(programming,/data-plan-cue/);
 assert.match(programming,/planned-cue-button/);
 assert.match(times,/row\.dataset\.playlistTime=String\(item\.startMs\)/);
 assert.match(playlist,/\.planned-code-row\[data-playlist-time\]/);
 assert.match(playlist,/queueCalendarInspecting=true/);
 assert.match(css,/\.planned-cue-button:disabled/);
});
