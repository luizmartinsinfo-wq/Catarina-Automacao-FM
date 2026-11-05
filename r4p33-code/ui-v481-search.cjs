'use strict';
const {chromium}=require('playwright');
const {spawn}=require('node:child_process');
const fs=require('node:fs');
const os=require('node:os');
const path=require('node:path');
const assert=require('node:assert/strict');

async function main(){
 const dir=fs.mkdtempSync(path.join(os.tmpdir(),'catarina-v481-search-'));
 const roots=['Sertanejo','Rock'].map(name=>path.join(dir,name));
 const nested=path.join(roots[0],'Anos 90');
 fs.mkdirSync(nested,{recursive:true});fs.mkdirSync(roots[1],{recursive:true});
 fs.writeFileSync(path.join(nested,'MUSICA-SAUDADE.mp3'),'');
 fs.writeFileSync(path.join(roots[1],'MUSICA-RECORDACAO.mp3'),'');
 fs.writeFileSync(path.join(roots[1],'DOCUMENTO-SAUDADE.txt'),'');
 let processApp,browser;
 try{
  let output='';processApp=spawn(process.argv[2],['--no-browser','--port','18881','--data',path.join(dir,'data')]);
  processApp.stdout.on('data',d=>output+=d);processApp.stderr.on('data',d=>output+=d);
  const address=await new Promise((resolve,reject)=>{
   const poll=setInterval(()=>{const matched=output.match(/http:\/\/127[^\s]+/);if(matched){clearInterval(poll);resolve(matched[0])}},60);
   setTimeout(()=>{clearInterval(poll);reject(Error(output||'servidor não iniciou'))},15000);
  });
  browser=await chromium.launch({headless:true,executablePath:process.env.CATARINA_CHROME,args:['--no-sandbox']});
  const page=await browser.newPage({viewport:{width:1600,height:1050},locale:'pt-BR'});
  const errors=[];page.on('pageerror',e=>errors.push(e.message));
  await page.goto(address);await page.waitForFunction(()=>state&&leaseReady);
  await page.evaluate(async roots=>{
   for(const name of ['Sertanejo','Rock'])await api('files/root',{path:roots[name==='Sertanejo'?0:1],name,kind:'music'});
   await refresh();await browseFolder('');
  },roots);
  await page.locator('#explorerSearch').fill('MUSICA');
  await page.waitForFunction(()=>!explorer.searchPending&&visibleFiles().length===2);
  let results=await page.evaluate(()=>({paths:visibleFiles().map(f=>f.path),scope:explorer.path,roots:explorer.searchRoots}));
  assert.equal(results.scope,'');assert(results.roots>=2);assert.equal(results.paths.length,2);
  await page.evaluate(async dir=>await browseFolder(dir),roots[0]);
  await page.locator('#explorerSearch').fill('MUSICA');
  await page.waitForFunction(()=>!explorer.searchPending&&visibleFiles().length===1);
  results=await page.evaluate(()=>({paths:visibleFiles().map(f=>f.path),scope:explorer.path}));
  assert.equal(results.scope,roots[0]);assert(results.paths[0].includes('SAUDADE.mp3'));
  await page.locator('#explorerSearch').fill('DOCUMENTO');
  await page.waitForFunction(()=>!explorer.searchPending);
  assert.equal(await page.evaluate(()=>visibleFiles().length),0);
  assert.deepEqual(errors,[]);
  if(process.env.CATARINA_V481_SCREENSHOT){await page.evaluate(async()=>{await browseFolder('');$('explorerSearch').value='MUSICA';scheduleExplorerSearch()});await page.waitForFunction(()=>!explorer.searchPending&&visibleFiles().length===2);await page.screenshot({path:process.env.CATARINA_V481_SCREENSHOT});}
  console.log('PASS v0.48.1: busca geral em múltiplas pastas, subpastas, filtro local e somente áudios.');
 }finally{await browser?.close();processApp?.kill();fs.rmSync(dir,{recursive:true,force:true})}
}
main().catch(error=>{console.error(error);process.exitCode=1});
