'use strict';
const {chromium}=require('playwright'),{spawn}=require('node:child_process');
const fs=require('node:fs'),os=require('node:os'),path=require('node:path'),assert=require('node:assert/strict');
async function main(){
 const folder=fs.mkdtempSync(path.join(os.tmpdir(),'catarina-v47-')),grade=path.join(folder,'GRADE');
 fs.mkdirSync(grade);
 fs.writeFileSync(path.join(grade,'TERCA.txt'),'11:00 HC, VHT\n');
 fs.writeFileSync(path.join(grade,'QUARTA.txt'),'14:00 HC, VHT\n14:30 HC, MUSICA\n');
 fs.writeFileSync(path.join(grade,'QUINTA.txt'),'08:00 HC\n');
 let proc,browser;
 try{
  let output='';proc=spawn(process.argv[2],['--no-browser','--port','18847','--data',folder]);
  proc.stdout.on('data',d=>output+=d);proc.stderr.on('data',d=>output+=d);
  const address=await new Promise((resolve,reject)=>{
   const poll=setInterval(()=>{const result=output.match(/http:\/\/127[^\s]+/);if(result){clearInterval(poll);resolve(result[0])}},70);
   setTimeout(()=>{clearInterval(poll);reject(new Error(output||'Servidor não iniciou'))},12000).unref();
  });
  browser=await chromium.launch({headless:true,executablePath:process.env.CATARINA_CHROME,args:['--no-sandbox','--autoplay-policy=no-user-gesture-required']});
  const page=await browser.newPage({viewport:{width:Number(process.env.CATARINA_V47_WIDTH)||1600,height:Number(process.env.CATARINA_V47_HEIGHT)||1020},locale:'pt-BR',timezoneId:'America/Sao_Paulo'}),errors=[];
  page.on('pageerror',e=>errors.push(e.message));await page.goto(address);
  await page.waitForFunction(()=>state&&leaseReady&&window.catarinaStudioMenu&&window.catarinaLiveWave);

  // Navegação principal vira pop-up, e a área de trabalho passa a ocupar a tela inteira.
  const layout=await page.evaluate(()=>({sidebar:getComputedStyle(document.querySelector('.sidebar')).display,margin:getComputedStyle(document.querySelector('.workspace')).marginLeft,x:document.querySelector('.workspace').getBoundingClientRect().left,moved:document.querySelector('.sidebar').contains(document.getElementById('textPlanLive'))}));
  assert.equal(layout.sidebar,'none');assert.equal(layout.margin,'0px');assert.equal(layout.x,0);assert(layout.moved,'status TXT está dentro do pop-up');
  const deckPosition=await page.evaluate(()=>{
   const rect=sel=>document.querySelector(sel).getBoundingClientRect();
   const p=rect('.playout-panel'),head=rect('.playout-panel .panel-head'),a=rect('#deckA'),b=rect('#deckB'),now=rect('.playout-panel .now-block');
   return {deckTop:a.top,playerTop:p.top,deckLeft:a.left,playerLeft:p.left,playerWidth:p.width,deckBottom:Math.max(a.bottom,b.bottom),nowTop:now.top,deckCenter:(a.left+b.right)/2,playerCenter:(p.left+p.right)/2,sameRow:Math.abs(a.top-b.top)<3};
  });
  assert(Math.abs(deckPosition.deckTop-deckPosition.playerTop-8)<4,'Decks 8px abaixo da borda, sem cortar: '+JSON.stringify(deckPosition));
  assert(Math.abs((deckPosition.deckLeft-deckPosition.playerLeft)/deckPosition.playerWidth-.345)<.015,'Decks na coluna marcada à mão: '+JSON.stringify(deckPosition));
  assert(deckPosition.deckBottom<=deckPosition.nowTop+3,'Decks antes do título do áudio: '+JSON.stringify(deckPosition));
  assert(deckPosition.sameRow&&Math.abs(deckPosition.deckCenter-deckPosition.playerCenter)<deckPosition.playerWidth*.04,'Decks lado a lado, mais centralizados: '+JSON.stringify(deckPosition));
  const restored=await page.evaluate(()=>{
   const canvas=document.querySelector('.studio-canvas'),panel=document.querySelector('.playout-panel'),play=document.querySelector('#play');
   const before=play.getBoundingClientRect();canvas.classList.add('layout-custom');
   const grid=getComputedStyle(panel.querySelector('.module-body')).gridTemplateAreas;
   const pc=play.getBoundingClientRect(),p=panel.getBoundingClientRect();
   const b=panel.querySelector('#deckA').getBoundingClientRect();
   canvas.classList.remove('layout-custom');
   return {grid,controlLeft:pc.left,panelLeft:p.left,deckTop:b.top,panelTop:p.top,controlOriginalX:before.x};
  });
  assert.match(restored.grid,/controls/,'modo personalizado deve ter uma area para os botoes Iniciar/Proximo/Parar: '+JSON.stringify(restored));
  assert(restored.controlLeft<restored.panelLeft+150,'botao Iniciar nao deve ser movido para a direita: '+JSON.stringify(restored));
  const centerMoved=await page.evaluate(()=>{
   const h=document.querySelector('.queue-panel .queue-head-actions'),center=document.querySelector('.queue-center-controls'),pause=document.getElementById('queueQuickPause');
   const r=e=>e.getBoundingClientRect();
   return {inHeader:center.parentElement===h,beforePause:r(center).left<r(pause).left,sameRow:Math.abs(r(center).top-r(pause).top)<18,footerVisible:getComputedStyle(document.querySelector('.queue-footer')).display};
  });
  assert(centerMoved.inHeader&&centerMoved.beforePause&&centerMoved.sameRow,'Centralizar e Retomar em junto da PAUSA: '+JSON.stringify(centerMoved));
  assert.equal(centerMoved.footerVisible,'none','rodape sem controles desnecessarios');
  await page.locator('#studioMenuToggle').click();
  await page.waitForFunction(()=>currentView==='settings'&&window.catarinaStudioMenu.active==='settings');
  assert.equal(await page.locator('.sidebar').isVisible(),true);
  assert.equal(await page.locator('#view-settings').isVisible(),true);
  const positions=await page.evaluate(()=>({nav:document.querySelector('.studio-menu-navpane').getBoundingClientRect().right,content:document.querySelector('.studio-menu-content').getBoundingClientRect().left}));
  assert(positions.content>=positions.nav-2,'navegação e conteúdo aparecem lado a lado');
  await page.locator('.sidebar .nav[data-view="library"]').click();
  await page.waitForFunction(()=>currentView==='library'&&window.catarinaStudioMenu.active==='library');
  assert.equal(await page.locator('.sidebar').isVisible(),true,'o menu não fecha ao navegar');
  assert.equal(await page.locator('#view-library').isVisible(),true);
  assert.equal(await page.locator('#studioMenuContentBody > #view-library').count(),1,'conteúdo original abre ao lado');
  await page.locator('.sidebar .nav[data-view="schedules"]').click();
  await page.waitForFunction(()=>currentView==='schedules'&&window.catarinaStudioMenu.active==='schedules');
  assert.equal(await page.locator('#view-schedules').isVisible(),true);
  if(process.env.CATARINA_V47_MODAL_SCREENSHOT)await page.screenshot({path:process.env.CATARINA_V47_MODAL_SCREENSHOT});
  await page.locator('.sidebar .nav[data-view="voices"]').click();
  await page.waitForFunction(()=>currentView==='voices');
  await page.locator('#studioMenuBack').click();
  await page.waitForFunction(()=>currentView==='schedules');
  await page.locator('#studioMenuForward').click();
  await page.waitForFunction(()=>currentView==='voices');
  await page.locator('#studioMenuClose').click();
  await page.waitForFunction(()=>currentView==='studio'&&!document.body.classList.contains('studio-menu-open'));
  assert.equal(await page.locator('#view-voices').isVisible(),false);
  assert.equal(await page.locator('#view-studio').isVisible(),true);
  assert.equal(await page.locator('.workspace main > #view-schedules').count(),1,'seções devolvidas ao lugar original');
  await page.locator('#studioMenuToggle').click();
  await page.locator('.sidebar .nav[data-view="studio"]').click();
  await page.waitForFunction(()=>currentView==='studio'&&!document.body.classList.contains('studio-menu-open'));

  // Consulta desativada mantém a posição de rolagem até o operador centralizar.
  assert.equal(await page.locator('#queueCenterDelay option[value="-1"]').count(),1);
  await page.locator('#queueCenterDelay').selectOption('-1');
  assert.equal(await page.evaluate(()=>queueCenterDelay()),-1);

  await page.evaluate(async folder=>{
   await change('demo',{});
   await change('settings',{...state.settings,textPlanEnabled:true,textPlanPath:folder,planHours:48});
   await refreshPlanWindow();
  },grade);
  const future=await page.evaluate(()=>({blocks:txtPlanWindow.blocks.map(b=>({at:b.at,source:b.source,codes:b.codes})),music:state.tracks.find(t=>t.kind==='music'&&t.code)}));
  assert(future.music,'demo sem música cadastrada');
  const index=future.blocks.findIndex(b=>b.codes[0]==='HC'&&new Date(b.at).getHours()===14&&new Date(b.at).getDate()===28);
  assert(index>=0,'quarta-feira, 28, às 14:00 disponível após 48h: '+JSON.stringify(future.blocks));
  await page.locator(`.planned-code-row[data-plan-row="${index}"][data-plan-position="0"] .queue-plan-select`).click();
  assert.match(await page.locator('#queueInsertionLabel').textContent(),/TXT GRADE.*INSERIR APÓS: HC/);
  assert.equal(await page.locator('.queue-plan-selected').count(),1);
  await page.evaluate(async id=>await insertQueueReferences([id]),future.music.id);
  const saved=fs.readFileSync(path.join(grade,'QUARTA.txt'),'utf8');
  assert(saved.includes('14:00 HC, '+future.music.code+', VHT'),'inserção na quarta-feira exatamente após HC: '+saved);
  const backups=fs.readdirSync(grade).filter(n=>n.startsWith('QUARTA.txt.backup-'));
  assert(backups.length>0,'TXT original tem backup');
  assert.equal(await page.evaluate(()=>queueCenterDelay()),-1,'edição não reativa a centralização');

  // A onda usa os picos do áudio real e não altera as saídas de reprodução.
  await page.locator('#play').click();
  await page.waitForFunction(()=>engine.active?.track&&window.catarinaLiveWave.state==='ready',{timeout:18000});
  const waveform=await page.evaluate(()=>({count:window.catarinaLiveWave.peaks?.length,ready:document.querySelector('.playout-panel').classList.contains('wave-ready'),canvas:window.catarinaLiveWave.canvas.width,mode:engine.mode}));
  assert(waveform.count>=1000&&waveform.ready&&waveform.canvas>500,'forma de onda real: '+JSON.stringify(waveform));
  const queueBounds=await page.evaluate(()=>{
   const q=document.querySelector('.queue-panel'),head=q.querySelector('.panel-head'),title=head.querySelector('h2');
   const rect=e=>e.getBoundingClientRect();
   return {queueLeft:rect(q).left,titleLeft:rect(title).left,queueWidth:rect(q).width,headerScrollWidth:head.scrollWidth,headerClientWidth:head.clientWidth};
  });
  assert(queueBounds.titleLeft>=queueBounds.queueLeft-2,'titulo da grade nao pode ser cortado: '+JSON.stringify(queueBounds));
  assert(queueBounds.headerScrollWidth<=queueBounds.headerClientWidth+3,'cabecalho da grade sem rolagem horizontal: '+JSON.stringify(queueBounds));
  if(process.env.CATARINA_V47_SCREENSHOT){await page.evaluate(()=>window.scrollTo({top:0,behavior:'instant'}));await page.screenshot({path:process.env.CATARINA_V47_SCREENSHOT});}
  for(const width of [1440,1366,1280,1024]){
   await page.setViewportSize({width,height:900});
   const bounds=await page.evaluate(()=>({topbar:document.querySelector('.topbar').getBoundingClientRect().right,clock:document.querySelector('.top-right').getBoundingClientRect().right,scroll:document.documentElement.scrollWidth,inner:window.innerWidth}));
   if(bounds.clock>width+3||bounds.scroll>width+3)console.log('AVISO: largura '+width+' px: '+JSON.stringify(bounds));
  }
  await page.locator('#stop').click();
  assert.deepEqual(errors,[],'Erros JavaScript');
  console.log('PASS v0.47.5: decks sem corte, Centralizar/Retomar em ao lado da PAUSA, transporte original, TXT e forma de onda.');
 }finally{await browser?.close();proc?.kill();fs.rmSync(folder,{recursive:true,force:true})}
}
main().catch(e=>{console.error(e);process.exitCode=1});
