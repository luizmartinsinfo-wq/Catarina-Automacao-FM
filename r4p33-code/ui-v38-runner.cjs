'use strict';
// Real-browser smoke test on an isolated temporary radio profile.
const {chromium}=require('playwright'),{spawn}=require('node:child_process');
const fs=require('node:fs'),os=require('node:os'),path=require('node:path'),assert=require('node:assert/strict');
async function run(){
 const folder=fs.mkdtempSync(path.join(os.tmpdir(),'catarina-mixer-v38-'));let proc,browser;
 try{
  let output='';proc=spawn(process.argv[2],['--no-browser','--port','18797','--data',folder]);proc.stdout.on('data',d=>output+=d);proc.stderr.on('data',d=>output+=d);
  const address=await new Promise((resolve,reject)=>{const poll=setInterval(()=>{const found=output.match(/http:\/\/127[^\s]+/);if(found){clearInterval(poll);resolve(found[0])}},50);setTimeout(()=>{clearInterval(poll);reject(new Error('Startup timeout: '+output))},10000).unref()});
  browser=await chromium.launch({headless:true,executablePath:process.env.CATARINA_CHROME,args:['--no-sandbox','--autoplay-policy=no-user-gesture-required']});
  const page=await browser.newPage({viewport:{width:1600,height:1000}}),errors=[];page.on('pageerror',e=>errors.push(e.message));
  await page.goto(address);await page.waitForFunction(()=>state&&leaseReady&&studioLayout.installed&&window.catarinaMixer);
  assert.doesNotMatch(await page.locator('#systemBanner').textContent(),/Cannot set properties of null/);
  if(process.env.CATARINA_V38_SCREENSHOT)await page.screenshot({path:process.env.CATARINA_V38_SCREENSHOT.replace('.png','-inicial.png'),fullPage:true});
  assert.equal(await page.locator('[data-module]').count(),5);
  for(const id of ['master','mixButtons','mixCue','mixVoice','mixBed'])assert.equal(await page.locator('#'+id).count(),1,id);
  for(const id of ['meter','mixButtonsLevel','mixCueLevel','mixVoiceLevel','mixBedLevel'])assert.equal(await page.locator('#'+id).count(),1,id);
  const master=await page.locator('#master').inputValue();await page.locator('#muteofficial').click();assert.equal(await page.evaluate(()=>catarinaMixer.gainFactor('official')),0);assert.equal(await page.locator('#master').inputValue(),master);await page.locator('#muteofficial').click();assert.equal(await page.evaluate(()=>catarinaMixer.gainFactor('official')),1);
  await page.locator('#mixerOrientation').selectOption('vertical');assert.equal(await page.locator('#liveMixer').getAttribute('data-orientation'),'vertical');assert.equal(await page.locator('#master').evaluate(el=>getComputedStyle(el).writingMode),'vertical-lr');
  if(process.env.CATARINA_V38_SCREENSHOT)await page.locator('#mixerPanel').screenshot({path:process.env.CATARINA_V38_SCREENSHOT.replace('.png','-vertical.png')});
  await page.locator('#mixerOrientation').selectOption('horizontal');
  await page.evaluate(async()=>{await change('demo',{});await change('queue',{action:'clear'});const t=state.tracks.find(t=>t.kind==='bed');await change('queue',{action:'add',trackIds:[t.id,'@PAUSA']})});
  await page.locator('#play').click();await page.waitForFunction(()=>engine.mode==='playing'&&engine.ctx&&engine.mixerMeters?.bed?.node);
  await page.evaluate(async()=>{const t=state.tracks.find(t=>t.kind==='bed');$('bedSelect').value=t.id;await engine.toggleBed()});
  await page.waitForFunction(()=>parseFloat($('meter').style.width)>0.4,{timeout:5000});
  await page.waitForFunction(()=>parseFloat($('mixBedLevel').style.width)>0.4,{timeout:5000});
  const unmuted=await page.evaluate(()=>({official:$('meter').style.width,bed:$('mixBedLevel').style.width}));
  await page.locator('#mutebed').click();assert.equal(await page.evaluate(()=>catarinaMixer.gainFactor('bed')),0);await page.waitForFunction(()=>parseFloat($('mixBedLevel').style.width)<0.5,{timeout:5000});
  await page.locator('#mutebed').click();await page.waitForFunction(()=>parseFloat($('mixBedLevel').style.width)>0.4,{timeout:5000});
  await page.locator('#studioLayoutSidebar').evaluate(el=>el.open=true);await page.locator('#studioLayoutLock').click();await page.waitForFunction(()=>!studioLayout.saving&&!studioLayout.pending.length&&studioLayout.layout.panels.length===5);
  const before=await page.evaluate(()=>structuredClone(studioLayout.layout.panels.find(p=>p.id==='mixer'))),grip=page.locator('[data-module="mixer"] .module-grip');await grip.scrollIntoViewIfNeeded();const rect=await grip.boundingBox();
  await page.mouse.move(rect.x+rect.width/2,rect.y+rect.height/2);await page.mouse.down();await page.mouse.move(rect.x+rect.width/2-100,rect.y+rect.height/2+55,{steps:8});await page.mouse.up();await page.waitForFunction(()=>!studioLayout.saving&&!studioLayout.pending.length);
  const after=await page.evaluate(()=>structuredClone(studioLayout.layout.panels.find(p=>p.id==='mixer')));assert(after.y>before.y+40,'mixer panel must move vertically');
  await page.locator('#studioLayoutLock').click();await page.waitForFunction(()=>!studioLayout.saving&&!studioLayout.pending.length);
  await page.reload();await page.waitForFunction(()=>state&&studioLayout.layout.panels.length===5);assert.equal(await page.locator('#mixerPanel').getAttribute('data-module'),'mixer');assert.doesNotMatch(await page.locator('#systemBanner').textContent(),/Cannot set properties of null/);
  await page.setViewportSize({width:1040,height:950});await page.waitForTimeout(250);assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth>innerWidth),false);
  if(process.env.CATARINA_V38_SCREENSHOT)await page.screenshot({path:process.env.CATARINA_V38_SCREENSHOT,fullPage:true});
  assert.deepEqual(errors,[]);console.log('PASS v0.38 UI: five faders/meters, live sound detection, mute/restore, orientation, movable/persisted mixer and responsive layout.',unmuted);
 }finally{if(browser)await browser.close();proc?.kill();fs.rmSync(folder,{recursive:true,force:true})}
}
run().catch(e=>{console.error(e);process.exitCode=1});
