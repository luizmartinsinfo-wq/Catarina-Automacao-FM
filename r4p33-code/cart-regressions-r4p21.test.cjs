const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');

const nativeCart=fs.readFileSync('web/native-cart-integration.js','utf8');
const visual=fs.readFileSync('web/cart-visual-r4p19.js','utf8');
const mixer=fs.readFileSync('web/live-mixer.js','utf8');
const choices=fs.readFileSync('web/carts.js','utf8');
const explorer=fs.readFileSync('web/explorer.js','utf8');

test('R4P21: WASAPI informa posicao, duracao e limpa progresso ao parar',async()=>{
 let ticker;
 const engine={overlayTrack:null,overlayCart:null,cartAutoGeneration:0,cartAutoHops:0,
  playOverlay:async()=>{},stopOverlay:()=>{},duck:()=>{},event:async()=>{}};
 const context={engine,state:{settings:{buttonsEngine:'wasapi',wasapiButtonsDevice:'placa-botoes',buttonsVolume:1}},
  document:{querySelector:()=>({}),getElementById:()=>({textContent:''})},
  performance:{now:()=>1000},setInterval:fn=>{ticker=fn},setTimeout:()=>1,
  renderCarts:()=>{},track:id=>({id,path:'curta.mp3',duration:3.5}),trackDuration:t=>t.duration,
  cartOption:()=>({loop:false,next:''}),structuredClone:x=>({...x}),
  api:async(route,body)=>route.endsWith('?levels=1')
   ?{playing:true,elapsedSec:1.45,durationSec:3.5,rmsLeft:.2,rmsRight:.2}
   :body?.action==='play'?{device:'placa-botoes',durationSec:3.5}:{},
 };
 vm.createContext(context);vm.runInContext(nativeCart,context);
 await engine.playOverlay('curta',false,0);
 assert.equal(context.catarinaNativeCartProgress.trackId,'curta');
 assert.equal(context.catarinaNativeCartProgress.duration,3.5);
 assert.equal(context.catarinaNativeCartProgress.elapsed,0);
 await ticker();
 assert.equal(context.catarinaNativeCartProgress.elapsed,1.45);
 assert.equal(context.catarinaNativeCartProgress.index,0);
 engine.stopOverlay('interrompido');
 assert.equal(context.catarinaNativeCartProgress,null);
});

test('R4P21: grafico de vinheta curta usa relogio WASAPI em vez do audio WebAudio antigo',()=>{
 const fill={style:{}},bar={style:{}},label={textContent:''};
 const button={classList:{contains:()=>true},querySelector:selector=>selector==='.cart-v-wave-fill'?fill:selector==='.cart-v-progress'?bar:selector==='.cart-v-time'?label:null,setAttribute:()=>{}};
 const context={state:{},engine:{overlayCart:0,overlayTrack:{id:'curta'},overlay:{currentTime:0},overlaySegment:{start:0,end:13}},
  performance:{now:()=>1000},catarinaNativeCartProgress:{trackId:'curta',index:0,elapsed:1.5,duration:3.5,at:1000,playing:true},
  renderCarts:()=>{},requestAnimationFrame:()=>1,
  document:{querySelectorAll:()=>[],querySelector:()=>button},
  trackDuration:t=>t.duration,track:()=>({id:'curta',duration:3.5})};
 context.window=context;vm.createContext(context);vm.runInContext(visual,context);
 assert.ok(Number.parseFloat(bar.style.width)>40,'barra reflete mais de 40% do audio nativo');
 assert.ok(Number.parseFloat(bar.style.width)<50);
 assert.match(label.textContent,/1\.5\/3\.5s/);
 assert.match(fill.style.clipPath,/inset\(0 /);
});

test('R4P21: seletor oferece mais icones e o VU usa pos-fader na pre-escuta',()=>{
 assert.match(choices,/\['podcast','Podcast'\]/);
 assert.match(choices,/\['trophy','Esporte'\]/);
 assert.match(visual,/podcast:/);
 assert.match(visual,/trophy:/);
 assert.match(mixer,/if\(meter==='cue'&&window\.catarinaNativeCueActive\)return nativeLevel\(window\.catarinaNativeCueLevels\)/);
 assert.doesNotMatch(mixer,/nativeLevel\(window\.catarinaNativeCueSourceLevels/);
 assert.match(explorer,/await browseFolder\('','push'\)/);
 assert.doesNotMatch(explorer,/explorer-double-back-hint/);
});
