'use strict';
const {chromium}=require('playwright'),{spawn}=require('child_process');
const fs=require('fs'),os=require('os'),path=require('path'),assert=require('assert');
async function run(){
 const profile=fs.mkdtempSync(path.join(os.tmpdir(),'catarina-v16-'));let proc,browser;
 try{
  let output='';proc=spawn(process.argv[2],['-test.run=^TestSpeechUIHarness$','-test.timeout=3m'],{env:{...process.env,CATARINA_UI_TEST_PROFILE:profile}});
  proc.stdout.on('data',d=>output+=d);proc.stderr.on('data',d=>output+=d);
  let address='';for(let n=0;n<100;n++){const m=output.match(/http:\/\/127\.0\.0\.1:\d+\/\?token=[^\s]+/);if(m){address=m[0];break}await new Promise(r=>setTimeout(r,100))}
  if(!address)throw new Error('Harness: '+output);
  browser=await chromium.launch({headless:true,executablePath:process.env.CATARINA_CHROME||undefined,args:['--no-sandbox']});
  const page=await browser.newPage({viewport:{width:1500,height:1000},locale:'pt-BR'}),errors=[];
  page.on('pageerror',e=>errors.push(e.message));await page.goto(address);await page.waitForFunction(()=>state&&leaseReady);
  await page.evaluate(async()=>{
   await change('demo',{});
   const saved=await api('tts-preset',{preset:{name:'Kore · teste',provider:'google',voice:'Kore',instruction:'Locução natural',speed:1}});
   await api('speech-automation',{defaultPresetId:saved.id,rules:[]});await refresh();
  });
  await page.locator('.nav[data-view="smart"]').click();
  assert.equal(await page.locator('#smartSelect option').count(),2);
  await page.locator('#smartNew').click();await page.fill('#smartName','Minuto Pet');
  await page.fill('#smartText','Catarina FM. O Minuto Pet de hoje traz um lembrete: mantenha água fresca disponível para seus animais.');
  await page.locator('#smartForm button[type="submit"]').click();
  await page.waitForFunction(()=>state.smartScripts.some(s=>s.name==='Minuto Pet'));
  const scriptID=await page.evaluate(()=>state.smartScripts.find(s=>s.name==='Minuto Pet').id);
  await page.locator('#smartPreview').click();await page.waitForFunction(()=>$('smartResultText').value.includes('água fresca'));
  assert.match(await page.locator('#smartSource').textContent(),/Kore/);
  const tracksBefore=await page.evaluate(()=>state.tracks.length);
  await page.locator('#smartGenerate').click();await page.waitForFunction(n=>state.tracks.length>n,tracksBefore);
  assert.equal(await page.locator('#smartGenerated [data-smart-queue]').count(),1);
  assert.equal(await page.locator('#smartGenerated [data-smart-schedule]').count(),1);
  const generatedID=await page.evaluate(()=>smartGeneratedTrackID);
  await page.evaluate(()=>refresh());
  assert.equal(await page.evaluate(()=>smartGeneratedTrackID),generatedID,'refresh must preserve the generated TTS');
  assert.match(await page.locator('#smartResultText').inputValue(),/água fresca/,'refresh must preserve the editable draft');
  await page.locator('#smartGenerated [data-smart-schedule]').click();
  await page.locator('#scheduleDialog').waitFor({state:'visible'});
  assert.equal(await page.locator('#scheduleTracks li').count(),1,'timed grade starts with generated TTS');
  assert.equal(await page.locator('#scheduleTrack').inputValue(),generatedID);
  await page.fill('#scheduleName','Minuto Pet · horário da tarde');
  await page.fill('#scheduleTime','23:59');
  await page.locator('#scheduleForm button[type="submit"]').click();
  await page.waitForFunction(id=>state.schedules.some(s=>s.trackIds.includes(id)),generatedID);
  await page.locator('#smartGenerated [data-smart-queue]').click();
  await page.waitForFunction(id=>state.queue.some(en=>en.trackId===id),generatedID);
  assert.equal(await page.evaluate(()=>currentView),'studio','queue insertion should reveal the Studio');
  assert.equal(await page.evaluate(()=>selectedQueueID&&state.queue.some(q=>q.id===selectedQueueID&&q.trackId===smartGeneratedTrackID)),true,'inserted TTS should be selected');
  await page.locator('.nav[data-view="smart"]').click();
  assert.equal(await page.locator('#smartGenerated [data-smart-queue]').count(),1,'generated audio must remain usable after queue insert');
  await page.selectOption('#smartMode','prompt');await page.fill('#smartText','Crie um drop atemporal sobre saúde dos pets.');
  await page.locator('#smartForm button[type="submit"]').click();await page.waitForFunction(id=>state.smartScripts.find(s=>s.id===id)?.mode==='prompt',scriptID);
  // Return to template mode for an automatic run that needs no text-AI credits.
  await page.selectOption('#smartMode','template');await page.fill('#smartText','Catarina FM. O Minuto Pet está no ar!');
  await page.locator('#smartForm button[type="submit"]').click();await page.waitForFunction(id=>state.smartScripts.find(s=>s.id===id)?.mode==='template',scriptID);
  await page.check('#smartAutoEnabled');await page.selectOption('#smartAutoScript',scriptID);await page.fill('#smartAutoInterval','1');
  await page.locator('#smartAutoForm button[type="submit"]').click();await page.waitForFunction(()=>state.smartAuto.enabled&&state.smartAuto.interval===1);
  await page.evaluate(async()=>{
   await change('queue',{action:'clear'});
   const m=state.tracks.find(t=>t.kind==='music');await change('queue',{action:'add',trackIds:[m.id]});
   const event={channel:'programa',entryId:'completed-song',trackId:m.id,title:m.title,kind:'music'};
   await api('event',{...event,action:'inicio'});await api('event',{...event,action:'fim'});await refresh();
  });
  assert.equal(await page.evaluate(()=>state.smartAuto.pending),true);
  const generated=await page.evaluate(()=>api('smart/auto',{}));assert.equal(generated.inserted,true);
  await page.evaluate(()=>refresh());
  assert.equal(await page.evaluate(()=>state.queue[0].source),'Locutor Inteligente');
  assert.equal(await page.evaluate(()=>state.queue[0].trackId),'@SMART:'+scriptID);
  assert.equal(await page.evaluate(()=>entryTrack(state.queue[0])?.kind),'voice');
  const autoEntry=await page.evaluate(()=>state.queue[0].id);
  const prepared=await page.evaluate(id=>api('speech-command/prepare',{entryId:id}),autoEntry);
  assert.equal(prepared.track.kind,'voice');
  await page.evaluate(()=>refresh());
  assert.equal(await page.evaluate(()=>!!state.queue[0].speech),true);
  assert.equal(await page.evaluate(()=>state.smartAuto.pending),false);
  assert.equal((await page.evaluate(()=>api('smart/auto',{}))).inserted,false);
  assert.equal(await page.evaluate(()=>codedTitle({kind:'music',title:'Panda - Calcinha de Renda',code:'M0019'})),'PANDA - calcinha de renda');
  if(process.env.CATARINA_SCREENSHOT)await page.screenshot({path:process.env.CATARINA_SCREENSHOT,fullPage:true});
  assert.deepEqual(errors,[]);await page.evaluate(()=>api('shutdown',{}));
  console.log('PASS v0.17 UI: fixed TTS and direct intelligent command, auto queues command once, prepares TTS in place, timed grade and music labels.');
 }finally{await browser?.close();proc?.kill();fs.rmSync(profile,{recursive:true,force:true})}
}
run().catch(e=>{console.error(e);process.exitCode=1});
