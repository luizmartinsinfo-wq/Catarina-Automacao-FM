'use strict';
const {chromium}=require('playwright'),{spawn}=require('node:child_process');
const fs=require('node:fs'),os=require('node:os'),path=require('node:path'),assert=require('node:assert/strict');
async function run(){
 const folder=fs.mkdtempSync(path.join(os.tmpdir(),'catarina-v39-'));let proc,browser;
 try{
  let output='';proc=spawn(process.argv[2],['--no-browser','--port','18839','--data',folder]);proc.stdout.on('data',d=>output+=d);proc.stderr.on('data',d=>output+=d);
  const address=await new Promise((resolve,reject)=>{const poll=setInterval(()=>{const found=output.match(/http:\/\/127[^\s]+/);if(found){clearInterval(poll);resolve(found[0])}},50);setTimeout(()=>{clearInterval(poll);reject(new Error('Startup timeout: '+output))},10000).unref()});
  browser=await chromium.launch({headless:true,executablePath:process.env.CATARINA_CHROME,args:['--no-sandbox','--autoplay-policy=no-user-gesture-required']});
  const page=await browser.newPage({viewport:{width:1600,height:1000}}),errors=[];page.on('pageerror',e=>errors.push(e.message));
  await page.goto(address);await page.waitForFunction(()=>state&&leaseReady&&studioLayout.installed&&window.catarinaAnalogVU);
  assert.equal(await page.locator('.analog-vu').count(),2);
  const rects=await page.locator('.analog-vu').evaluateAll(elements=>elements.map(el=>({x:el.getBoundingClientRect().x,y:el.getBoundingClientRect().y,width:el.getBoundingClientRect().width})));
  assert.equal(rects[0].y,rects[1].y,'Os VUs devem ficar lado a lado');assert(rects[1].x>rects[0].x);
  assert(rects[0].width>=70,'Os VUs devem manter leitura visível');
  const overlapped=await page.evaluate(()=>{const a=$('mainStereoVU').getBoundingClientRect(),b=$('deckA').getBoundingClientRect(),c=$('deckB').getBoundingClientRect();return [b,c].some(x=>a.left<x.right&&a.right>x.left&&a.top<x.bottom&&a.bottom>x.top)});
  assert.equal(overlapped,false,'Deck A/B não podem cobrir os VUs');
  await page.evaluate(async()=>{
   await engine.ensure();await engine.router.start('official',state.settings);
   const ctx=engine.ctx,merge=ctx.createChannelMerger(2);window.testVUOsc=[];
   for(let channel=0;channel<2;channel++){const osc=ctx.createOscillator(),gain=ctx.createGain();osc.frequency.value=channel?800:450;gain.gain.value=channel?.025:.3;osc.connect(gain).connect(merge,0,channel);osc.start();window.testVUOsc.push(osc)}
   merge.connect(engine.master);
  });
  await page.waitForFunction(()=>Number($('vuLeftDB').textContent.match(/-?\d+/)?.[0])>Number($('vuRightDB').textContent.match(/-?\d+/)?.[0]),{timeout:5000});
  const db=await page.locator('.vu-foot strong').allTextContents();
  if(process.env.CATARINA_V39_SCREENSHOT)await page.locator('.playout-panel').screenshot({path:process.env.CATARINA_V39_SCREENSHOT});
  await page.evaluate(()=>window.testVUOsc.forEach(osc=>osc.stop()));
  await page.evaluate(async()=>{await change('demo',{});await change('queue',{action:'clear'});const t=state.tracks.find(t=>t.kind==='bed');await change('queue',{action:'add',trackIds:[t.id,'@PAUSA']})});
  await page.locator('#play').click();await page.waitForFunction(()=>engine.mode==='playing'&&$('queue').querySelector('.current-program-item'));
  await page.locator('#backToCurrent').click();
  const centered=await page.evaluate(()=>{const box=$('queue'),item=box.querySelector('.current-program-item');return Math.abs((item.getBoundingClientRect().top+item.offsetHeight/2)-(box.getBoundingClientRect().top+box.clientHeight/2))});
  assert(centered<8,'O áudio atual deve ficar no centro visual da grade; distância='+centered);
  await page.locator('#queueCenterDelay').selectOption('3');
  await page.locator('#queue').hover();await page.mouse.wheel(0,700);await page.waitForFunction(()=>browsePlayed===true);
  await page.waitForTimeout(3350);await page.waitForFunction(()=>browsePlayed===false,{timeout:3000});
  const centeredAgain=await page.evaluate(()=>{const box=$('queue'),item=box.querySelector('.current-program-item');return Math.abs((item.getBoundingClientRect().top+item.offsetHeight/2)-(box.getBoundingClientRect().top+box.clientHeight/2))});
  assert(centeredAgain<8,'O áudio atual deve recentralizar após 3 s');
  await page.locator('#queueCenterDelay').selectOption('10');await page.reload();await page.waitForFunction(()=>state&&leaseReady);assert.equal(await page.locator('#queueCenterDelay').inputValue(),'10');
  await page.setViewportSize({width:1040,height:900});await page.waitForTimeout(160);
  assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth>innerWidth),false,'Não deve causar rolagem horizontal geral');
  assert.deepEqual(errors,[]);console.log('PASS v0.39 UI: VUs retrô lado a lado, medições L/R independentes, centralização real e atraso configurável persistente.',db);
 }finally{if(browser)await browser.close();proc?.kill();fs.rmSync(folder,{recursive:true,force:true})}
}
run().catch(e=>{console.error(e);process.exitCode=1});
