'use strict';
const {chromium}=require('playwright');
const {spawn}=require('node:child_process');
const fs=require('node:fs'),os=require('node:os'),path=require('node:path'),assert=require('node:assert/strict');

async function main(){
 const directory=fs.mkdtempSync(path.join(os.tmpdir(),'catarina-transitions-'));
 let server,browser;
 try{
  let output='';server=spawn(process.argv[2],['--no-browser','--port','18885','--data',path.join(directory,'dados')]);
  server.stdout.on('data',d=>output+=d);server.stderr.on('data',d=>output+=d);
  const url=await new Promise((resolve,reject)=>{
   const interval=setInterval(()=>{const m=output.match(/http:\/\/127[^\s]+/);if(m){clearInterval(interval);resolve(m[0])}},60);
   setTimeout(()=>{clearInterval(interval);reject(Error(output||'Servidor não iniciou'))},15000);
  });
  browser=await chromium.launch({executablePath:process.env.CATARINA_CHROME,headless:true,args:['--no-sandbox']});
  const page=await browser.newPage({viewport:{width:1550,height:980},locale:'pt-BR',timezoneId:'America/Sao_Paulo'});
  const errors=[];page.on('pageerror',e=>errors.push(e.message));
  await page.goto(url);await page.waitForFunction(()=>state&&leaseReady&&window.catarinaTransitionEditor);
  await page.evaluate(async()=>{await change('demo',{});await refresh()});
  const music=await page.evaluate(()=>state.tracks.find(t=>t.kind==='music')?.id);
  assert.ok(music,'sem áudio de demonstração');
  await page.evaluate(id=>window.catarinaOpenChorusForTrack(id),music);
  assert.equal(await page.locator('#v50BeforeEnd').isVisible(),true);
  assert.equal(await page.locator('#v50SaveAudio').isVisible(),true);
  assert.equal(await page.locator('#v48BatchSeconds').isVisible(),false,'edição em lote deve iniciar recolhida');
  assert.equal(await page.locator('#chorusSaveSegue').isVisible(),false,'botões antigos duplicados');
  assert.ok((await page.locator('#openChorusEditor').textContent()).includes('transições'));
  const duration=await page.evaluate(id=>track(id).duration,music);
  await page.locator('#chorusAudioOut').fill(String(Math.min(duration-1,60)));
  await page.locator('#v50BeforeEnd').fill('10');
  await page.locator('#v50Overlap').fill('5');
  await page.locator('#v50SaveAudio').click();
  await page.waitForFunction(id=>track(id)?.edit?.transitionSeconds===5,music);
  const saved=await page.evaluate(id=>track(id).edit,music);
  assert.ok(Math.abs(saved.segue-(saved.out-10))<.01,'SEGUE não corresponde a 10 segundos antes do FIM');
  assert.equal(saved.transitionSeconds,5);
  const details=await page.evaluate(id=>({
   auto:transitionCue(track(id),track(id).edit.out,track(id)),
   overlap:transitionOverlap(track(id),track(id)),
   zero:{...track(id),edit:{...track(id).edit,transitionSeconds:0}},
  }),music);
  assert.ok(Math.abs(details.auto-saved.segue)<.01);
  assert.equal(details.overlap,5);
  assert.equal(await page.evaluate(obj=>transitionOverlap(obj,obj),details.zero),0);
  const crossKinds=await page.evaluate(()=>{
   const music={id:'a',kind:'music',edit:{transitionSeconds:7}},jingle={id:'b',kind:'jingle'},commercial={id:'c',kind:'commercial'};
   const markedCommercial={...commercial,edit:{segue:20,transitionSeconds:0}};
   return [transitionOverlap(music,jingle),transitionOverlap(jingle,{...commercial,edit:{transitionSeconds:7}}),transitionOverlap(markedCommercial,music),transitionCue(markedCommercial,40,music)];
  });
  assert.deepEqual(crossKinds,[7,0,0,20],'transição individual precisa funcionar entre categorias, sem sobreposição comercial automática');
  await page.locator('#v50Overlap').fill('0');await page.locator('#v50SaveAudio').click();
  await page.waitForFunction(id=>track(id)?.edit?.transitionSeconds===0,music);
  assert.ok((await page.locator('#v50SaveStatus').textContent()).includes('salvos'));
  await page.locator('#chorusDialog [data-close="chorusDialog"]').click();
  await page.evaluate(id=>openEdit(id),music);
  await page.locator('#v50OpenFromEdit').click();
  assert.equal(await page.locator('#chorusDialog').isVisible(),true);
  await page.locator('#chorusDialog [data-prod-window="max"]').click();
  assert.equal(await page.locator('#chorusDialog').evaluate(el=>el.classList.contains('production-maximized')),true);
  if(process.env.CATARINA_V50_EDITOR_SCREENSHOT)await page.screenshot({path:process.env.CATARINA_V50_EDITOR_SCREENSHOT});
  assert.deepEqual(errors,[],'erros de JavaScript');
  console.log('PASS v50: janela de transições, entrada antecipada, sobreposição individual, corte sem mistura, lote e atalho.');
 }finally{await browser?.close();server?.kill();fs.rmSync(directory,{recursive:true,force:true})}
}
main().catch(error=>{console.error(error);process.exitCode=1});
