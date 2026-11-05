'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');

(async()=>{
 const source=fs.readFileSync('web/explorer.js','utf8');
 const helpersStart=source.indexOf('function explorerCanDoubleBack(');
 const helpersEnd=source.indexOf('const EXPLORER_GROUPS=',helpersStart);
 const eventStart=source.indexOf("document.addEventListener('dblclick',");
 const eventEnd=source.indexOf("document.addEventListener('input',",eventStart);
 assert.ok(helpersStart>0&&helpersEnd>helpersStart&&eventStart>0&&eventEnd>eventStart);

 const callbacks={};const navigations=[];const inserted=[];
 const files=[
  {path:'C:\\Radio\\Vinhetas\\A.mp3',directory:false},
  {path:'C:\\Radio\\Vinhetas\\Subpasta',directory:true},
 ];
 const context=vm.createContext({
  document:{addEventListener:(name,callback)=>callbacks[name]=callback},
  browseFolder:async(path,history)=>{navigations.push({path,history})},
  visibleFiles:()=>files,
  addExplorerSelection:async(preview,paths)=>{inserted.push({preview,paths})},
  toast(message){throw new Error(message)},
 });
 vm.runInContext("const explorer={path:'C:\\\\Radio\\\\Vinhetas',parent:'C:\\\\Radio',back:[''],computerMode:false,loading:false};",context);
 vm.runInContext(source.slice(helpersStart,helpersEnd),context);
 vm.runInContext(source.slice(eventStart,eventEnd),context);
 const event=(file=null,section=false)=>({
  prevented:false,
  preventDefault(){this.prevented=true},
  target:{closest(selector){
   if(selector==='#explorerItems')return {};
   if(selector==='[data-file]')return file?{dataset:{file}}:null;
   if(selector==='.explorer-root-section')return section?{}:null;
   return null;
  }},
 });

 await callbacks.dblclick(event());
 assert.deepEqual(navigations,[{path:'',history:'back'}],'2 cliques no espaço vazio voltam para a pasta anterior');
 assert.equal(inserted.length,0);
 navigations.length=0;
 await callbacks.dblclick(event(files[0].path));
 assert.equal(navigations.length,0,'2 cliques sobre áudio não voltam');
 assert.equal(inserted.length,1,'2 cliques sobre áudio inserem na grade');
 assert.equal(inserted[0].preview,false);
 assert.equal(inserted[0].paths[0],files[0].path);
 inserted.length=0;
 await callbacks.dblclick(event(files[1].path));
 assert.equal(navigations[0].path,files[1].path,'2 cliques sobre subpasta abrem a pasta');
 navigations.length=0;
 await callbacks.dblclick(event(null,true));
 assert.equal(navigations.length,0,'cabeçalho de grupo não navega');
 vm.runInContext("explorer.back=[];explorer.path='C:\\\\Radio\\\\Vinhetas';",context);
 await callbacks.dblclick(event());
 assert.equal(navigations[0].path,'C:\\Radio','sem histórico, volta um nível');
 navigations.length=0;
 vm.runInContext("explorer.path='';explorer.computerMode=false",context);
 await callbacks.dblclick(event());
 assert.equal(navigations.length,0,'na raiz não tenta navegar para fora');

 assert.match(source,/↶ 2 cliques no vazio: voltar/,'lembrete visual aparece na navegação');
 assert.match(fs.readFileSync('web/explorer-compact.css','utf8'),/explorer-double-back-hint/,'lembrete tem estilo visível');
 console.log('OK: 2 cliques no vazio voltam; duplo clique de arquivo e pasta preservado.');
})().catch(error=>{console.error(error);process.exitCode=1});
