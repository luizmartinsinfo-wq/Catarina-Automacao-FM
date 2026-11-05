/* UI regression for the Catarina FM v0.15 queue, pause access and music labels. */
'use strict';
const {chromium}=require('playwright');
const {spawn}=require('child_process');
const fs=require('fs'),os=require('os'),path=require('path'),assert=require('assert');
async function run(){
 const profile=fs.mkdtempSync(path.join(os.tmpdir(),'catarina-v15-'));
 let proc,browser;
 try{
  let output='';proc=spawn(process.argv[2],['-test.run=^TestSpeechUIHarness$','-test.timeout=2m'],{env:{...process.env,CATARINA_UI_TEST_PROFILE:profile}});
  proc.stdout.on('data',data=>output+=data);proc.stderr.on('data',data=>output+=data);
  let address='';for(let i=0;i<100;i++){const match=output.match(/http:\/\/127\.0\.0\.1:\d+\/\?token=[^\s]+/);if(match){address=match[0];break}await new Promise(resolve=>setTimeout(resolve,100))}
  if(!address)throw new Error('UI harness failed to start: '+output);
  browser=await chromium.launch({headless:true,executablePath:process.env.CATARINA_CHROME||undefined,args:['--no-sandbox']});
  const page=await browser.newPage({viewport:{width:1680,height:1100},locale:'pt-BR'});
  const errors=[];page.on('pageerror',error=>errors.push(error.message));await page.goto(address);await page.waitForFunction(()=>state&&leaseReady);
  assert.equal(await page.locator('#queueQuickPause').count(),1);
  assert.equal(await page.locator('#studioCommandsPane #addPause').count(),0);
  await page.evaluate(async()=>{
   await change('demo',{});await change('queue',{action:'clear'});
   const song=state.tracks.find(t=>t.kind==='music');
   state.played=Array.from({length:5},(_,i)=>({entryId:'played-'+i,kind:'music',code:'M000'+i,title:'Artista '+i+' - Canção Antiga',artist:'',startedAt:new Date().toISOString(),status:'fim'}));
   engine.mode='playing';engine.active={entry:{id:'current-1',source:'Automático'},track:{...song,kind:'music',title:'Panda - Calcinha de Renda Ao Vivo',artist:'19'},audio:{paused:false,ended:false,currentTime:20,duration:180},segment:{done:false,loop:false,end:180,start:0}};
   renderQueue();scrollToProgram();
  });
  const metrics=await page.evaluate(()=>{
   const box=$('queue').getBoundingClientRect(),current=document.querySelector('.current-program-item').getBoundingClientRect();
   const previous=[...document.querySelectorAll('.played-item')].slice(-2).map(el=>el.getBoundingClientRect());
   return {height:box.height,center:(current.top+current.bottom)/2-box.top,visible:previous.every(r=>r.top>=box.top-2&&r.bottom<=box.bottom),bottom:current.bottom,boxBottom:box.bottom,scroll:$('queue').scrollTop,scrollMax:$('queue').scrollHeight-$('queue').clientHeight};
  });
  assert(Math.abs(metrics.center-metrics.height/2)<30,JSON.stringify(metrics));
  assert(metrics.visible,'Os 2 últimos áudios devem aparecer acima do atual.');
  assert(metrics.bottom<metrics.boxBottom,'O atual não pode ficar escondido no rodapé.');
  assert.equal(await page.locator('.on-air-label').textContent(),'● TOCANDO AGORA');
  assert.equal(await page.locator('.on-air-label').evaluate(el=>getComputedStyle(el).animationName),'catarina-on-air-pulse');
  assert.match(await page.locator('.current-program-item strong').textContent(),/PANDA - calcinha de renda ao vivo/);
  const labels=await page.evaluate(()=>({coded:codedTitle({kind:'music',code:'M0019',title:'Panda - Calcinha de Renda Ao Vivo',artist:'19'}),folder:explorerDisplayName({name:'Panda - Calcinha de Renda Ao Vivo.mp3',path:'C:\\radios\\Panda - Calcinha de Renda Ao Vivo.mp3',directory:false}),jingle:musicDisplayName({kind:'jingle',title:'Vinheta de abertura'})}));
  assert.equal(labels.coded,'[M0019] PANDA - calcinha de renda ao vivo');
  assert.equal(labels.folder,'PANDA - calcinha de renda ao vivo.mp3');
  assert.equal(labels.jingle,'Vinheta de abertura');
  if(process.env.CATARINA_SCREENSHOT)await page.screenshot({path:process.env.CATARINA_SCREENSHOT,fullPage:true});
  await page.evaluate(()=>{engine.active=null;engine.mode='stopped';state.played=[];renderQueue()});
  await page.locator('#queueQuickPause').click();await page.waitForFunction(()=>state.queue.some(en=>en.trackId==='@PAUSA'));
  assert.equal(await page.evaluate(()=>state.queue.filter(en=>en.trackId==='@PAUSA').length),1);
  assert.deepEqual(errors,[]);
  await page.evaluate(()=>api('shutdown',{}));
  console.log('PASS v0.15 UI: current centered with empty following queue and 2 preceding entries, red pulse, PAUSA shortcut, ARTISTA - música display in queue/folders.');
 }finally{await browser?.close();proc?.kill();fs.rmSync(profile,{recursive:true,force:true})}
}
run().catch(error=>{console.error(error);process.exitCode=1});
