'use strict';
const {chromium}=require('playwright'),{spawn}=require('node:child_process');
const fs=require('node:fs'),os=require('node:os'),path=require('node:path'),assert=require('node:assert/strict');
async function main(){
 const folder=fs.mkdtempSync(path.join(os.tmpdir(),'catarina-v45-'));let proc,browser;
 try{
  let output='';proc=spawn(process.argv[2],['--no-browser','--port','18845','--data',folder]);proc.stdout.on('data',d=>output+=d);proc.stderr.on('data',d=>output+=d);
  const address=await new Promise((resolve,reject)=>{const interval=setInterval(()=>{const m=output.match(/http:\/\/127[^\s]+/);if(m){clearInterval(interval);resolve(m[0])}},60);setTimeout(()=>{clearInterval(interval);reject(new Error(output))},11000).unref()});
  browser=await chromium.launch({headless:true,executablePath:process.env.CATARINA_CHROME,args:['--no-sandbox','--autoplay-policy=no-user-gesture-required']});
  const page=await browser.newPage({viewport:{width:1600,height:1050}}),errors=[];page.on('pageerror',error=>errors.push(error.message));
  await page.goto(address);await page.waitForFunction(()=>state&&leaseReady&&window.ChorusWaveform);
  await page.evaluate(async()=>{await change('demo',{})});
  const music=await page.evaluate(()=>state.tracks.find(t=>t.kind==='music')?.id);assert(music,'demo tem música');
  await page.locator('[data-view="settings"]').first().click();await page.locator('#openChorusEditor').click();
  await page.waitForFunction(()=>document.querySelector('#chorusDialog').open);
  await page.locator('#chorusTrack').selectOption(music);
  await page.waitForFunction(()=>!document.querySelector('#chorusWaveHint').textContent.includes('Lendo')&&document.querySelector('#chorusSeek').max!=='1',{timeout:8000});
  // Audio markings are independent from the yellow chorus selection.
  await page.locator('#chorusStart').fill('4');await page.locator('#chorusLength').fill('5');
  await page.locator('#chorusAudioIn').fill('2');await page.locator('#chorusAudioOut').fill('9');
  await page.waitForTimeout(200);
  const pixels=await page.evaluate(()=>{
   const el=$('chorusWave'),total=Number($('chorusSeek').max),ctx=el.getContext('2d');
   const sample=t=>{const x=Math.round(t/total*el.width),y=Math.floor(el.height*.57);return [...ctx.getImageData(x,y,1,1).data]};
   return {begin:sample(2),end:sample(9),middle:sample(5),width:el.width,total};
  });
  assert(pixels.begin[0]>pixels.begin[1]*1.3,'início vermelho no gráfico '+JSON.stringify(pixels));
  assert(pixels.end[0]>pixels.end[1]*1.3,'fim vermelho no gráfico '+JSON.stringify(pixels));
  assert.equal(await page.locator('#chorusModeRefrain').getAttribute('aria-pressed'),'true','modo amarelo deve continuar selecionado');
  const wave=await page.locator('#chorusWave').boundingBox();
  const duration=await page.locator('#chorusSeek').getAttribute('max');
  // Grabbing the red start LINE directly works with yellow/chorus mode active.
  const sec=wave.width/Number(duration),fromX=wave.x+sec*2+7,toX=fromX+sec,y=wave.y+wave.height*.5;
  await page.mouse.move(fromX,y);await page.mouse.down();
  assert.equal(Number(await page.locator('#chorusAudioIn').inputValue()),2,'pegar a linha não a desloca antes de arrastar');
  await page.mouse.move(toX,y,{steps:8});await page.mouse.up();
  const afterDrag=Number(await page.locator('#chorusAudioIn').inputValue());
  assert(afterDrag>2.5&&afterDrag<3.5,'arrastar INÍCIO vermelho funciona sem trocar de modo: '+afterDrag);
  assert.equal(await page.locator('#chorusStart').inputValue(),'4');
  // The red end CAPTION also works as a mouse-drag handle.
  const endX=wave.x+sec*9-30,labelY=wave.y+24;
  await page.mouse.move(endX,labelY);await page.mouse.down();
  assert.equal(Number(await page.locator('#chorusAudioOut').inputValue()),9,'pegar o rótulo FIM não desloca a linha');
  await page.mouse.move(endX-sec,labelY,{steps:8});await page.mouse.up();
  const endAfter=Number(await page.locator('#chorusAudioOut').inputValue());
  assert(endAfter>7.5&&endAfter<8.5,'arrastar FIM pelo rótulo vermelho: '+endAfter);
  assert.equal(await page.locator('#chorusModeRefrain').getAttribute('aria-pressed'),'true','mover linhas vermelhas não altera modo de refrão');
  assert.equal(await page.locator('#chorusStart').inputValue(),'4','refrão permanece no ponto anterior');
  await page.locator('#chorusSaveAudioMarks').click();
  await page.waitForFunction(id=>Number(state.tracks.find(t=>t.id===id)?.edit?.in)>2.5,music);
  assert(Math.abs((await page.evaluate(id=>state.tracks.find(t=>t.id===id)?.edit?.out,music))-endAfter)<.03);
  const afterSaved=await page.locator('#chorusAudioMarkStatus').textContent();assert.match(afterSaved,/salvas/);
  await page.locator('#chorusDialog [data-close="chorusDialog"]').click();
  // A second open reloads saved audio markers while preserving chorus markers.
  await page.locator('#openChorusEditor').click();
  assert(Math.abs(Number(await page.locator('#chorusAudioIn').inputValue())-afterDrag)<.03);
  assert(Math.abs(Number(await page.locator('#chorusAudioOut').inputValue())-endAfter)<.03);
  if(process.env.CATARINA_V45_SCREENSHOT)await page.screenshot({path:process.env.CATARINA_V45_SCREENSHOT});
  await page.locator('#chorusResetAudioMarks').click();
  await page.waitForFunction(id=>!state.tracks.find(t=>t.id===id)?.edit?.in&&!state.tracks.find(t=>t.id===id)?.edit?.out,music);
  assert.equal(await page.locator('#chorusAudioOut').inputValue(),'0');
  assert.deepEqual(errors,[]);
  console.log('PASS v0.45: INÍCIO vermelho arrastado pela linha e FIM pelo rótulo, sem trocar do modo amarelo, salvos na grade.');
 }finally{await browser?.close();proc?.kill();fs.rmSync(folder,{recursive:true,force:true})}
}
main().catch(error=>{console.error(error);process.exitCode=1});
