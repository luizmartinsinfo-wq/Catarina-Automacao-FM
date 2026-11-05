'use strict';
const {chromium}=require('playwright');
const {spawn}=require('node:child_process');
const fs=require('node:fs');
const os=require('node:os');
const path=require('node:path');
const assert=require('node:assert/strict');

function wave(seconds){
 const sampleRate=8000,count=sampleRate*seconds,dataBytes=count*2,b=Buffer.alloc(44+dataBytes);
 b.write('RIFF',0);b.writeUInt32LE(dataBytes+36,4);b.write('WAVEfmt ',8);b.writeUInt32LE(16,16);
 b.writeUInt16LE(1,20);b.writeUInt16LE(1,22);b.writeUInt32LE(sampleRate,24);
 b.writeUInt32LE(sampleRate*2,28);b.writeUInt16LE(2,32);b.writeUInt16LE(16,34);
 b.write('data',36);b.writeUInt32LE(dataBytes,40);
 for(let i=0;i<count;i++)b.writeInt16LE(Math.round(1200*Math.sin(i*2*Math.PI*440/sampleRate)),44+i*2);
 return b;
}
async function main(){
 const dir=fs.mkdtempSync(path.join(os.tmpdir(),'catarina-v482-'));
 const folder=path.join(dir,'Sertanejo','Antigas');fs.mkdirSync(folder,{recursive:true});
 const audioPath=path.join(folder,'Artista - Musica especial.wav');
 fs.writeFileSync(audioPath,wave(4));
 let proc,browser;
 try{
  let output='';proc=spawn(process.argv[2],['--no-browser','--port','18882','--data',path.join(dir,'dados')]);
  proc.stdout.on('data',d=>output+=d);proc.stderr.on('data',d=>output+=d);
  const address=await new Promise((resolve,reject)=>{
   const poll=setInterval(()=>{const match=output.match(/http:\/\/127[^\s]+/);if(match){clearInterval(poll);resolve(match[0])}},60);
   setTimeout(()=>{clearInterval(poll);reject(Error(output||'servidor não iniciou'))},15000);
  });
  browser=await chromium.launch({executablePath:process.env.CATARINA_CHROME,headless:true,args:['--no-sandbox']});
  const page=await browser.newPage({viewport:{width:1600,height:1050},locale:'pt-BR',timezoneId:'America/Sao_Paulo'});
  const errors=[];page.on('pageerror',e=>errors.push(e.message));
  await page.goto(address);await page.waitForFunction(()=>state&&leaseReady&&window.catarinaExplorerMusic);
  await page.evaluate(async({folder,audioPath})=>{
   await api('files/root',{path:folder,kind:'music',name:'Antigas'});
   await api('files/add',{paths:[audioPath],kind:'music',enqueue:false});
   await refresh();await browseFolder(folder);
  },{folder,audioPath});
  await page.waitForFunction(()=>document.querySelector('.audio-file .file-duration')?.textContent.includes('00:04'),null,{timeout:14000});
  assert.equal(await page.locator('#explorerDurationToggle').getAttribute('aria-pressed'),'true');
  await page.locator('#explorerDurationToggle').click();
  assert.equal(await page.locator('#explorerDurationToggle').getAttribute('aria-pressed'),'false');
  assert.equal(await page.locator('.audio-file .file-duration').isVisible(),false);
  await page.locator('#explorerDurationToggle').click();
  assert.equal(await page.locator('.audio-file .file-duration').textContent(),'00:04');
  await page.locator('.audio-file').click();
  assert.match(await page.locator('#explorerMusicStatus').textContent(),/Sem execução recente/);
  await page.evaluate(()=>{
   const t=state.tracks.find(t=>t.kind==='music');
   state.played=[{kind:'music',trackId:t.id,startedAt:new Date().toISOString(),status:'fim'}];
   txtPlanWindow.blocks=[{at:new Date(Date.now()+7200000).toISOString(),kind:'musical',source:'GRADE',trackIds:[t.id],chosenTrackIds:[]}];
   window.catarinaExplorerMusic.updateStatus();
  });
  const status=await page.locator('#explorerMusicStatus').textContent();
  assert.match(status,/Tocou/);assert.match(status,/Programada/);assert.match(status,/em ~2h/);
  if(process.env.CATARINA_V482_SCREENSHOT)await page.screenshot({path:process.env.CATARINA_V482_SCREENSHOT});
  assert.deepEqual(errors,[]);
  console.log('PASS v0.48.2: duração real, opção de ocultar, histórico e próximo bloco no rodapé.');
 }finally{await browser?.close();proc?.kill();fs.rmSync(dir,{recursive:true,force:true})}
}
main().catch(error=>{console.error(error);process.exitCode=1});
