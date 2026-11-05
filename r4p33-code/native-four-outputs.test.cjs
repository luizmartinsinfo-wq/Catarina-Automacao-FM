const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const vm=require('node:vm');

function setup(cartOptions={}){
 const calls=[],fallback=[],duckStates=[],nodes=new Map();
 const element=id=>{
  if(!nodes.has(id))nodes.set(id,{id,value:'',innerHTML:'',textContent:'',listeners:{},addEventListener(type,fn){this.listeners[type]=fn},prepend(){},after(){},querySelector(){return null}});
  return nodes.get(id);
 };
 const settings={wasapiButtonsDevice:'usb-buttons',wasapiCueDevice:'usb-headphones',wasapiAuxDevice:'usb-aux',buttonsEngine:'wasapi',cueEngine:'wasapi',auxEngine:'wasapi',buttonsVolume:0.67,cueVolume:0.52,auxVolume:0.79};
 const tracks={song:{id:'song',title:'Canção',kind:'music',path:'C:\\radio\\song.mp3'},edited:{id:'edited',title:'Editada',kind:'music',path:'C:\\radio\\edited.wav',edit:{in:5,out:30,gain:0.7}}};
 const state={settings};
 const engine={mode:'playing',active:{track:tracks.song},overlayTrack:null,overlayCart:null,previewTrack:null,cartAutoGeneration:0,cartAutoHops:0,
  playOverlay:async(...args)=>{fallback.push(['cart',...args])},stopOverlay:()=>{},
  playPreview:async(...args)=>{fallback.push(['cue',...args])},stopPreview:()=>{},
  duck(){duckStates.push(!!this.overlayTrack)},updateUI(){},event:async()=>{}};
 const ctx={engine,state,structuredClone,performance:{now:()=>1000},document:{getElementById:element,createElement:()=>element('created'),querySelector(selector){if(selector==='.native-cart-test-panel')return {querySelector:()=>({prepend(){}})};return null}},
  track:id=>tracks[id],cartOption:index=>cartOptions[index]||{outputDevice:''},renderCarts(){},toast(){},setInterval(){},
  api:async(endpoint,body)=>{calls.push({endpoint,body});return {playing:true,device:'USB',status:'ok'};}};
 for(const script of ['native-audio-lab.js','native-cart-integration.js']){
  vm.runInNewContext(fs.readFileSync(path.join(__dirname,'web',script),'utf8'),ctx,{filename:script});
 }
 return {ctx,engine,state,calls,fallback,duckStates};
}

test('botões WASAPI tocam simultaneamente à programação principal',async()=>{
 const app=setup();
 await app.engine.playOverlay('song',false,1,false);
 const play=app.calls.find(c=>c.endpoint==='native-cart'&&c.body?.action==='play');
 assert.equal(play.body.deviceId,'usb-buttons');
 assert.equal(play.body.volume,67);
 assert.equal(app.engine.overlayTrack.id,'song');
 assert.equal(app.fallback.length,0);
});

test('auxiliar usa canal WASAPI independente dos botões',async()=>{
 const app=setup({2:{outputDevice:'@aux'}});
 await app.engine.playOverlay('song',false,2,false);
 const play=app.calls.find(c=>c.endpoint==='native-aux'&&c.body?.action==='play');
 assert.equal(play.body.deviceId,'usb-aux');
 assert.equal(play.body.volume,79);
 assert.equal(app.engine.overlayOnAux,true);
});

test('pré-escuta usa WASAPI com áudio editado salvo e fone separado',async()=>{
 const app=setup();
 await app.engine.playPreview('edited');
 const play=app.calls.find(c=>c.endpoint==='native-audio'&&c.body?.action==='play');
 assert.equal(play.body.deviceId,'usb-headphones');
 assert.equal(play.body.volume,52);
 assert.equal(app.engine.previewTrack.id,'edited');
 assert.equal(app.fallback.length,0);
});

test('loop e prévia com edição temporária preservam motor anterior',async()=>{
 const app=setup({3:{loop:true,outputDevice:''}});
 await app.engine.playOverlay('song',false,3,false);
 await app.engine.playPreview('edited',{edit:{in:3,out:9}});
 assert.deepEqual(app.fallback.map(x=>x[0]),['cart','cue']);
 assert.equal(app.calls.some(c=>c.body?.action==='play'),false);
});

test('ao terminar vinheta nos botoes WASAPI a grade recupera imediatamente o ganho',async()=>{
 const app=setup();
 await app.engine.playOverlay('song',false,1,false);
 assert.deepEqual(app.duckStates,[true]);
 app.engine.stopOverlay('fim');
 assert.equal(app.engine.overlayTrack,null);
 assert.deepEqual(app.duckStates,[true,false]);
 assert.equal(app.calls.some(c=>c.body?.action==='stop'),true);
});
