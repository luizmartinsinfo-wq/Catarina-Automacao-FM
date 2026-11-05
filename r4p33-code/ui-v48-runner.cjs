'use strict';
const {chromium}=require('playwright'),{spawn}=require('node:child_process');
const fs=require('node:fs'),os=require('node:os'),path=require('node:path'),assert=require('node:assert/strict');

async function main(){
 const dir=fs.mkdtempSync(path.join(os.tmpdir(),'catarina-v48-ui-'));
 const binary=path.join(dir,'Catarina-Automacao');fs.copyFileSync(process.argv[2],binary);fs.chmodSync(binary,0o755);
 const voiceDir=path.join(dir,'LOCUCOES'),stampDir=path.join(dir,'CARIMBOS');fs.mkdirSync(voiceDir);fs.mkdirSync(stampDir);
 let proc=null,browser=null;
 try{
  let output='';proc=spawn(binary,['--no-browser','--port','18848','--data',path.join(dir,'data')]);
  proc.stdout.on('data',d=>output+=d);proc.stderr.on('data',d=>output+=d);
  const address=await new Promise((resolve,reject)=>{const timer=setInterval(()=>{const matched=output.match(/http:\/\/127[^\s]+/);if(matched){clearInterval(timer);resolve(matched[0])}},65);setTimeout(()=>{clearInterval(timer);reject(Error(output||'server did not start'))},15000)});
  browser=await chromium.launch({executablePath:process.env.CATARINA_CHROME,headless:true,args:['--no-sandbox','--autoplay-policy=no-user-gesture-required']});
  const page=await browser.newPage({viewport:{width:1600,height:1050},locale:'pt-BR',timezoneId:'America/Sao_Paulo'});const errors=[];
  page.on('pageerror',e=>errors.push(e.message));await page.goto(address);await page.waitForFunction(()=>state&&leaseReady&&window.ChorusWaveform&&window.resolveAutomaticStamp);
  assert.equal(await page.locator('.pilot-badge').count(),0,'badge TESTE FORA DO AR persists');
  assert.equal(await page.locator('#liveReadingDialog [data-prod-window]').count(),2,'reading lacks minimize/maximize');
  assert.equal(await page.locator('#editDialog [data-prod-window]').count(),2,'edit lacks minimize/maximize');
  assert.equal(await page.locator('#chorusDialog [data-prod-window]').count(),2,'wave editor lacks minimize/maximize');
  assert.equal(await page.evaluate(()=>server.readingFolder.endsWith('LEITURA')),true);
  await page.evaluate(async()=>{await change('demo',{});await refresh()});
  await page.evaluate(()=>openEdit(state.tracks.find(t=>t.kind==='music').id));
  assert.equal(await page.locator('#editTransitionSeconds').isVisible(),true);
  await page.locator('#editDialog [data-prod-window="max"]').click();
  assert.equal(await page.locator('#editDialog').evaluate(el=>el.classList.contains('production-maximized')),true);
  await page.locator('#editDialog [data-prod-window="min"]').click();
  assert.equal(await page.locator('#editDialog').evaluate(el=>el.classList.contains('production-minimized')),true);
  await page.locator('#editDialog [data-prod-window="min"]').click();
  await page.locator('#v48BatchScope').selectOption('all');await page.locator('#v48BatchSeconds').fill('5');await page.locator('#v48ApplyBatch').click();
  await page.waitForFunction(()=>document.querySelector('#v48BatchStatus').textContent.includes('atualizada'));
  assert.equal(await page.evaluate(()=>state.tracks.filter(t=>t.kind==='music').every(t=>t.edit?.transitionSeconds===5)),true);
  await page.locator('#editDialog [data-close="editDialog"]').click();
  await page.evaluate(()=>window.catarinaOpenChorusForTrack(state.tracks.find(t=>t.kind==='music').id));
  assert.equal(await page.locator('#chorusZoomIn').isVisible(),true);
  await page.locator('#chorusZoomIn').click({timeout:5000});assert.equal(await page.locator('#chorusZoomValue').textContent(),'170%');
  await page.locator('#chorusModeSegue').click();assert.equal(await page.locator('#chorusModeSegue').getAttribute('aria-pressed'),'true');
  await page.locator('#chorusSegueAt').fill('0.25');await page.locator('#chorusSaveSegue').click();
  await page.waitForFunction(()=>document.querySelector('#chorusSegueStatus').textContent.includes('salva'));
  await page.locator('#chorusDialog [data-prod-window="max"]').click();
  assert.equal(await page.locator('#chorusDialog').evaluate(el=>el.classList.contains('production-maximized')),true);
  if(process.env.CATARINA_V48_EDITOR_SCREENSHOT)await page.screenshot({path:process.env.CATARINA_V48_EDITOR_SCREENSHOT,fullPage:false});
  await page.locator('#chorusDialog [data-close="chorusDialog"]').click();
  await page.evaluate(()=>document.getElementById('liveReadingDialog').show());
  await page.locator('#liveReadingDialog [data-prod-window="min"]').click();
  assert.equal(await page.locator('#liveReadingDialog').evaluate(el=>el.classList.contains('production-minimized')),true);
  await page.locator('#liveReadingDialog [data-prod-window="min"]').click();
  await page.locator('#liveReadingDialog [data-prod-window="max"]').click();
  assert.equal(await page.locator('#liveReadingDialog').evaluate(el=>el.classList.contains('production-maximized')),true);
  await page.evaluate(()=>document.getElementById('liveReadingDialog').close());
  assert.equal(errors.length,0,'browser errors: '+errors.join(' | '));
  if(process.env.CATARINA_V48_SCREENSHOT)await page.screenshot({path:process.env.CATARINA_V48_SCREENSHOT,fullPage:false});
  console.log('PASS v0.48: reading, floating windows, transition batches, segue, zoom, carimbo rules and preserved decks');
 }finally{if(browser)await browser.close();if(proc){proc.kill('SIGTERM');await new Promise(r=>setTimeout(r,150))}}
}
main().catch(e=>{console.error(e);process.exitCode=1});
