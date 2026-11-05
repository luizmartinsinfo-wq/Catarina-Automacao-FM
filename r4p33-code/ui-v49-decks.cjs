'use strict';
const {chromium}=require('playwright');
const {spawn}=require('node:child_process');
const fs=require('node:fs');
const os=require('node:os');
const path=require('node:path');
const assert=require('node:assert/strict');

async function main(){
 const temp=fs.mkdtempSync(path.join(os.tmpdir(),'catarina-v49-'));
 let server,browser;
 try {
  let output='';server=spawn(process.argv[2],['--no-browser','--port','18883','--data',path.join(temp,'dados')]);
  server.stdout.on('data',d=>output+=d);server.stderr.on('data',d=>output+=d);
  const address=await new Promise((resolve,reject)=>{
   const poll=setInterval(()=>{const match=output.match(/http:\/\/127[^\s]+/);if(match){clearInterval(poll);resolve(match[0])}},80);
   setTimeout(()=>{clearInterval(poll);reject(Error(output||'servidor não iniciou'))},15000);
  });
  browser=await chromium.launch({executablePath:process.env.CATARINA_CHROME,headless:true,args:['--no-sandbox']});
  const page=await browser.newPage({viewport:{width:1600,height:950},locale:'pt-BR',timezoneId:'America/Sao_Paulo'});
  const errors=[];page.on('pageerror',e=>errors.push(e.message));
  await page.goto(address);await page.waitForFunction(()=>state&&leaseReady&&typeof renderThreeDecks==='function');
  assert.equal(await page.locator('#setMusicJingles').isChecked(),true);
  const view=await page.evaluate(()=>{
   const song1={id:'v49-song-a',title:'Música que está tocando',artist:'Artista A',duration:190,kind:'music'};
   const vinheta={id:'v49-jingle',title:'Catarina FM · passagem',artist:'Catarina FM',duration:5,kind:'jingle'};
   const song2={id:'v49-song-c',title:'Próxima música',artist:'Artista C',duration:210,kind:'music'};
   state.tracks.push(song1,vinheta,song2);
   state.queue=[{id:'j',trackId:vinheta.id,blockId:'musical-21',blockKind:'musical',source:'Vinheta automática'},{id:'c',trackId:song2.id,blockId:'musical-21',blockKind:'musical',source:'GRADE TXT'}];
   const current={track:song1,entry:{blockId:'musical-21',blockKind:'musical'},audio:{paused:false}};
   renderThreeDecks({active:current,mode:'playing',previousMusicalTrack:null});
   const rect=id=>{const r=document.getElementById(id).getBoundingClientRect();return {x:r.x,y:r.y,right:r.right,bottom:r.bottom,width:r.width,height:r.height}};
   return {a:rect('deckA'),b:rect('deckB'),c:rect('deckC'),panel:rect('playStatus'),headline:rect('nowTitle')};
  });
  if(process.env.CATARINA_V49_SCREENSHOT)await page.screenshot({path:process.env.CATARINA_V49_SCREENSHOT});
  assert.match(await page.locator('#deckA strong').textContent(),/música que está tocando/i);
  assert.match(await page.locator('#deckB strong').textContent(),/Catarina FM/);
  assert.match(await page.locator('#deckC strong').textContent(),/próxima música/i);
  assert.ok(view.b.width<view.a.width&&view.b.width<view.c.width,'deck da vinheta não ficou menor: '+JSON.stringify(view));
  assert.ok(view.a.y>0&&view.b.y>0&&view.c.y>0,'decks ficaram cortados no topo');
  assert.ok(view.a.right<view.b.x+4&&view.b.right<view.c.x+4,'decks se sobrepõem');
  assert.ok(view.c.right<view.panel.x,'decks invadiram o indicador de status');
  await page.evaluate(()=>{
   const j=state.tracks.find(t=>t.id==='v49-jingle');
   state.queue=[{id:'c',trackId:'v49-song-c',blockId:'musical-21',blockKind:'musical',source:'GRADE TXT'}];
   renderThreeDecks({active:{track:j,entry:{blockId:'musical-21',blockKind:'musical'},audio:{paused:false}},mode:'playing',previousMusicalTrack:state.tracks.find(t=>t.id==='v49-song-a')});
  });
  assert.match(await page.locator('#deckB span:first-child').textContent(),/NO AR/);
  assert.match(await page.locator('#deckA span:first-child').textContent(),/ÚLTIMA MÚSICA/);
  assert.match(await page.locator('#deckC strong').textContent(),/próxima música/i);
  await page.evaluate(()=>{
   state.queue=[{id:'c',trackId:'v49-song-c',blockId:'commercial-21',blockKind:'commercial',source:'MAPA TXT'}];
   renderThreeDecks({active:{track:{id:'comercial',title:'Intervalo comercial',kind:'commercial',duration:30},entry:{blockId:'commercial-21',blockKind:'commercial'},audio:{paused:false}},mode:'playing'});
  });
  assert.match(await page.locator('#deckB strong').textContent(),/Intervalo comercial/);
  assert.match(await page.locator('#deckC strong').textContent(),/próxima música/i);
  await page.evaluate(()=>showView('settings'));
  await page.locator('#setMusicJingles').uncheck();
  await page.locator('#settingsForm button.primary').click();
  await page.waitForTimeout(500);
  const firstSaved=await page.evaluate(()=>({saved:state?.settings?.musicJingles,toast:$('toast')?.textContent,invalid:[...document.querySelectorAll('#settingsForm :invalid')].map(e=>({id:e.id,name:e.name,value:e.value,html:e.outerHTML.slice(0,120)}))}));
  assert.equal(firstSaved.saved,false,'falha salvando opção de vinhetas: '+JSON.stringify(firstSaved));
  assert.equal(await page.locator('#setMusicJingles').isChecked(),false);
  await page.locator('#setMusicJingles').check();
  await page.locator('#settingsForm button.primary').click();
  await page.waitForTimeout(500);
  assert.equal(await page.evaluate(()=>state?.settings?.musicJingles),true);
  assert.deepEqual(errors,[]);
  console.log('PASS v0.49.0: três decks, vinheta menor, musical/vinheta/comercial e limites da tela.');
 }finally {await browser?.close();server?.kill();fs.rmSync(temp,{recursive:true,force:true})}
}
main().catch(e=>{console.error(e);process.exitCode=1});
