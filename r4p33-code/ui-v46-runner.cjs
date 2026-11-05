'use strict';
const {chromium}=require('playwright');
const {spawn}=require('node:child_process');
const fs=require('node:fs'),os=require('node:os'),path=require('node:path'),assert=require('node:assert/strict');
async function main(){
 const folder=fs.mkdtempSync(path.join(os.tmpdir(),'catarina-v46-'));let proc,browser;
 try{
  let output='';proc=spawn(process.argv[2],['--no-browser','--port','18846','--data',folder]);
  proc.stdout.on('data',data=>output+=data);proc.stderr.on('data',data=>output+=data);
  const address=await new Promise((resolve,reject)=>{
   const poll=setInterval(()=>{const hit=output.match(/http:\/\/127[^\s]+/);if(hit){clearInterval(poll);resolve(hit[0])}},60);
   setTimeout(()=>{clearInterval(poll);reject(new Error(output||'Servidor não iniciou'))},12000).unref();
  });
  browser=await chromium.launch({headless:true,executablePath:process.env.CATARINA_CHROME,args:['--no-sandbox','--autoplay-policy=no-user-gesture-required']});
  const page=await browser.newPage({viewport:{width:1500,height:1000},locale:'pt-BR',timezoneId:'America/Sao_Paulo'}),errors=[];
  page.on('pageerror',error=>errors.push(error.message));await page.goto(address);
  await page.waitForFunction(()=>state&&leaseReady&&window.catarinaQueueCalendar);
  assert.equal(await page.locator('#queueCalendarOpen').count(),1);
  assert.deepEqual(await page.locator('#studioPlanHours option').evaluateAll(options=>options.slice(-2).map(item=>item.value)),['48','72']);
  assert.deepEqual(await page.locator('#textPlanHours option').evaluateAll(options=>options.slice(-2).map(item=>item.value)),['48','72']);
  await page.evaluate(async()=>await change('demo',{}));
  const demo=await page.evaluate(()=>{
   const music=state.tracks.find(t=>t.kind==='music');if(!music)throw new Error('Acervo demo sem música');
   const tomorrow=new Date();tomorrow.setDate(tomorrow.getDate()+1);tomorrow.setHours(14,0,0,0);
   const later=new Date(tomorrow);later.setMinutes(30);
   const block=(date,code)=>({source:'GRADE',kind:'musical',at:date.toISOString(),file:'GRADE/QUARTA.txt',trackIds:[music.id],chosenTrackIds:[music.id],codes:[code],hardStart:false});
   state.settings.textPlanEnabled=true;
   txtPlanWindow={...txtPlanWindow,hours:48,blocks:[block(tomorrow,'MUSICA'),block(later,'VHT')]};
   renderProgramQueue();
   return {day:[tomorrow.getFullYear(),String(tomorrow.getMonth()+1).padStart(2,'0'),String(tomorrow.getDate()).padStart(2,'0')].join('-'),at:tomorrow.toISOString()};
  });
  await page.locator('#queueCalendarOpen').click();
  assert.equal(await page.locator('#queueCalendarPopover').isVisible(),true);
  await page.locator('#queueCalendarDate').fill(demo.day);
  await page.locator('#queueCalendarTime').fill('14:00');
  if(process.env.CATARINA_V46_POPOVER_SHOT)await page.screenshot({path:process.env.CATARINA_V46_POPOVER_SHOT});
  await page.locator('#queueCalendarForm button[type="submit"]').click();
  assert.equal(await page.locator('#queueCalendarPopover').isVisible(),false);
  assert.equal(await page.locator('#queueCalendarReturn').isVisible(),true);
  const after=await page.evaluate(()=>({inspect:queueCalendarInspecting,highlight:document.querySelectorAll('#queue .queue-calendar-hit').length,playing:engine.mode,top:document.querySelector('.queue-calendar-hit').getBoundingClientRect().top,viewportTop:document.getElementById('queue').getBoundingClientRect().top}));
  assert(after.inspect,'consulta deve permanecer ativada');
  assert.equal(after.highlight,1,'seleção futura destacada');
  assert(Math.abs(after.top-after.viewportTop)<30,'bloco buscado próximo ao topo da grade: '+JSON.stringify(after));
  const beforeRefresh=await page.locator('#queue .queue-calendar-hit').count();
  await page.evaluate(()=>{renderProgramQueue();queueLastUserBrowse=Date.now()-30000;followProgramPosition(engine)});
  assert.equal(await page.locator('#queue .queue-calendar-hit').count(),beforeRefresh,'marca deve sobreviver à atualização da grade');
  assert.equal(await page.evaluate(()=>queueCalendarInspecting),true,'não pode voltar ao ar automaticamente');
  await page.locator('#queueCalendarOpen').click();
  const missing=await page.evaluate(()=>{const date=new Date();date.setDate(date.getDate()+5);return [date.getFullYear(),String(date.getMonth()+1).padStart(2,'0'),String(date.getDate()).padStart(2,'0')].join('-')});
  await page.locator('#queueCalendarDate').fill(missing);
  await page.locator('#queueCalendarTime').fill('14:00');
  await page.locator('#queueCalendarForm button[type="submit"]').click();
  assert.equal(await page.locator('#queueCalendarPopover').isVisible(),true,'horário não carregado mantém janela aberta');
  assert.match(await page.locator('#queueCalendarStatus').textContent(),/Nenhum bloco dessa data está carregado/);
  await page.locator('#queueCalendarClose').click();
  await page.locator('#queueCalendarReturn').click();
  assert.equal(await page.evaluate(()=>queueCalendarInspecting),false);
  assert.equal(await page.locator('#queueCalendarReturn').isVisible(),false);
  assert.equal(await page.locator('#queue .queue-calendar-hit').count(),0);
  if(process.env.CATARINA_V46_SCREENSHOT)await page.screenshot({path:process.env.CATARINA_V46_SCREENSHOT});
  assert.deepEqual(errors,[],'erros JavaScript');
  console.log('PASS v0.46: calendário data/hora, 48/72 horas, salto na grade, busca vazia e retorno ao ar.');
 }finally{await browser?.close();proc?.kill();fs.rmSync(folder,{recursive:true,force:true})}
}
main().catch(error=>{console.error(error);process.exitCode=1});
