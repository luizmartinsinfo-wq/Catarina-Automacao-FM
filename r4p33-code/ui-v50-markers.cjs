'use strict';
const {chromium}=require('playwright');
const {spawn}=require('node:child_process');
const fs=require('node:fs');
const os=require('node:os');
const path=require('node:path');
const assert=require('node:assert/strict');

async function main(){
 const directory=fs.mkdtempSync(path.join(os.tmpdir(),'catarina-v50-markers-'));
 let server,browser;
 try{
  let output='';server=spawn(process.argv[2],['--no-browser','--port','18884','--data',path.join(directory,'dados')]);
  server.stdout.on('data',data=>output+=data);server.stderr.on('data',data=>output+=data);
  const url=await new Promise((resolve,reject)=>{
   const interval=setInterval(()=>{const match=output.match(/http:\/\/127[^\s]+/);if(match){clearInterval(interval);resolve(match[0])}},70);
   setTimeout(()=>{clearInterval(interval);reject(Error(output||'Servidor não iniciou'))},15000);
  });
  browser=await chromium.launch({executablePath:process.env.CATARINA_CHROME,headless:true,args:['--no-sandbox']});
  const page=await browser.newPage({viewport:{width:1600,height:950},locale:'pt-BR',timezoneId:'America/Sao_Paulo'});
  const errors=[];page.on('pageerror',error=>errors.push(error.message));
  await page.goto(url);await page.waitForFunction(()=>state&&leaseReady&&window.catarinaLiveWave&&typeof renderThreeDecks==='function');
  const marks=await page.evaluate(()=>{
   const stamp={id:'test-stamp',kind:'jingle',title:'Carimbo da Catarina',duration:8};
   const music={id:'test-song',kind:'music',title:'Música com marcações salvas',artist:'Artista',duration:200,
    edit:{in:10,out:180,segue:165,fadeIn:4,fadeOut:5},chorus:{start:55,length:20},
    stamp:{trackId:stamp.id,at:90,gain:1,duck:.5}};
   state.tracks.push(stamp,music);
   const active={track:music,entry:{id:'preview',blockId:'test',blockKind:'musical'},audio:{currentTime:72,paused:false},segment:{start:10,end:180,completed:0,loop:false}};
   const points=window.catarinaLiveWave.markerPlan(active);
   const peaks=new Float32Array(1600);
   for(let i=0;i<1600;i++)peaks[i]=.15+.65*Math.abs(Math.sin(i*.027)+.2*Math.sin(i*.14))/1.2;
   window.catarinaLiveWave.cache.set(music.id,{peaks,duration:200});
   engine.frame=()=>{}; // Keep the fake demo segment stable for this read-only screenshot.
   window.catarinaLiveWave.update(active);
   renderThreeDecks({active,mode:'playing',previousMusicalTrack:null});
   document.querySelector('#nowTitle').textContent=music.title;
   document.querySelector('#nowArtist').textContent='Artista · exemplo de marcações';
   const canvas=document.querySelector('#liveWaveCanvas');
   return {points,pointerEvents:getComputedStyle(canvas).pointerEvents,canvasSize:[canvas.width,canvas.height]};
  });
  assert.deepEqual(marks.points.map(m=>m.type),['in','out','chorus','stamp','segue','fadeIn','fadeOut']);
  assert.equal(marks.pointerEvents,'none','marcadores bloquearam os controles');
  const byType=Object.fromEntries(marks.points.map(m=>[m.type,m]));
  assert.ok(Math.abs(byType.chorus.from-(55-10)/170)<.001);
  assert.ok(Math.abs(byType.chorus.to-(75-10)/170)<.001);
  assert.ok(Math.abs(byType.stamp.at-90/170)<.001);
  assert.ok(Math.abs(byType.stamp.to-98/170)<.001);
  assert.ok(Math.abs(byType.segue.at-(165-10)/170)<.001);
  assert.ok(marks.canvasSize.every(x=>x>100),'gráfico não desenhado');
  assert.deepEqual(await page.evaluate(()=>window.catarinaLiveWave.markerPlan({track:{kind:'commercial'},segment:{start:0,end:60}})),[],'comercial não deve mostrar marcações musicais');
  if(process.env.CATARINA_V50_SCREENSHOT)await page.screenshot({path:process.env.CATARINA_V50_SCREENSHOT});
  assert.deepEqual(errors,[]);
  console.log('PASS: marcações discretas de IN/FIM, refrão, carimbo, SEGUE e fades sobre a onda; sem alterar clique e audio.');
 }finally{await browser?.close();server?.kill();fs.rmSync(directory,{recursive:true,force:true})}
}
main().catch(error=>{console.error(error);process.exitCode=1});
