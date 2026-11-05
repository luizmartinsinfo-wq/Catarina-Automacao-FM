'use strict';
const {chromium}=require('playwright'),{spawn}=require('node:child_process');
const fs=require('node:fs'),os=require('node:os'),path=require('node:path'),assert=require('node:assert/strict');
async function run(){
 const folder=fs.mkdtempSync(path.join(os.tmpdir(),'catarina-v41-'));let proc,browser;
 try{
  let output='';proc=spawn(process.argv[2],['--no-browser','--port','18841','--data',folder]);proc.stdout.on('data',d=>output+=d);proc.stderr.on('data',d=>output+=d);
  const address=await new Promise((resolve,reject)=>{const timer=setInterval(()=>{const m=output.match(/http:\/\/127[^\s]+/);if(m){clearInterval(timer);resolve(m[0])}},50);setTimeout(()=>{clearInterval(timer);reject(new Error('startup: '+output))},10000).unref()});
  browser=await chromium.launch({headless:true,executablePath:process.env.CATARINA_CHROME,args:['--no-sandbox','--autoplay-policy=no-user-gesture-required']});
  const page=await browser.newPage({viewport:{width:1600,height:940}}),errors=[];page.on('pageerror',e=>errors.push(e.message));await page.goto(address);
  await page.waitForFunction(()=>state&&leaseReady&&studioLayout.installed&&window.catarinaAnalogVU?.preferences);
  const initial=await page.evaluate(()=>{
   const panel=document.querySelector('.playout-panel').getBoundingClientRect(),consoleEl=document.querySelector('.console-layout').getBoundingClientRect();
   return {inside:$('playerControlsRow').contains($('mainStereoVU'))&&$('playerControlsRow').contains($('play')),locked:window.catarinaAnalogVU.preferences().locked,panelHeight:panel.height,spacer:consoleEl.top-panel.bottom};
  });
  assert(initial.inside,'os comandos e medidores devem dividir a mesma faixa');assert(initial.locked,'posição travada por padrão');
  assert(initial.panelHeight<430,'player deve ser compacto: '+initial.panelHeight);assert(initial.spacer<160,'espaço desnecessário entre painéis: '+initial.spacer);
  await page.evaluate(async()=>{await change('demo',{});await change('queue',{action:'clear'});const t=state.tracks.find(t=>t.kind==='bed')||state.tracks[0];await change('queue',{action:'add',trackIds:[t.id,t.id,'@PAUSA']})});
  await page.locator('#play').click();await page.waitForFunction(()=>engine.mode==='playing'&&$('queue').querySelector('.current-program-item')&&$('queue').querySelector('.next-highlight'));
  const status=await page.evaluate(()=>{
   const item=document.querySelector('.current-program-item'),next=document.querySelector('.next-highlight');
   return {anchor:document.getElementById('programAnchor').getBoundingClientRect().height,label:item.querySelector('.on-air-label').textContent,nextLabel:next.querySelector('.up-next-label')?.textContent,hot:getComputedStyle(item).backgroundImage,cool:getComputedStyle(next).backgroundImage}
  });
  assert(status.anchor<20,'não reservar centenas de pixels acima do atual');
  assert(status.label.includes('TOCANDO AGORA'));assert(status.nextLabel.includes('PRÓXIMO'));
  assert(status.hot.includes('linear-gradient'));assert(status.cool.includes('linear-gradient'));assert.notEqual(status.hot,status.cool);
  if(process.env.CATARINA_V41_SCREENSHOT)await page.locator('#studioCanvas').screenshot({path:process.env.CATARINA_V41_SCREENSHOT});
  // Só desloca o medidor depois de liberar o cadeado; ao soltar, trava de novo.
  await page.locator('.playout-panel').scrollIntoViewIfNeeded();
  const before=await page.locator('#mainStereoVU').evaluate(el=>el.parentElement.id);
  await page.locator('.vu-move').click();assert.equal(await page.locator('#mainStereoVU').evaluate(el=>el.parentElement.id),before);
  await page.locator('.vu-lock').click();assert.equal(await page.evaluate(()=>window.catarinaAnalogVU.preferences().locked),false);
  const r=await page.locator('.vu-move').boundingBox();await page.mouse.move(r.x+9,r.y+9);await page.mouse.down();await page.mouse.move(r.x+65,r.y+50,{steps:5});await page.mouse.up();
  assert.equal(await page.evaluate(()=>window.catarinaAnalogVU.preferences().position),'free');
  assert.equal(await page.evaluate(()=>window.catarinaAnalogVU.preferences().locked),true);
  await page.reload();await page.waitForFunction(()=>state&&leaseReady&&window.catarinaAnalogVU?.preferences);
  assert.equal(await page.evaluate(()=>window.catarinaAnalogVU.preferences().position),'free');
  assert.equal(await page.evaluate(()=>window.catarinaAnalogVU.preferences().locked),true);
  await page.locator('#studioLayoutSidebar summary').click();
  await page.locator('#studioLayoutLock').click();await page.locator('#studioLayoutFit').click();await page.waitForFunction(()=>document.querySelector('.studio-canvas').classList.contains('layout-custom'));
  assert.equal(await page.evaluate(()=>$('playerControlsRow').contains($('play'))),true,'comandos devem funcionar em layout flutuante');
  await page.setViewportSize({width:1040,height:850});await page.waitForTimeout(160);
  assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth>innerWidth),false,'layout não deve transbordar horizontalmente');
  assert.deepEqual(errors,[]);console.log('PASS v0.41 UI: player compacto, VU travado/reencaixável, cor do áudio atual, próximo destacado, grade sem área vazia, layout flutuante.');
 }finally{await browser?.close();proc?.kill();fs.rmSync(folder,{recursive:true,force:true})}
}
run().catch(e=>{console.error(e);process.exitCode=1});
