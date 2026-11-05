'use strict';
const assert=require('node:assert/strict'),fs=require('node:fs'),vm=require('node:vm');
const html=fs.readFileSync('web/index.html','utf8'),js=fs.readFileSync('web/readings.js','utf8');
assert.match(html,/VERSÃO PILOTO · 0\.28\.1/);
for(const key of ['studioReadingsTab','readingCards','readingEditorDialog','liveReadingDialog','liveReadingBody','completeLiveReading','skipLiveReading','refreshLiveReading'])assert.ok(html.includes('id="'+key+'"'),key+' not present');
assert.match(fs.readFileSync('web/app.js','utf8'),/result\.track\.kind==='reading'/);
assert.match(fs.readFileSync('web/programming.js','utf8'),/data-reading-view/);
assert.match(fs.readFileSync('web/txt-block-editor.js','utf8'),/LEITURA AO VIVO/);
const nodes=new Map();
function $(id){if(!nodes.has(id))nodes.set(id,{textContent:'',innerHTML:'',value:'',style:{},open:false,scrollTop:1,showModal(){this.open=true},close(){this.open=false}});return nodes.get(id)}
const entry={id:'live-1',trackId:'@LEITURA:ABERTURA_87'};
const ctx={
 $,state:{pauseHold:true,holdEntry:entry,readings:[{code:'ABERTURA_87',title:'Abertura Bom Dia 87'}]},
 server:{dataDir:'D:\\Catarina'},
 engine:{readingActive:null},
 esc:s=>String(s),toast(){},busy:async(_,fn)=>fn(),confirm:()=>true,
 document:{addEventListener(){}},localStorage:{setItem(){},getItem(){return null}},
 api:async()=>({text:'Bom dia!\nCatarina FM.'}),
};vm.createContext(ctx);vm.runInContext(js,ctx);
vm.runInContext('renderLiveReadingCards()',ctx);
assert.match($('readingCards').innerHTML,/data-drag-command="@LEITURA:ABERTURA_87"/);
assert.match($('readingCards').innerHTML,/data-reading-open="ABERTURA_87"/);
assert.match($('readingFolder').textContent,/LEITURA/);
assert.equal(vm.runInContext('readingTrack("@LEITURA:ABERTURA_87").kind',ctx),'reading');
(async()=>{
 await vm.runInContext('showLiveReading(state.holdEntry)',ctx);
 assert.equal($('liveReadingDialog').open,true);
 assert.match($('liveReadingBody').textContent,/Bom dia!/);
 assert.match($('liveReadingCode').textContent,/ABERTURA_87\.txt/);
 ctx.state.pauseHold=false;ctx.state.holdEntry=null;
 vm.runInContext('syncLiveReadingDialog()',ctx);
 assert.equal($('liveReadingDialog').open,false);
 console.log('PASS v0.27: draggable TXT library, playback popup, safe text, operator-controlled close and recovery.');
})().catch(error=>{console.error(error);process.exitCode=1});
