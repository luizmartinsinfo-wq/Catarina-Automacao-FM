'use strict';
const {chromium}=require('playwright'),{spawn}=require('node:child_process');
const fs=require('node:fs'),os=require('node:os'),path=require('node:path'),assert=require('node:assert/strict');

async function main(){
 const dir=fs.mkdtempSync(path.join(os.tmpdir(),'catarina-carts-v51-'));let server,browser;
 try{
  let output='';server=spawn(process.argv[2],['--no-browser','--port','18886','--data',path.join(dir,'dados')]);
  server.stdout.on('data',d=>output+=d);server.stderr.on('data',d=>output+=d);
  const url=await new Promise((resolve,reject)=>{
   const timer=setInterval(()=>{const m=output.match(/http:\/\/127[^\s]+/);if(m){clearInterval(timer);resolve(m[0])}},60);
   setTimeout(()=>{clearInterval(timer);reject(Error(output||'Servidor não iniciou'))},15000);
  });
  browser=await chromium.launch({executablePath:process.env.CATARINA_CHROME,headless:true,args:['--no-sandbox']});
  const page=await browser.newPage({viewport:{width:1550,height:980},locale:'pt-BR'});
  const errors=[];page.on('pageerror',e=>errors.push(e.message));
  await page.goto(url);await page.waitForFunction(()=>state&&leaseReady&&window.catarinaTransitionEditor);
  await page.evaluate(async()=>{await change('demo',{});await refresh()});
  const trackId=await page.evaluate(()=>state.tracks.find(t=>t.kind==='jingle')?.id||state.tracks[0].id);
  await page.evaluate(id=>{setStudioToolTab('buttons');openCartEdit(0);},trackId);
  assert.equal(await page.locator('#cartEditUseColor').isVisible(),true);
  assert.equal(await page.locator('#cartEditNext').isVisible(),true);
  await page.locator('#cartEditTrack').selectOption(trackId);
  await page.locator('#cartEditUseColor').check();await page.locator('#cartEditColor').fill('#2196b5');
  await page.locator('#cartEditNext').selectOption('down');
  await page.locator('#cartEditForm button[type=submit]').click();
  await page.waitForFunction(()=>state?.cartOptions?.[0]?.next==='down');
  const color=await page.evaluate(()=>({saved:state.cartOptions[0].color,applied:document.querySelector('[data-cart="0"]').classList.contains('cart-colored'),label:document.querySelector('[data-cart="0"] .cart-next-indicator')?.textContent.trim()}));
  assert.deepEqual(color,{saved:'#2196b5',applied:true,label:'↓'});
  assert.ok((await page.locator('[data-cart="0"]').getAttribute('style')).includes('--cart-tone:#2196b5'));
  const directions=await page.evaluate(()=>{
   const columns=getComputedStyle($('carts')).gridTemplateColumns.trim().split(/\s+/).length;
   return {columns,down:cartNeighbor(0,'down'),up:cartNeighbor(0,'up'),right:cartNeighbor(0,'right'),left:cartNeighbor(0,'left')};
  });
  assert.equal(directions.down,directions.columns);
  assert.equal(directions.up,-1);assert.equal(directions.left,-1);
  assert.equal(directions.right,1);
  const flows=await page.evaluate(async id=>{
   const nextIndex=cartNeighbor(0,'down');
   await change('carts',{index:nextIndex,trackId:id,next:'program'});
   const original=engine.playOverlay,program=engine.playPause;
   const calls=[];engine.playOverlay=async(id,_preview,index,fromSequence)=>calls.push({id,index,fromSequence});
   engine.playPause=async()=>calls.push({program:true});
   engine.overlayTrack=null;engine.cartAutoHops=0;
   await engine.advanceCart(0,engine.cartAutoGeneration);
   await engine.advanceCart(nextIndex,engine.cartAutoGeneration);
   engine.playOverlay=original;engine.playPause=program;
   return calls;
  },trackId);
  assert.deepEqual(flows,[{id:trackId,index:directions.down,fromSequence:true},{program:true}]);
  await page.evaluate(()=>openCartEdit(0));
  assert.equal(await page.locator('#cartEditOutput').isVisible(),true);
  await page.locator('#cartEditOutput').selectOption('@windows');
  await page.locator('#cartEditForm button[type=submit]').click();
  await page.waitForFunction(()=>state.cartOptions[0].outputDevice==='@windows');
  const routing=await page.evaluate(async id=>{
   await change('carts',{index:1,trackId:id,outputDevice:'sink-individual'});
   await change('carts',{index:2,trackId:id,outputDevice:''});
   state.settings.buttonsDevice='sink-geral';
   const old={ensure:engine.ensure,router:engine.router,overlay:engine.overlay,overlaySegment:engine.overlaySegment,overlayTrack:engine.overlayTrack,overlayCart:engine.overlayCart,applySettings:engine.applySettings,duck:engine.duck,event:engine.event};
   const calls=[];
   try{
    engine.ensure=async()=>{};
    engine.router={buses:{buttons:{id:''}},start:async(name,config)=>{calls.push({name,device:config.buttonsDevice});engine.router.buses.buttons.id=config.buttonsDevice}};
    engine.overlay={pause(){},play:async()=>{}};
    engine.overlaySegment={stop(){},setLoop(){},prepare:async()=>{}};
    engine.overlayTrack=null;engine.overlayCart=null;engine.applySettings=()=>{};engine.duck=()=>{};engine.event=async()=>{};
    for(const index of [0,1,2])await engine.playOverlay(id,false,index);
   }finally{Object.assign(engine,old)}
   return calls;
  },trackId);
  assert.deepEqual(routing,[{name:'buttons',device:''},{name:'buttons',device:'sink-individual'},{name:'buttons',device:'sink-geral'}]);
  await page.evaluate(()=>openCartEdit(1));
  await page.locator('#cartEditNext').selectOption('program');
  await page.locator('#cartEditLoop').check();
  await page.locator('#cartEditForm button[type=submit]').click();
  assert.equal(await page.locator('#cartEditDialog').isVisible(),true,'LOOP + sequência deveria ser rejeitado');
  assert.deepEqual(errors,[]);
  if(process.env.CATARINA_V51_SCREENSHOT){await page.locator('#cartEditLoop').uncheck();await page.locator('#cartEditForm button[type=submit]').click();await page.screenshot({path:process.env.CATARINA_V51_SCREENSHOT})}
  console.log('PASS v51/v52: cores, setas, sequência, programa e placas individuais/herdadas da configuração geral.');
 }finally{await browser?.close();server?.kill();fs.rmSync(dir,{recursive:true,force:true})}
}
main().catch(e=>{console.error(e);process.exitCode=1});
