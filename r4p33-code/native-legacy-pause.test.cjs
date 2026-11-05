const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');

async function main(){
 const records=[
  {index:0,title:'Primeiro',kind:'music',blockId:'b1',blockKind:'musical',playable:true,command:'M1'},
  {index:1,title:'PAUSA',kind:'pause',blockId:'b1',blockKind:'musical',playable:false,command:'@PAUSA'},
  {index:2,title:'Segundo',kind:'music',blockId:'b1',blockKind:'musical',playable:true,command:'M2'},
 ];
 const elements=new Map();
 const element=id=>{
  if(!elements.has(id))elements.set(id,{
   value:id==='nativeGradeDevice'?'1':id==='nativeGradeVolume'?'80':'0',
   checked:true,disabled:false,textContent:'',options:[],
   addEventListener(){},set innerHTML(html){
    this._html=html;this.options=Array.from(html.matchAll(/<option value="([^"]+)"/g),m=>({value:m[1]}));
    if(this.options.length)this.value=this.options[0].value;
   },get innerHTML(){return this._html||''},
  });
  return elements.get(id);
 };
 const panel={querySelector:()=>({append(){}})};
 const document={querySelector:s=>s==='.native-grade-rehearsal'?panel:null,createElement:()=>({className:'',innerHTML:''}),getElementById:element};
 let playing=false,session='',count=0,poll=null;
 const started=[];
 const api=async(path,body)=>{
  if(path==='native-legacy-grade')return {source:'mock',items:records};
  assert.equal(path,'native-grade-test');
  if(!body)return {playing,session,remainingSec:8,queuedCount:0,paused:false};
  if(body.action==='playlegacy'){
   playing=true;session='s'+(++count);started.push(body.legacyIndex);return {session};
  }
  if(body.action==='volume')return {ok:true};
  if(body.action==='stop'){playing=false;session='';return {ok:true}}
  throw Error('Unexpected action: '+body.action);
 };
 const context={document,window:{},api,state:{settings:{transitions:{music:{crossfade:0}}}},
  setInterval:fn=>{poll=fn;return 1},clearInterval:()=>{poll=null}};
 vm.runInNewContext(fs.readFileSync('web/native-legacy-grade.js','utf8'),context);
 const lab=context.window.catarinaNativeRehearsal;
 await lab.refresh();
 element('nativeLegacyBlock').value='0';
 await lab.startFull();
 assert.deepEqual(started,[0]);
 playing=false;session='';await poll();
 assert.equal(lab.hasHold(),true);
 assert.match(element('nativeLegacyFullResult').textContent,/AGUARDANDO PLAY/);
 await lab.resumeFullHold();
 assert.deepEqual(started,[0,2]);
 assert.equal(lab.hasHold(),false);
 console.log('PASS: older saved grade resumes after scheduled @PAUSA.');
}
main().catch(e=>{console.error(e);process.exitCode=1});
