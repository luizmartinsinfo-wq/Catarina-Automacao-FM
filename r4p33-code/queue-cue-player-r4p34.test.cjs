'use strict';
const test=require('node:test'),assert=require('node:assert/strict');
const fs=require('node:fs'),path=require('node:path'),vm=require('node:vm');
const script=fs.readFileSync(path.join(__dirname,'web/queue-cue-player-r4p34.js'),'utf8');
const css=fs.readFileSync(path.join(__dirname,'web/queue-cue-player-r4p34.css'),'utf8');
const html=fs.readFileSync(path.join(__dirname,'web/index.html'),'utf8');

function lab(savedChorus={start:46,length:21}){
 const handlers={};const nodes={};
 for(const id of ['queueCuePlay','queueCueChorus','queueCueStop','queueCueSeek','queueCueTime','queueCueTitle']){
  nodes[id]={id,value:'0',disabled:false,innerHTML:'',textContent:'',listeners:{},
   addEventListener(type,fn){this.listeners[type]=fn},setAttribute(){}};
 }
 const track={id:'M001',kind:'music',path:'D:\\radio\\musica.mp3',title:'Uma música',
  artist:'Artista',duration:190,chorus:savedChorus,edit:{gain:1}};
 const state={previewTrack:null,preview:null,previewSegment:{start:0,end:190},calls:[]};
 const engine={
  get previewTrack(){return state.previewTrack},set previewTrack(t){state.previewTrack=t},
  get preview(){return state.preview},set preview(v){state.preview=v},
  get previewSegment(){return state.previewSegment},
  async playPreview(id,override){
   state.calls.push({id,override});
   state.previewTrack={...track,...override};
   state.preview={currentTime:override?.edit?.in||0,duration:190,paused:false};
   state.previewSegment={start:override?.edit?.in||0,end:override?.edit?.out||190};
  },
  stopPreview(){state.previewTrack=null;state.preview=null},
 };
 const bar={classList:{add(){},toggle(){}},setAttribute(){},set innerHTML(html){this.markup=html}};
 const queue={before(target){assert.equal(target,bar);this.moved=true}};
 const document={getElementById:id=>id==='queue'?queue:nodes[id],
  querySelector:selector=>selector==='.queue-cue-bar'?bar:null,
  addEventListener:(type,cb)=>{handlers[type]=cb}};
 const context=vm.createContext({
  document,window:{addEventListener(){}},setInterval:()=>1,
  selectedPlanInfo:()=>null,selectedEntry:()=>({trackId:'M001'}),entryTrack:()=>track,
  track:id=>id==='M001'?track:null,
  engine,busy:(_button,fn)=>fn(),toast:message=>state.calls.push({message}),
 });
 vm.runInContext(script,context,{filename:'queue-cue-player-r4p34.js'});
 return {nodes,handlers,state,queue,bar,engine,click:async id=>handlers.click({target:{closest:()=>nodes[id]}})};
}

test('player compacto reutiliza a barra CUE acima da grade sem alterar o AR',()=>{
 const p=lab();
 assert.equal(p.queue.moved,true);
 for(const control of ['queueCuePlay','queueCueChorus','queueCueStop','queueCueSeek']){
  assert.match(p.bar.markup,new RegExp('id="'+control+'"'));
 }
 assert.match(html,/queue-cue-player-r4p34\.js/);
 assert.match(html,/queue-cue-player-r4p34\.css/);
 assert.match(css,/#queueCuePlay/);
 assert.match(css,/#queueCueChorus/);
 assert.match(css,/#queueCueStop/);
 assert.doesNotMatch(script,/engine\.(?:playOverlay|playPause|hardAdvance|nativeStop)/);
});

test('Play ouve o áudio e segundo Play abre só o refrão cadastrado na saída cue',async()=>{
 const p=lab({start:46,length:21});
 await p.click('queueCuePlay');
 await p.click('queueCueChorus');
 assert.equal(p.state.calls.length,2);
 assert.equal(p.state.calls[0].id,'M001');
 assert.equal(p.state.calls[0].override,undefined);
 assert.equal(p.state.calls[1].id,'M001');
 assert.equal(p.state.calls[1].override.edit.in,46);
 assert.equal(p.state.calls[1].override.edit.out,67);
 assert.equal(p.state.calls[1].override.isChorus,true);
});

test('sem refrão marcado o segundo Play fica desativado, mas o áudio inteiro funciona',async()=>{
 const p=lab(null);
 assert.equal(p.nodes.queueCueChorus.disabled,true);
 assert.equal(p.nodes.queueCuePlay.disabled,false);
 await p.click('queueCuePlay');
 assert.equal(p.state.calls.length,1);
});

test('corredor do áudio avança e volta somente o CUE com limite no trecho',async()=>{
 const p=lab();
 await p.click('queueCueChorus');
 const s=p.nodes.queueCueSeek;
 assert.equal(Number(s.min),46);
 assert.equal(Number(s.max),67);
 s.value='58';
 s.listeners.input();
 assert.equal(p.state.preview.currentTime,58);
 s.value='140';
 s.listeners.input();
 assert.ok(p.state.preview.currentTime<=67);
});

test('Stop continua atendido pelo listener pré-existente da pré-escuta',()=>{
 const source=fs.readFileSync(path.join(__dirname,'web/queue-cue.js'),'utf8');
 assert.match(source,/if\(b\.id==='queueCueStop'\)\{engine\.stopPreview\(\);return\}/);
});
