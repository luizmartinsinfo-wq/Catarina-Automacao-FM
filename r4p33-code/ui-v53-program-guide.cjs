'use strict';
const {chromium}=require('playwright'),{spawn}=require('node:child_process');
const fs=require('node:fs'),os=require('node:os'),path=require('node:path'),assert=require('node:assert/strict');

async function main(){
 const dir=fs.mkdtempSync(path.join(os.tmpdir(),'catarina-guide-v53-'));let server,browser;
 try{
  let output='';server=spawn(process.argv[2],['--no-browser','--port','18887','--data',path.join(dir,'dados')]);
  server.stdout.on('data',d=>output+=d);server.stderr.on('data',d=>output+=d);
  const url=await new Promise((resolve,reject)=>{
   const timer=setInterval(()=>{const m=output.match(/http:\/\/127[^\s]+/);if(m){clearInterval(timer);resolve(m[0])}},60);
   setTimeout(()=>{clearInterval(timer);reject(Error(output||'Servidor não iniciou'))},15000);
  });
  browser=await chromium.launch({executablePath:process.env.CATARINA_CHROME,headless:true,args:['--no-sandbox']});
  const page=await browser.newPage({viewport:{width:1550,height:960},locale:'pt-BR',timezoneId:'America/Sao_Paulo'});
  const errors=[];page.on('pageerror',e=>errors.push(e.message));
  await page.goto(url);await page.waitForFunction(()=>state&&leaseReady&&document.querySelector('#programGuidePanel'));
  assert.equal(await page.locator('.topbar .timer-card').count(),6);
  await page.evaluate(()=>showView('schedules'));
  await page.locator('#newProgramGuide').click();
  await page.locator('#programGuideName').fill('Chega Mais');
  await page.locator('#programGuideAt').fill('14:00');
  await page.locator('#programGuideForm button[type=submit]').click();
  await page.waitForFunction(()=>state.settings.programGuide?.[0]?.name==='Chega Mais');
  assert.match(await page.locator('#programGuideList').innerText(),/Chega Mais/);
  if(process.env.CATARINA_V53_SCHEDULES_SCREENSHOT){await page.locator('#programGuidePanel').scrollIntoViewIfNeeded();await page.screenshot({path:process.env.CATARINA_V53_SCHEDULES_SCREENSHOT})}
  await page.reload();await page.waitForFunction(()=>state?.settings?.programGuide?.[0]?.name==='Chega Mais');
  assert.match(await page.locator('#programGuideList').innerText(),/Chega Mais/);
  const result=await page.evaluate(()=>{
   const now=new Date(),scheduled=new Date(now.getTime()+60000);
   scheduled.setSeconds(0,0);
   const at=scheduled.toLocaleTimeString('pt-BR',{hour:'2-digit',minute:'2-digit'});
   state.settings.programGuide=[{id:'simulation',name:'Chega Mais',at,days:[scheduled.getDay()],enabled:true}];
   const iso=scheduled.toISOString();
   updateProgramGuideTimer({mode:'playing',automatic:true,active:null},{rows:[{entry:{blockKind:'musical',scheduledAt:iso},seconds:300,missing:0,blocked:false,manual:false}]});
   return {time:$('timerProgram').textContent,note:$('timerProgramNote').textContent,cardCount:document.querySelectorAll('.topbar .timer-card').length};
  });
  assert.match(result.time,/^\d\d:\d\d$/);assert.match(result.note,/Chega Mais · em/);assert.equal(result.cardCount,6);
  await page.evaluate(()=>showView('studio'));
  if(process.env.CATARINA_V53_SCREENSHOT){await page.evaluate(()=>scrollTo(0,0));await page.screenshot({path:process.env.CATARINA_V53_SCREENSHOT})}
  assert.deepEqual(errors,[]);
  console.log('PASS v53: cadastro semanal persistente, painel de 6 tempos, previsão baseada na fila, sem erros JS.');
 }finally{await browser?.close();server?.kill();fs.rmSync(dir,{recursive:true,force:true})}
}
main().catch(e=>{console.error(e);process.exitCode=1});
