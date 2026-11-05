'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');

test('R4P22: Stop durante carregamento WASAPI cancela imediatamente, sem iniciar pré-escuta',async()=>{
 let completePlay;
 const calls=[];
 const play=new Promise(resolve=>{completePlay=resolve});
 const buttons=new Map();
 const document={
  createElement:()=>({className:'',innerHTML:''}),
  getElementById:id=>id==='view-settings'?{querySelector:()=>null,prepend(){}}:
   buttons.get(id)||({textContent:'',value:'',addEventListener(){}}),
  querySelector:()=>null,addEventListener(){}
 };
 let browserFallbacks=0,originalStops=0;
 const engine={previewTrack:null,
  playPreview:async()=>{browserFallbacks++},stopPreview:()=>{originalStops++;engine.previewTrack=null},
  updateUI(){},event:async()=>{}
 };
 const context={document,engine,state:{settings:{cueEngine:'wasapi',wasapiCueDevice:'fone-1',cueVolume:1},tracks:[]},
  track:id=>id==='clip'?{id,title:'Vinheta',path:'C:\\vinheta.mp3'}:null,
  api:async(url,body)=>{calls.push([url,body?.action]);return body?.action==='play'?play:{ok:true}},
  setTimeout:()=>0,clearTimeout(){},setInterval(){},
  performance:{now:()=>123},globalThis:null,
 };
 context.globalThis=context;
 vm.runInNewContext(fs.readFileSync('web/native-audio-lab.js','utf8'),context);
 const inFlight=engine.playPreview('clip');
 await Promise.resolve();
 assert.equal(calls[0][1],'play');
 engine.stopPreview();
 await Promise.resolve();
 assert.ok(calls.some(([url,action])=>url==='native-audio'&&action==='stop'), 'Stop deve enviar cancelamento sem aguardar decode');
 completePlay({device:'fone-1',status:'playing'});
 await inFlight;
 assert.equal(engine.previewTrack,null,'uma resposta atrasada do Play não reativa a pré-escuta');
 assert.equal(browserFallbacks,0,'cancelamento não pode acionar pré-escuta alternativa');
 assert.ok(originalStops>0);
});

test('R4P22: pré-escuta tem buffer dedicado, programa oficial mantém seu buffer',()=>{
 const bridge=fs.readFileSync('native_bridge_windows.go','utf8');
 const wasapi=fs.readFileSync('wasapi_windows.go','utf8');
 assert.match(bridge,/func \(m \*nativePreviewManager\) cancelCurrent\(\)/);
 assert.match(bridge,/if action == "stop" \{\s*manager\.cancelCurrent\(\)/);
 assert.match(bridge,/startNativePreviewWithOptions\(device, mixer, cancel, channel == "cue"\)/);
 assert.match(wasapi,/if fastCue \{ bufferTime = 1200000 \}/);
 assert.match(wasapi,/if fastCue \{ waitMs = 75 \}/);
 assert.match(wasapi,/return playWASAPIWithMode\(deviceID, filler, stop, ready, false\)/);
});
