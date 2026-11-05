'use strict';
const {chromium}=require('playwright'),{spawn}=require('node:child_process');
const fs=require('node:fs'),os=require('node:os'),path=require('node:path'),assert=require('node:assert/strict');
async function main(){
 const folder=fs.mkdtempSync(path.join(os.tmpdir(),'catarina-v44-'));let proc,browser;
 try{
  let output='';proc=spawn(process.argv[2],['--no-browser','--port','18844','--data',folder]);proc.stdout.on('data',d=>output+=d);proc.stderr.on('data',d=>output+=d);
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
  await page.locator('#chorusModeAudio').click();
  assert.equal(await page.locator('#chorusModeAudio').getAttribute('aria-pressed'),'true');
  const wave=await page.locator('#chorusWave').boundingBox();
  const duration=await page.locator('#chorusSeek').getAttribute('max');
  // Dragging the red beginning marker updates its numeric field.
  const fromX=wave.x+wave.width*2/Number(duration),toX=wave.x+wave.width*3/Number(duration),y=wave.y+wave.height*.5;
  await page.mouse.move(fromX,y);await page.mouse.down();await page.mouse.move(toX,y,{steps:8});await page.mouse.up();
  const afterDrag=Number(await page.locator('#chorusAudioIn').inputValue());
  assert(afterDrag>2.5&&afterDrag<3.5,'marcador arrastável atualiza segundos: '+afterDrag);
  assert.equal(await page.locator('#chorusStart').inputValue(),'4');
  await page.locator('#chorusAudioIn').fill('2');
  await page.locator('#chorusSaveAudioMarks').click();
  await page.waitForFunction(id=>state.tracks.find(t=>t.id===id)?.edit?.in===2,music);
  assert.equal(await page.evaluate(id=>state.tracks.find(t=>t.id===id)?.edit?.out,music),9);
  const afterSaved=await page.locator('#chorusAudioMarkStatus').textContent();assert.match(afterSaved,/salvas/);
  await page.locator('#chorusDialog [data-close="chorusDialog"]').click();
  // A second open reloads saved audio markers while preserving chorus markers.
  await page.locator('#openChorusEditor').click();
  assert.equal(Number(await page.locator('#chorusAudioIn').inputValue()),2);
  assert.equal(Number(await page.locator('#chorusAudioOut').inputValue()),9);
  if(process.env.CATARINA_V44_SCREENSHOT)await page.screenshot({path:process.env.CATARINA_V44_SCREENSHOT});
  await page.locator('#chorusResetAudioMarks').click();
  await page.waitForFunction(id=>!state.tracks.find(t=>t.id===id)?.edit?.in&&!state.tracks.find(t=>t.id===id)?.edit?.out,music);
  assert.equal(await page.locator('#chorusAudioOut').inputValue(),'0');
  assert.deepEqual(errors,[]);
  console.log('PASS v0.44: linhas vermelhas sincronizadas aos segundos, arraste, salvamento e restauração independentes do refrão.');
 }finally{await browser?.close();proc?.kill();fs.rmSync(folder,{recursive:true,force:true})}
}
main().catch(error=>{console.error(error);process.exitCode=1});
