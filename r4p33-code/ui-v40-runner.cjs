'use strict';
const {chromium}=require('playwright'),{spawn}=require('node:child_process');
const fs=require('node:fs'),os=require('node:os'),path=require('node:path'),assert=require('node:assert/strict');
async function run(){
 const tmp=fs.mkdtempSync(path.join(os.tmpdir(),'catarina-v40-')),loc=path.join(tmp,'Locucoes');fs.mkdirSync(loc);fs.writeFileSync(path.join(loc,'fala.mp3'),'sample');
 let proc,browser;
 try{
  let output='';proc=spawn(process.argv[2],['--no-browser','--port','18840','--data',tmp]);proc.stdout.on('data',d=>output+=d);proc.stderr.on('data',d=>output+=d);
  const address=await new Promise((resolve,reject)=>{const poll=setInterval(()=>{const m=output.match(/http:\/\/127[^\s]+/);if(m){clearInterval(poll);resolve(m[0])}},60);setTimeout(()=>{clearInterval(poll);reject(new Error(output))},10000).unref()});
  browser=await chromium.launch({headless:true,executablePath:process.env.CATARINA_CHROME,args:['--no-sandbox','--autoplay-policy=no-user-gesture-required']});
  const page=await browser.newPage({viewport:{width:1600,height:950}}),errors=[];page.on('pageerror',e=>errors.push(e.message));await page.goto(address);
  await page.waitForFunction(()=>state&&leaseReady&&studioLayout.installed&&window.catarinaAnalogVU?.preferences&&window.catarinaFolderIcons);
  const dock=await page.evaluate(()=>({clock:$('vuClockDock').contains($('mainStereoVU')),height:$('mainStereoVU').getBoundingClientRect().height,count:document.querySelectorAll('.analog-vu').length}));
  assert(dock.clock,'VUs abaixo da contagem de tempo');assert(dock.height<85,'VUs devem ser estreitos, height='+dock.height);assert.equal(dock.count,2);
  if(process.env.CATARINA_V40_DEFAULT_SCREENSHOT)await page.locator('.playout-panel').screenshot({path:process.env.CATARINA_V40_DEFAULT_SCREENSHOT});
  await page.locator('button[data-view="settings"]').click();await page.locator('[data-vu-setting="model"]').selectOption('led');await page.locator('[data-vu-setting="palette"]').selectOption('blue');
  assert.equal(await page.locator('#mainStereoVU').getAttribute('data-model'),'led');
  await page.locator('[data-vu-setting="position"]').selectOption('topbar');
  assert.equal(await page.evaluate(()=>$('vuTopbarDock').contains($('mainStereoVU'))),true);
  await page.locator('[data-vu-setting="position"]').selectOption('clock');
  await page.locator('[data-vu-setting="model"]').selectOption('retro');
  await page.locator('[data-vu-setting="sensitivity"]').fill('19');
  assert.equal(await page.evaluate(()=>window.catarinaAnalogVU.preferences().sensitivity),19);
  await page.locator('button[data-view="studio"]').click();
  await page.locator('.playout-panel').scrollIntoViewIfNeeded();
  const p=await page.locator('.vu-move').boundingBox();await page.mouse.move(p.x+p.width/2,p.y+p.height/2);await page.mouse.down();await page.mouse.move(p.x+p.width/2+50,p.y+p.height/2+40,{steps:5});await page.mouse.up();
  const free=await page.locator('#mainStereoVU').evaluate(el=>({free:el.classList.contains('vu-free'),position:el.parentElement?.className,css:getComputedStyle(el).position}));
  if(!free.free)console.log('VU drag diagnostic:',p,free,await page.evaluate(()=>window.catarinaAnalogVU.preferences()));
  assert.equal(free.free,true,'arrasto livre deve funcionar');
  await page.evaluate(async folder=>{await api('files/icon',{path:folder,icon:'microphone'});await refresh();await browseFolder(folder)},loc);
  assert.equal(await page.locator('#explorerItems .file-icon .catarina-file-glyph').first().textContent().then(s=>s.includes('🎙')),true,'áudio herda ícone de microfone');
  await page.reload();await page.waitForFunction(()=>state&&leaseReady&&window.catarinaAnalogVU?.preferences);
  assert.equal(await page.evaluate(()=>window.catarinaAnalogVU.preferences().position),'free','posição persistente');
  assert.equal(await page.evaluate(path=>window.catarinaFolderIcons.chosen(path),loc),'microphone','ícone persistente no cadastro');
  await page.evaluate(async()=>{await engine.ensure();await engine.router.start('official',state.settings);
   const ctx=engine.ctx,merge=ctx.createChannelMerger(2);window.vuTestOsc=[];
   for(let i=0;i<2;i++){const osc=ctx.createOscillator(),gain=ctx.createGain();osc.frequency.value=i?700:230;gain.gain.value=i?.008:.3;osc.connect(gain).connect(merge,0,i);osc.start();window.vuTestOsc.push(osc)}merge.connect(engine.master);
  });
  await page.waitForFunction(()=>Number($('vuLeftDB').textContent.match(/-?\d+/)?.[0])>Number($('vuRightDB').textContent.match(/-?\d+/)?.[0]));
  if(process.env.CATARINA_V40_SCREENSHOT)await page.locator('.playout-panel').screenshot({path:process.env.CATARINA_V40_SCREENSHOT});
  await page.evaluate(()=>window.vuTestOsc.forEach(osc=>osc.stop()));
  assert.deepEqual(errors,[]);console.log('PASS v0.40 UI: VUs compactos, LEDs, cores, topo, arrasto livre, sensibilidade, persistência, ícones herdados e canais L/R.');
 }finally{await browser?.close();proc?.kill();fs.rmSync(tmp,{recursive:true,force:true})}
}
run().catch(e=>{console.error(e);process.exitCode=1});
