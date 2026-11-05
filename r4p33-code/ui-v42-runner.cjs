'use strict';
const {chromium}=require('playwright'),{spawn}=require('node:child_process');
const fs=require('node:fs'),os=require('node:os'),path=require('node:path'),assert=require('node:assert/strict');
async function run(){
 const folder=fs.mkdtempSync(path.join(os.tmpdir(),'catarina-v42-'));let proc,browser;
 try{
  let output='';proc=spawn(process.argv[2],['--no-browser','--port','18842','--data',folder]);proc.stdout.on('data',d=>output+=d);proc.stderr.on('data',d=>output+=d);
  const address=await new Promise((resolve,reject)=>{const timer=setInterval(()=>{const m=output.match(/http:\/\/127[^\s]+/);if(m){clearInterval(timer);resolve(m[0])}},50);setTimeout(()=>{clearInterval(timer);reject(new Error('startup: '+output))},10000).unref()});
  browser=await chromium.launch({headless:true,executablePath:process.env.CATARINA_CHROME,args:['--no-sandbox','--autoplay-policy=no-user-gesture-required']});
  const page=await browser.newPage({viewport:{width:1600,height:940}}),errors=[];page.on('pageerror',e=>errors.push(e.message));await page.goto(address);
  await page.waitForFunction(()=>state&&leaseReady&&studioLayout.installed&&window.catarinaAnalogVU?.preferences);
  const top=await page.evaluate(()=>{
   const r=el=>{const b=el.getBoundingClientRect();return {left:b.left,right:b.right,top:b.top,bottom:b.bottom,width:b.width,height:b.height}};
   return {dock:document.getElementById('mainStereoVU').parentElement.id,position:window.catarinaAnalogVU.preferences().position,meters:document.querySelectorAll('#mainStereoVU .analog-vu').length,title:r($('pageTitle')),vu:r($('mainStereoVU')),timer:r($('timerCurrent').closest('.timer-card')),header:r(document.querySelector('.topbar'))};
  });
  assert.equal(top.dock,'vuTopbarDock');assert.equal(top.position,'topbar');assert.equal(top.meters,2);
  assert(top.vu.left>=top.title.right,'VU deve ficar à direita do título Estúdio');
  assert(top.vu.right+4<=top.timer.left,'VU não pode sobrepor o primeiro contador');
  assert(top.vu.top>=top.header.top&&top.vu.bottom<=top.header.bottom,'VU inteiro deve caber no cabeçalho');
  assert(top.vu.height<90,'VU deve ser compacto para o topo: '+top.vu.height);
  await page.evaluate(async()=>{await change('demo',{});await change('queue',{action:'clear'});const t=state.tracks.find(t=>t.kind==='bed')||state.tracks[0];await change('queue',{action:'add',trackIds:[t.id,t.id,'@PAUSA']})});
  await page.locator('#play').click();await page.waitForFunction(()=>engine.mode==='playing'&&$('queue').querySelector('.current-program-item'));
  await page.evaluate(()=>{
   const t=engine.active.track;
   state.played=Array.from({length:11},(_,i)=>({...t,trackId:t.id,entryId:'played-'+i,startedAt:new Date(Date.now()-(11-i)*60000).toISOString(),status:'fim'}));
   renderProgramQueue();scrollToProgram(true);
  });
  const focused=await page.evaluate(()=>{
   const b=$('queue'),item=b.querySelector('.current-program-item'),heading=b.querySelector('.played-heading'),r=b.getBoundingClientRect(),ir=item.getBoundingClientRect(),hr=heading.getBoundingClientRect();
   return {offset:ir.top-r.top,scrolled:b.scrollTop,headingAbove:hr.bottom<r.top,records:b.querySelectorAll('.played-item').length,upNext:!!b.querySelector('.next-highlight .up-next-label'),trailing:getComputedStyle(b,'::after').height};
  });
  assert(Math.abs(focused.offset-6)<11,'TOCANDO AGORA deve ficar no topo: '+JSON.stringify(focused));
  assert(focused.scrolled>50,'Histórico deve estar para cima da área visível');assert(focused.headingAbove,'Cabeçalho JÁ TOCOU deve ficar oculto acima');
  assert.equal(focused.records,11);assert(focused.upNext,'Próximo continua destacado');
  await page.evaluate(()=>$('queue').scrollTop=0);
  const history=await page.evaluate(()=>{const top=$('queue').getBoundingClientRect().top;return {heading:$('queue').querySelector('.played-heading').getBoundingClientRect().top-top,first:$('queue').querySelector('.played-item').getBoundingClientRect().top-top}});
  assert(history.heading>=-2&&history.heading<25,'Rolar para cima deve mostrar JÁ TOCOU');
  await page.locator('#backToCurrent').click();
  assert(Math.abs(await page.evaluate(()=>$('queue').querySelector('.current-program-item').getBoundingClientRect().top-$('queue').getBoundingClientRect().top)-6)<11);
  if(process.env.CATARINA_V42_SCREENSHOT){await page.evaluate(()=>window.scrollTo(0,0));await page.screenshot({path:process.env.CATARINA_V42_SCREENSHOT});}
  await page.locator('#queueCenterDelay').selectOption('3');
  await page.waitForTimeout(340);await page.locator('#queue').hover();await page.mouse.wheel(0,-600);await page.waitForFunction(()=>browsePlayed);
  await page.waitForTimeout(3500);await page.waitForFunction(()=>browsePlayed===false,{timeout:3000});
  assert(Math.abs(await page.evaluate(()=>$('queue').querySelector('.current-program-item').getBoundingClientRect().top-$('queue').getBoundingClientRect().top)-6)<11,'Temporizador deve retornar ao topo do atual');
  for(const width of [1280,1024,900]){
   await page.setViewportSize({width,height:900});await page.waitForTimeout(150);
   const fit=await page.evaluate(()=>({page:document.documentElement.scrollWidth,window:innerWidth,display:getComputedStyle($('mainStereoVU')).display,height:$('mainStereoVU').getBoundingClientRect().height}));
   assert(fit.page<=fit.window+1,`sem rolagem lateral (${width}): ${JSON.stringify(fit)}`);
   assert(fit.display!=='none'&&fit.height>30,`VU visível na barra superior (${width})`);
  }
  await page.evaluate(()=>{localStorage.setItem('catarina.vu.options.v40',JSON.stringify({position:'clock',model:'led',palette:'green',sensitivity:20,locked:false}));localStorage.removeItem('catarina.vu.options.v42')});
  await page.reload();await page.waitForFunction(()=>window.catarinaAnalogVU?.preferences&&state);
  const migration=await page.evaluate(()=>window.catarinaAnalogVU.preferences());
  assert.equal(migration.position,'topbar');assert.equal(migration.locked,true);
  assert.equal(migration.model,'led');assert.equal(migration.palette,'green');assert.equal(migration.sensitivity,20);
  assert.deepEqual(errors,[]);console.log('PASS v0.42 UI: VUs no cabeçalho e grade no topo, histórico oculto acessível ao subir, retorno automático e responsividade.');
 }finally{await browser?.close();proc?.kill();fs.rmSync(folder,{recursive:true,force:true})}
}
run().catch(e=>{console.error(e);process.exitCode=1});
