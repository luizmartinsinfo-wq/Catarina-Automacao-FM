'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');

const base='web/cart-warmup-r4p28.js';
function harness(overrides={}){
 const callbacks=[],calls=[];
 const ctx={
  state:{carts:['trilha','vinheta'],carts2:[],settings:{buttonsEngine:'wasapi',wasapiButtonsDevice:'device-1',auxEngine:'wasapi',wasapiAuxDevice:'aux-1'}},
  activeCartBank:0,leaseReady:true,
  cartTrackId:i=>i===0?'trilha':i===1?'vinheta':'',
  cartOption:i=>i===1?{outputDevice:'@aux'}:{outputDevice:''},
  track:id=>({id,path:'C:/Radio/'+id+'.mp3',kind:'music'}),
  api:async(endpoint,body)=>{calls.push({endpoint,body});return {ok:true}},
  setTimeout:fn=>callbacks.push(fn),setInterval:fn=>callbacks.push(fn),
  console:{warn:()=>{}},window:{},Date,
  ...overrides
 };
 vm.createContext(ctx);
 vm.runInContext(fs.readFileSync(base,'utf8'),ctx);
 return {ctx,calls,callbacks};
}

test('prepara um unico botao por ciclo sem tocar nem alterar a grade no ar',async()=>{
 const {ctx,calls,callbacks}=harness();
 assert.equal(callbacks.length,2);
 await callbacks[0]();
 assert.deepEqual(calls.map(x=>x.endpoint),['native-cart?slot=0']);
 assert.equal(calls[0].body.action,'warmup');
 await callbacks[1]();
 assert.deepEqual(calls.map(x=>x.endpoint),['native-cart?slot=0','native-aux?slot=1']);
 await callbacks[1]();
 assert.equal(calls.length,2,'nao repete preparo quando o cache ja esta pronto');
 assert.equal(ctx.window.catarinaCartWarmup.readyCount(),2);
});

test('nao pre-carrega em placa externa, sem lease ou em aba diferente',async()=>{
 const {ctx,calls,callbacks}=harness({leaseReady:false});
 await callbacks[0]();assert.equal(calls.length,0);
 ctx.leaseReady=true;ctx.activeCartBank=1;
 await callbacks[1]();assert.equal(calls.length,0);
 ctx.activeCartBank=0;ctx.cartOption=()=>({outputDevice:'@windows'});
 await callbacks[1]();assert.equal(calls.length,0);
});

test('preparacao WASAPI usa cache dedicado sem abrir dispositivo nem controlar AR',()=>{
 const native=fs.readFileSync('native_bridge_windows.go','utf8');
 const cache=fs.readFileSync('native_program_cache.go','utf8');
 assert.match(native,/channel == "buttons" \|\| channel == "aux"\) && r\.URL\.Query\(\)\.Has\("slot"\)/);
 assert.match(native,/cache = &buttonsPCMCache/g);
 assert.match(native,/buttonsPCMCache\.ready\(trackPath\)/);
 assert.match(native,/decoded, stopDecode, _ = startProgressiveCue\(trackPath\)/);
 assert.match(cache,/var buttonsPCMCache = nativePCMCache\{limit:/);
 assert.match(cache,/!c\.mu\.TryLock\(\)/);
 assert.match(fs.readFileSync('web/index.html','utf8'),/cart-warmup-r4p28\.js/);
});
