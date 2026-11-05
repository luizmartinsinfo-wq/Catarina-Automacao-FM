'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');
const read=file=>fs.readFileSync(file,'utf8');

test('duas abas de 12 posições, novas sem atalhos, preservar as antigas',()=>{
 const source=read('web/carts.js');
 const prefix=source.slice(0,source.indexOf('function cartShortcut('));
 const state={carts:['bed',...Array(11).fill('')],cartOptions:[{shortcut:'F1',loop:true}],carts2:['jingle',...Array(11).fill('')],cartOptions2:[{shortcut:'',loop:false}]};
 const ctx={state};
 vm.createContext(ctx);vm.runInContext(prefix,ctx);
 assert.equal(vm.runInContext('cartTrackId(0)',ctx),'bed');
 assert.equal(vm.runInContext('cartTrackId(12)',ctx),'jingle');
 assert.equal(vm.runInContext('cartOption(0).shortcut',ctx),'F1');
 assert.equal(vm.runInContext('cartOption(12).shortcut',ctx),'');
 assert.equal(vm.runInContext('cartVisibleIndices().length',ctx),12);
 vm.runInContext('activeCartBank=1',ctx);
 assert.equal(vm.runInContext('cartVisibleIndices()[0]',ctx),12);
 assert.equal(vm.runInContext('cartVisibleIndices()[11]',ctx),23);
 const model=read('model.go'),handler=read('carts.go');
 assert.match(model,/Carts2\s+\[\]string/);
 assert.match(model,/CartOptions2\s+\[\]CartOption/);
 assert.match(model,/CartTabNames\s+\[\]string/);
 assert.match(model,/if s\.state\.Carts2 == nil/);
 assert.match(handler,/q\.Bank == 1/);
 assert.match(read('web/cart-tabs-r4p26.js'),/data-cart-bank-rename/);
 assert.ok(read('web/index.html').includes('/cart-tabs-r4p26.js'));
});

function setup(){
 const calls=[],events=[],renders=[];
 const tracks={bed:{id:'bed',duration:83,path:'C:\\radio\\bed.mp3',kind:'bed'},jingle:{id:'jingle',duration:4,path:'C:\\radio\\jingle.mp3',kind:'jingle'}};
 const opts=Array.from({length:24},(_,i)=>({loop:i===0,outputDevice:''}));
 const state={settings:{buttonsEngine:'wasapi',wasapiButtonsDevice:'STUDIO-USB',buttonsVolume:.85,duck:.3,bed:.2},tracks};
 const engine={cartAutoGeneration:0,cartAutoHops:0,overlayTrack:null,
  async playOverlay(){throw Error('não deveria cair no motor antigo')},
  stopAll(){events.push('STOP ALL BASE')},
  duck(){events.push('duck')},
  event(action,t){events.push(action+':'+t.id)},
  advanceCart:async()=>{}
 };
 const ctx={state,engine,structuredClone,console,performance:{now:()=>1000},
  window:null,cartTrackId:()=>'',cartOption:i=>opts[i],track:id=>tracks[id],
  trackDuration:t=>t.duration,renderCarts:()=>renders.push(1),toast:()=>{},setInterval:()=>{},
  api:async(route,body)=>{calls.push({route,body});if(body?.action==='play')return {durationSec:tracks[body.trackId].duration};return {playing:true,elapsedSec:1,durationSec:83}},
 };
 ctx.window=ctx;vm.createContext(ctx);vm.runInContext(read('web/cart-poly-r4p26.js'),ctx);
 return {engine,calls,events,renders,poly:ctx.catarinaCartPoly,ctx,opts};
}

test('vinheta e trilha WASAPI simultâneas, STOP individual sem cortar LOOP',async()=>{
 const {engine,calls,poly}=setup();
 await engine.playOverlay('bed',false,0);
 await engine.playOverlay('jingle',false,14);
 assert.equal(poly.isPlaying(0,'bed'),true);
 assert.equal(poly.isPlaying(14,'jingle'),true);
 const plays=calls.filter(c=>c.body?.action==='play');
 assert.deepEqual(plays.map(c=>c.route),['native-cart?slot=0','native-cart?slot=14']);
 assert.equal(plays[0].body.loop,true);
 assert.equal(plays[1].body.loop,false);
 await engine.playOverlay('jingle',false,14);
 assert.equal(poly.isPlaying(14,'jingle'),false);
 assert.equal(poly.isPlaying(0,'bed'),true);
 assert.ok(calls.some(c=>c.route==='native-cart?slot=14'&&c.body?.action==='stop'));
 assert.equal(calls.some(c=>c.route==='native-cart?slot=0'&&c.body?.action==='stop'),false);
 poly.stopAll();
 assert.ok(calls.some(c=>c.route==='native-cart?slot=0'&&c.body?.action==='stop'));
});

test('parada geral também interrompe todos os disparos independentes',async()=>{
 const {engine,calls,events,poly}=setup();
 await engine.playOverlay('bed',false,0);
 await engine.playOverlay('jingle',false,1);
 engine.stopAll();
 assert.equal(poly.anyPlaying(),false);
 assert.ok(calls.some(c=>c.route==='native-cart?slot=0'&&c.body?.action==='stop'));
 assert.ok(calls.some(c=>c.route==='native-cart?slot=1'&&c.body?.action==='stop'));
 assert.ok(events.includes('STOP ALL BASE'));
});

test('AUXILIAR usa sua saída, fader e MUTE sem depender de BOTÕES',async()=>{
 const {engine,calls,ctx,opts}=setup();
 ctx.state.settings.auxEngine='wasapi';
 ctx.state.settings.wasapiAuxDevice='AUX-USB';
 ctx.state.settings.auxVolume=.55;
 ctx.catarinaMixer={gainFactor:name=>name==='buttons'?0:1};
 opts[12].outputDevice='@aux';
 opts[13].outputDevice='@aux';
 await engine.playOverlay('jingle',false,12);
 const auxFirst=calls.find(call=>call.body?.action==='play');
 assert.equal(auxFirst.route,'native-aux?slot=12');
 assert.equal(auxFirst.body.deviceId,'AUX-USB');
 assert.equal(auxFirst.body.volume,55,'MUTE dos BOTÕES não afeta AUX');
 ctx.catarinaMixer={gainFactor:name=>name==='aux'?0:1};
 await engine.playOverlay('jingle',false,13);
 const auxSecond=calls.filter(call=>call.body?.action==='play')[1];
 assert.equal(auxSecond.body.volume,0,'MUTE AUX silencia somente AUX');
 await engine.playOverlay('jingle',false,14);
 const button=calls.filter(call=>call.body?.action==='play')[2];
 assert.equal(button.route,'native-cart?slot=14');
 assert.equal(button.body.volume,85,'BOTÕES continua tocando mesmo com MUTE AUX');
});

test('cada stream WASAPI é isolado; CUE e GRADE originais não são substituídos',()=>{
 const bridge=read('native_bridge_windows.go'),media=read('media.go');
 assert.match(bridge,/var nativeCartSlots \[24\]nativePreviewManager/);
 assert.match(bridge,/manager = &nativeCartSlots\[slot\]/);
 assert.match(bridge,/mixer\.repeatSingle = input\.Loop/);
 assert.match(media,/if m\.repeatSingle && m\.main != nil/);
 assert.match(bridge,/manager := &nativePreviewSystem/);
 assert.match(bridge,/manager = &nativeGradeTestSystem/);
 assert.match(bridge,/manager = &nativeAuxSystem/);
});
