const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const vm=require('node:vm');

const source=fs.readFileSync(path.join(__dirname,'web/native-program-official.js'),'utf8');

function makeLab(queue,sequence=[]){
 const events=[],requests=[],messages=[],intervals=[],nodes=new Map();
 const node=id=>{
  if(!nodes.has(id))nodes.set(id,{id,value:'',checked:false,disabled:false,textContent:'',innerHTML:'',listeners:{},style:{},addEventListener(name,cb){this.listeners[name]=cb},append(){},after(){},querySelector(){return null},insertAdjacentHTML(){}});
  return nodes.get(id);
 };
 const entry=id=>({id,trackId:id,source:'Musical'});
 const selected={id:'first',title:'Primeira música',kind:'music',duration:120};
 const state={queue:queue||[],settings:{master:1,gradeVolume:1},pauseHold:false};
 const engine={active:null,mode:'stopped',busy:false,transportBusy:false,generation:0,automatic:true,nativeOfficial:true,nativeDeviceId:'placa-a',event:(...parts)=>events.push(parts),updateUI(){},hold:async()=>{},holdReading:async()=>{},pendingHard:false};
 const ctx={
  engine,state,leaseReady:true,window:{catarinaMixer:{gainFactor:()=>1}},performance:{now:(()=>{let time=0;return()=>time+=500})()},
  document:{getElementById:node,createElement:()=>node('panel'),querySelector:()=>null},
  api:async(name,body)=>{
   requests.push({name,body});
   if(name==='native-program'){
    if(!body)return {supported:true,devices:[{id:'placa-a',name:'USB'}],playing:false};
    if(body.action==='play')return {session:'sessao-1'};
    if(body.action==='enqueue')return {session:'sessao-1',queued:true};
    return {ok:true};
   }
   if(name==='native-program?status=1')return engine.mode==='stopped'?{playing:false}:sequence.shift()||{playing:true,session:'sessao-1',currentEntry:engine.active?.entry?.id,elapsedSec:30,durationSec:120,remainingSec:90};
   if(name==='take')return sequence.shift();
   return {ok:true};
  },
  refresh:async()=>{},renderQueue:()=>{},entryTrack:en=>en&&{id:en.trackId,kind:'music'},
  duration:n=>Math.floor(n||0)+'s',playbackElapsed:d=>d?.audio?.currentTime||0,transitionOverlap:()=>3,
  toast:s=>messages.push(s),banner:s=>messages.push(s),COMMANDS:{'@PAUSA':{id:'@PAUSA'}},
  smartCommandTrack:()=>null,speechCommandTrack:()=>null,showLiveReading:()=>{},isOnAirReading:()=>false,
  setTimeout:()=>0,setInterval:(fn,ms)=>{intervals.push({fn,ms});return intervals.length},AbortController,performanceNow:()=>0
 };
 ctx.document.getElementById('view-settings');
 vm.runInNewContext(source,ctx,{filename:'native-program-official.js'});
 return {engine,state,nodes,entry,selected,events,requests,messages,intervals,ctx};
}

test('official WASAPI uses atomic take rather than selecting a second library song',async()=>{
 const lab=makeLab();
 lab.ctx.api=async(name,body)=>{
  lab.requests.push({name,body});
  if(name==='native-program'&&!body)return {supported:true,devices:[{id:'placa-a',name:'USB'}]};
  if(name==='take')return {track:lab.selected,entry:lab.entry('grade-one')};
  if(body?.action==='play')return {session:'sessao-1'};
  return {ok:true};
 };
 await lab.engine.nativePlayPause();
 assert.equal(lab.engine.mode,'playing');
 assert.equal(lab.engine.active.track.id,'first');
 assert.equal(lab.engine.active.entry.id,'grade-one');
 assert.ok(lab.requests.find(r=>r.name==='take'&&r.body.nativeOfficial===true));
 const play=lab.requests.find(r=>r.name==='native-program'&&r.body?.action==='play');
 assert.equal(play.body.entryId,'grade-one');
 assert.equal(play.body.trackId,'first');
 assert.equal(play.body.deviceId,'placa-a');
 assert.ok(lab.requests.some(r=>r.name==='native-program?status=1'));
 assert.ok(lab.requests.some(r=>r.name==='native-grade-test?levels=1'));
 assert.equal(lab.requests.some(r=>r.name==='native-program'&&!r.body),false,'PLAY inicial não deve enumerar todas as placas');
});

test('meter oficial consulta somente niveis PCM e nao interfere no polling da grade',async()=>{
 const lab=makeLab();
 lab.ctx.api=async(name,body)=>{
  lab.requests.push({name,body});
  if(name==='native-program?status=1')return {playing:lab.engine.mode==='playing'};
  if(name==='take')return {track:lab.selected,entry:lab.entry('grade-one')};
  if(body?.action==='play')return {session:'sessao-1'};
  if(name==='native-program?levels=1')return {playing:true,rmsLeft:0.23,rmsRight:0.31};
  return {ok:true};
 };
 await lab.engine.nativePlayPause();
 const meter=lab.intervals.find(i=>i.ms===55);
 assert.ok(meter,'VU deve atualizar independentemente da consulta de progresso');
 meter.fn();
 for(let i=0;i<5;i++)await Promise.resolve();
 assert.equal(lab.ctx.window.catarinaNativeOfficialLevels.left,.23);
 assert.equal(lab.ctx.window.catarinaNativeOfficialLevels.right,.31);
 assert.ok(lab.requests.some(r=>r.name==='native-program?levels=1'));
});

test('primeira faixa pode ser preparada assim que o controle de audio for adquirido',async()=>{
 const lab=makeLab([{id:'q1',trackId:'musica1',source:'Musical'}]);
 lab.engine.nativeWarmupNext();
 for(let i=0;i<5;i++)await Promise.resolve();
 assert.ok(lab.requests.some(r=>r.body?.action==='warmup'&&r.body.entryId==='q1'));
});

test('ao abrir com vinheta curta a proxima musica fica pre-decodificada antes do primeiro PLAY',async()=>{
 const queue=[
  {id:'vinheta-inicial',trackId:'vinheta-7s',source:'Musical'},
  {id:'musica-seguinte',trackId:'musica-4min',source:'Musical'},
  {id:'terceira',trackId:'musica-depois',source:'Musical'}
 ];
 const lab=makeLab(queue);
 lab.ctx.entryTrack=en=>({id:en.trackId,kind:en.id==='vinheta-inicial'?'jingle':'music'});
 lab.engine.nativeWarmupNext();
 for(let i=0;i<12;i++)await Promise.resolve();
 const prepared=lab.requests.filter(r=>r.body?.action==='warmup').map(r=>r.body.entryId);
 assert.deepEqual(prepared,['vinheta-inicial','musica-seguinte']);
 assert.equal(lab.requests.some(r=>r.name==='take'||r.body?.action==='enqueue'),false,'a pré-carga não deve tomar nem reservar áudio da fila');
 assert.equal(lab.state.queue.length,3,'os blocos e audios devem permanecer intactos');
});

test('pre-carga ignora dois arquivos ausentes e aquece a proxima musica real',async()=>{
 const queue=[
  {id:'arquivo-ausente-a',trackId:'APOIOCULT'},
  {id:'arquivo-ausente-b',trackId:'APOIOSAIDA'},
  {id:'musica-valida',trackId:'bruno-musica'}
 ];
 const lab=makeLab(queue);
 lab.ctx.entryTrack=en=>({id:en.trackId,kind:en.id.startsWith('arquivo-ausente')?'missing':'music'});
 lab.engine.nativeWarmupNext();
 for(let i=0;i<12;i++)await Promise.resolve();
 const prepared=lab.requests.filter(r=>r.body?.action==='warmup');
 assert.deepEqual(prepared.map(r=>r.body.entryId),['musica-valida']);
 assert.equal(lab.state.queue.length,3,'aquecer nao consome nem remove a grade');
});

test('reopened interface reattaches to native WASAPI without starting another song',async()=>{
 const lab=makeLab();
 const saved={automatic:false,gradeFaded:true,gradeFadeSeconds:3};
 const storage=new Map([['catarina.interface-restart-state',JSON.stringify(saved)]]);
 lab.ctx.sessionStorage={getItem:key=>storage.get(key)||null,removeItem:key=>storage.delete(key)};
 lab.ctx.api=async(name,body)=>{
  lab.requests.push({name,body});
  if(name==='native-program?status=1')return {
   playing:true,session:'sessao-reconectada',currentEntry:'grade-1',nextEntry:'grade-2',
   active:{entry:{id:'grade-1',trackId:'musica-1'},track:{id:'musica-1',kind:'music',title:'Música no ar',duration:190}},
   pending:{entry:{id:'grade-2',trackId:'vinheta-2'},track:{id:'vinheta-2',kind:'jingle',title:'Vinheta',duration:8}},
   elapsedSec:67.5,durationSec:190,paused:false,rmsLeft:.2,rmsRight:.3
  };
  return {ok:true};
 };
 const restored=await lab.engine.nativeReattachAfterInterfaceRestart();
 assert.equal(restored,true);
 assert.equal(lab.engine.mode,'playing');
 assert.equal(lab.engine.active.entry.id,'grade-1');
 assert.equal(lab.engine.active.audio.currentTime,67.5);
 assert.equal(lab.engine.automatic,false);
 assert.equal(lab.engine.gradeFaded,true);
 assert.equal(lab.ctx.window.catarinaNativeOfficialPending.entry.id,'grade-2');
 assert.equal(lab.requests.some(r=>r.body?.action==='play'),false,'reload must never issue a second PLAY');
 assert.equal(storage.size,0,'restart snapshot must be consumed');
});

test('reattachment never claims success when server has no recoverable current track',async()=>{
 const lab=makeLab();
 lab.ctx.api=async name=>name==='native-program?status=1'?{playing:true,session:'sessao',currentEntry:'desconhecido'}:{ok:true};
 assert.equal(await lab.engine.nativeReattachAfterInterfaceRestart(),false);
 assert.equal(lab.engine.mode,'stopped');
 assert.match(lab.messages.join(' '),/não conseguiu identificar/i);
});

test('barra liberada avança o áudio WASAPI real sem substituir item ou placa',async()=>{
 const lab=makeLab();
 lab.ctx.api=async(name,body)=>{
  lab.requests.push({name,body});
  if(name==='native-program'&&!body)return {supported:true,devices:[{id:'placa-a',name:'USB'}]};
  if(name==='take')return {track:lab.selected,entry:lab.entry('grade-one')};
  if(body?.action==='play')return {session:'sessao-1'};
  if(body?.action==='seek')return {ok:true,elapsedSec:body.positionSec,session:'sessao-1',entryId:body.entryId};
  return {ok:true};
 };
 await lab.engine.nativePlayPause();
 await lab.engine.nativeSeek(42.25,'grade-one');
 const seek=lab.requests.find(r=>r.body?.action==='seek');
 assert.equal(seek.body.session,'sessao-1');
 assert.equal(seek.body.entryId,'grade-one');
 assert.equal(seek.body.positionSec,42.25);
 assert.equal(lab.engine.active.audio.currentTime,42.25);
 assert.equal(lab.engine.active.entry.id,'grade-one');
 assert.equal(lab.engine.nativeDisplayElapsed(lab.engine.active)>=42.25,true);
 await assert.rejects(lab.engine.nativeSeek(12,'outro-item'),/mudou|ocupada/);
});

test('failed automatic TTS does not halt the next song on native transport',async()=>{
 const lab=makeLab();let takes=0;
 lab.ctx.api=async(name,body)=>{
  lab.requests.push({name,body});
  if(name==='native-program'&&!body)return {supported:true,devices:[{id:'placa-a',name:'USB'}]};
  if(name==='take')return ++takes===1?{skippedSpeech:true,entry:{id:'tts',trackId:'@TTS:locutor'},reason:'voz indisponível'}:{track:lab.selected,entry:lab.entry('next-song')};
  if(body?.action==='play')return {session:'sessao-1'};
  return {ok:true};
 };
 await lab.engine.nativePlayPause();
 assert.equal(takes,2);
 assert.equal(lab.engine.active.entry.id,'next-song');
 assert.ok(lab.events.some(event=>event[0]==='erro'));
 assert.ok(lab.events.some(event=>event[0]==='inicio'));
});

test('NEXT manual da vinheta prepara antes de trocar, sem parar o áudio WASAPI atual',async()=>{
 const lab=makeLab([{id:'seguinte',trackId:'vinheta-02',source:'Musical'}]);
 let taken=0;
 lab.ctx.api=async(name,body)=>{
  lab.requests.push({name,body});
  if(name==='native-program?status=1')return {playing:false};
  if(name==='take')return ++taken===1?
   {track:{id:'vinheta-01',title:'Vinheta no ar',kind:'jingle',duration:7},entry:lab.entry('no-ar')}:
   {track:{id:'vinheta-02',title:'Próxima vinheta',kind:'jingle',duration:5},entry:lab.entry('seguinte')};
  if(body?.action==='play'||body?.action==='enqueue')return {session:'sessao-1'};
  return {ok:true};
 };
 await lab.engine.nativePlayPause();
 assert.equal(lab.engine.active.entry.id,'no-ar');
 await lab.engine.nativeHardAdvance();
 assert.equal(lab.engine.active.entry.id,'seguinte');
 const actions=lab.requests.filter(r=>r.name==='native-program'&&r.body).map(r=>r.body.action);
 assert.ok(actions.indexOf('enqueue')>=0,'a próxima faixa deve ser preparada');
 assert.ok(actions.indexOf('skip')>actions.indexOf('enqueue'),'o corte só acontece depois de preparar');
 assert.equal(actions.includes('stop'),false,'a troca não pode desligar a saída WASAPI');
});

test('NEXT manual pula dois codigos TXT ausentes sem aguardar o fim da musica no ar',async()=>{
 const queue=[
  {id:'tocando',trackId:'musica-tocando',source:'Musical'},
  {id:'apoio-cult',trackId:'APOIOCULT',source:'Comercial'},
  {id:'apoio-saida',trackId:'APOIOSAIDA',source:'Comercial'},
  {id:'musica-proxima',trackId:'musica-valida',source:'Musical'}
 ];
 const lab=makeLab(queue);
 const serverQueue=queue.map(en=>({...en}));
 let refreshes=0;
 lab.ctx.refresh=async()=>{refreshes++;lab.state.queue.splice(0,lab.state.queue.length,...serverQueue.map(en=>({...en})))};
 lab.ctx.entryTrack=en=>en&&({id:en.trackId,kind:en.id.startsWith('apoio-')?'missing':'music'});
 lab.ctx.api=async(name,body)=>{
  lab.requests.push({name,body});
  if(name==='native-program?status=1')return {playing:false};
  if(name==='take'){
   if(body.allowOverlap&&body.expectedEntryId!==serverQueue[0]?.id){
    throw Object.assign(Error('a proxima entrada mudou; aguarde o termino'),{status:409});
   }
   const en=serverQueue.shift();
   if(!en)throw Object.assign(Error('fila vazia'),{status:409});
   const kind=en.id.startsWith('apoio-')?'missing':'music';
   return {entry:en,track:{id:en.trackId,title:en.trackId,kind,duration:120}};
  }
  if(body?.action==='play'||body?.action==='enqueue')return {session:'sessao-1'};
  return {ok:true};
 };
 await lab.engine.nativePlayPause();
 await lab.engine.nativeHardAdvance();
 assert.equal(lab.engine.active.entry.id,'musica-proxima');
 assert.deepEqual(lab.requests.filter(r=>r.name==='take'&&r.body.allowOverlap).map(r=>r.body.expectedEntryId),['apoio-cult','apoio-saida','musica-proxima']);
 assert.equal(lab.events.filter(e=>e[0]==='erro').length,2,'cada codigo ausente deve constar no historico');
 assert.ok(refreshes>=3,'cliente deve atualizar cabeca depois dos arquivos ignorados');
 const actions=lab.requests.filter(r=>r.name==='native-program'&&r.body).map(r=>r.body.action);
 assert.ok(actions.indexOf('skip')>actions.indexOf('enqueue'),'so corta quando o proximo PCM esta preparado');
 assert.equal(actions.includes('stop'),false,'nao desligar a saida ao superar codigo ausente');
});

test('NEXT manual pula sete arquivos ausentes consecutivos antes da faixa valida',async()=>{
 const absent=Array.from({length:7},(_,i)=>({id:'ausente-'+i,trackId:'CODIGO-SEM-MP3-'+i}));
 const queue=[{id:'tocando',trackId:'musica-ativa'},...absent,{id:'destino',trackId:'musica-valida'}];
 const lab=makeLab(queue),serverQueue=queue.map(en=>({...en}));
 lab.ctx.refresh=async()=>{lab.state.queue.splice(0,lab.state.queue.length,...serverQueue.map(en=>({...en})))};
 lab.ctx.entryTrack=en=>en&&({id:en.trackId,kind:en.id.startsWith('ausente-')?'missing':'music'});
 lab.ctx.api=async(name,body)=>{
  lab.requests.push({name,body});
  if(name==='native-program?status=1')return {playing:false};
  if(name==='take'){
   if(body.allowOverlap&&serverQueue[0]?.id!==body.expectedEntryId)throw Object.assign(Error('a fila mudou'),{status:409});
   const en=serverQueue.shift();
   if(!en)throw Object.assign(Error('fila vazia'),{status:409});
   return {entry:en,track:{id:en.trackId,kind:en.id.startsWith('ausente-')?'missing':'music',duration:120}};
  }
  if(body?.action==='play'||body?.action==='enqueue')return {session:'sessao-1'};
  return {ok:true};
 };
 await lab.engine.nativePlayPause();
 await lab.engine.nativeHardAdvance();
 assert.equal(lab.engine.active.entry.id,'destino');
 assert.equal(lab.events.filter(e=>e[0]==='erro').length,7);
 assert.deepEqual(lab.requests.filter(r=>r.name==='take'&&r.body.allowOverlap).map(r=>r.body.expectedEntryId),[...absent.map(en=>en.id),'destino']);
 assert.equal(lab.requests.some(r=>r.body?.action==='stop'),false);
});

test('NEXT percorre mais de 100 arquivos ausentes sem travar no limite antigo',async()=>{
 const absent=Array.from({length:105},(_,i)=>({id:'sem-arquivo-'+i,trackId:'@PENDENTE:CODIGO'+i}));
 const queue=[{id:'tocando',trackId:'musica-ativa'},...absent,{id:'destino',trackId:'musica-valida'}];
 const lab=makeLab(queue),serverQueue=queue.map(en=>({...en}));
 lab.ctx.refresh=async()=>{lab.state.queue.splice(0,lab.state.queue.length,...serverQueue.map(en=>({...en})))};
 lab.ctx.entryTrack=en=>en&&({id:en.trackId,kind:en.id.startsWith('sem-arquivo-')?'missing':'music'});
 lab.ctx.api=async(name,body)=>{
  lab.requests.push({name,body});
  if(name==='native-program?status=1')return {playing:false};
  if(name==='take'){
   if(body.allowOverlap&&body.expectedEntryId!==serverQueue[0]?.id)throw Object.assign(Error('fila mudou'),{status:409});
   const en=serverQueue.shift();
   if(!en)throw Object.assign(Error('fila vazia'),{status:409});
   return {entry:en,track:{id:en.trackId,kind:en.id.startsWith('sem-arquivo-')?'missing':'music',duration:120}};
  }
  if(body?.action==='play'||body?.action==='enqueue')return {session:'sessao-1'};
  return {ok:true};
 };
 await lab.engine.nativePlayPause();
 await lab.engine.nativeHardAdvance();
 assert.equal(lab.engine.active.entry.id,'destino');
 assert.equal(lab.events.filter(e=>e[0]==='erro').length,105);
 assert.equal(lab.requests.some(r=>r.body?.action==='stop'),false);
});

test('vinheta curta antecipa a faixa real atras de quatro codigos ausentes',async()=>{
 const absent=Array.from({length:4},(_,i)=>({id:'ausente-'+i,trackId:'CODIGO-SEM-AUDIO-'+i}));
 const queue=[{id:'vinheta',trackId:'vinheta-curta'},...absent,{id:'destino',trackId:'faixa-valida'}];
 const lab=makeLab(queue),serverQueue=queue.map(en=>({...en}));
 lab.ctx.refresh=async()=>{lab.state.queue.splice(0,lab.state.queue.length,...serverQueue.map(en=>({...en})))};
 lab.ctx.entryTrack=en=>en&&({id:en.trackId,kind:en.id.startsWith('ausente-')?'missing':en.id==='vinheta'?'jingle':'music'});
 lab.ctx.api=async(name,body)=>{
  lab.requests.push({name,body});
  if(name==='native-program?status=1')return lab.engine.mode==='stopped'?{playing:false}:{playing:true,session:'sessao-1',currentEntry:'vinheta',elapsedSec:3,durationSec:6,remainingSec:3};
  if(name==='take'){
   if(body.allowOverlap&&serverQueue[0]?.id!==body.expectedEntryId)throw Object.assign(Error('a fila mudou'),{status:409});
   const en=serverQueue.shift();
   if(!en)throw Object.assign(Error('fila vazia'),{status:409});
   return {entry:en,track:{id:en.trackId,kind:en.id.startsWith('ausente-')?'missing':en.id==='vinheta'?'jingle':'music',duration:en.id==='vinheta'?6:120}};
  }
  if(body?.action==='play'||body?.action==='enqueue')return {session:'sessao-1'};
  return {ok:true};
 };
 await lab.engine.nativePlayPause();
 lab.engine.nativeFrame();
 for(let i=0;i<10;i++)await new Promise(resolve=>setImmediate(resolve));
 assert.equal(lab.ctx.window.catarinaNativeOfficialPending?.entry.id,'destino');
 assert.equal(lab.events.filter(e=>e[0]==='erro').length,4);
 assert.equal(lab.requests.some(r=>r.body?.action==='stop'),false,'vinheta permanece no ar durante a preparacao');
});

test('NEXT manual reconhece PAUSA mesmo depois de descartar um arquivo ausente',async()=>{
 const queue=[
  {id:'tocando',trackId:'musica-tocando'},
  {id:'ausente',trackId:'APOIOCULT'},
  {id:'pausa-real',trackId:'@PAUSA'}
 ];
 const lab=makeLab(queue);
 const serverQueue=queue.map(en=>({...en}));
 lab.engine.hold=async entry=>{lab.state.pauseHold=true;lab.state.holdEntry=entry;lab.engine.mode='held';lab.engine.active=null};
 lab.ctx.refresh=async()=>{lab.state.queue.splice(0,lab.state.queue.length,...serverQueue.map(en=>({...en})))};
 lab.ctx.api=async(name,body)=>{
  lab.requests.push({name,body});
  if(name==='native-program?status=1')return {playing:false};
  if(name==='take'){
   if(body.allowOverlap&&body.expectedEntryId!==serverQueue[0]?.id)throw Object.assign(Error('fila mudou'),{status:409});
   if(body.allowOverlap&&serverQueue[0]?.trackId==='@PAUSA')throw Object.assign(Error('este comando aguarda o término do áudio'),{status:409});
   const en=serverQueue.shift();
   return {entry:en,track:{id:en.trackId,kind:en.id==='ausente'?'missing':'music',duration:120}};
  }
  if(body?.action==='play'||body?.action==='enqueue')return {session:'sessao-1'};
  return {ok:true};
 };
 await lab.engine.nativePlayPause();
 await lab.engine.nativeHardAdvance();
 assert.equal(lab.engine.mode,'held');
 assert.equal(lab.state.holdEntry.id,'pausa-real');
 assert.equal(lab.requests.some(r=>r.body?.action==='enqueue'),false,'PAUSA nunca e PCM');
});

test('NEXT manual que entra numa vinheta curta ja reserva a musica posterior',async()=>{
 const queue=[
  {id:'no-ar',trackId:'musica-no-ar',source:'Musical'},
  {id:'vinheta',trackId:'vinheta-curta',source:'Musical'},
  {id:'proxima',trackId:'musica-seguinte',source:'Musical'}
 ];
 const lab=makeLab(queue);
 lab.ctx.entryTrack=en=>({id:en.trackId,kind:en.id==='vinheta'?'jingle':'music'});
 lab.ctx.api=async(name,body)=>{
  lab.requests.push({name,body});
  if(name==='native-program?status=1')return {playing:false};
  if(name==='take'){
   const entry=lab.state.queue.shift();
   if(!entry)throw Error('Fila vazia');
   return {entry,track:{id:entry.trackId,kind:entry.id==='vinheta'?'jingle':'music',duration:entry.id==='vinheta'?6:180}};
  }
  if(body?.action==='play'||body?.action==='enqueue')return {session:'sessao-1'};
  return {ok:true};
 };
 await lab.engine.nativePlayPause();
 await lab.engine.nativeHardAdvance();
 for(let i=0;i<12;i++)await Promise.resolve();
 const actions=lab.requests.filter(r=>r.name==='native-program'&&r.body).map(r=>r.body.action);
 assert.equal(lab.engine.active.entry.id,'vinheta');
 assert.equal(lab.state.queue.length,0,'musica seguinte ja foi reservada fisicamente');
 assert.deepEqual(actions.filter(x=>x==='enqueue'),['enqueue','enqueue']);
 assert.ok(actions.lastIndexOf('enqueue')>actions.indexOf('skip'),'a vinheta nova deve antecipar o proximo audio imediatamente');
 assert.equal(actions.includes('stop'),false);
});

test('falha na preparação do NEXT mantém a vinheta no ar, sem STOP preventivo',async()=>{
 const lab=makeLab([{id:'seguinte',trackId:'vinheta-02',source:'Musical'}]);
 let taken=0;
 lab.ctx.api=async(name,body)=>{
  lab.requests.push({name,body});
  if(name==='native-program?status=1')return {playing:false};
  if(name==='take')return ++taken===1?
   {track:{id:'vinheta-01',title:'Vinheta no ar',kind:'jingle',duration:7},entry:lab.entry('no-ar')}:
   {track:{id:'vinheta-02',title:'Vinheta indisponível',kind:'jingle',duration:4},entry:lab.entry('seguinte')};
  if(body?.action==='play')return {session:'sessao-1'};
  if(body?.action==='enqueue')throw Error('Arquivo não pôde ser decodificado');
  return {ok:true};
 };
 await lab.engine.nativePlayPause();
 await lab.engine.nativeHardAdvance();
 assert.equal(lab.engine.active.entry.id,'no-ar');
 assert.equal(lab.engine.mode,'playing');
 assert.equal(lab.requests.some(r=>r.body?.action==='stop'),false);
 assert.equal(lab.requests.some(r=>r.body?.action==='restore'),true,'a entrada consumida é devolvida à fila');
 assert.match(lab.nodes.get('nativeOfficialMessage').textContent,/mantido/i);
});

test('NEXT manual recupera uma vinheta que foi antecipada pelo motor de fundo',async()=>{
 const lab=makeLab();
 let statusCalls=0;
 lab.ctx.api=async(name,body)=>{
  lab.requests.push({name,body});
  if(name==='native-program?status=1'){
   statusCalls++;
   if(statusCalls===1)return {playing:false};
   return {session:'sessao-1',nextEntry:'reservada',pending:{entry:lab.entry('reservada'),track:{id:'vinheta-02',kind:'jingle',duration:5}}};
  }
  if(name==='take')return {track:{id:'vinheta-01',kind:'jingle',duration:7},entry:lab.entry('no-ar')};
  if(body?.action==='play')return {session:'sessao-1'};
  return {ok:true};
 };
 await lab.engine.nativePlayPause();
 await lab.engine.nativeHardAdvance();
 assert.equal(lab.engine.active.entry.id,'reservada');
 const actions=lab.requests.filter(r=>r.name==='native-program'&&r.body).map(r=>r.body.action);
 assert.equal(actions.includes('skip'),true);
 assert.equal(actions.includes('stop'),false);
});

test('NEXT manual entra em PAUSA mesmo quando a antecipação PCM recusa @PAUSA',async()=>{
 const pause={id:'pausa-da-grade',trackId:'@PAUSA',source:'Musical'};
 const lab=makeLab([pause]);
 let takes=0;
 lab.engine.hold=async entry=>{
  lab.engine.mode='held';lab.engine.active=null;
  lab.state.pauseHold=true;lab.state.holdEntry=entry;
 };
 lab.ctx.api=async(name,body)=>{
  lab.requests.push({name,body});
  if(name==='native-program?status=1')return {playing:false};
  if(name==='take'){
   if(body.allowOverlap)throw Object.assign(Error('este comando aguarda o término do áudio'),{status:409});
   return ++takes===1?
    {track:{id:'musica-no-ar',kind:'music',duration:180},entry:lab.entry('tocando')}:
    {track:{id:'@PAUSA',kind:'command'},entry:pause};
  }
  if(body?.action==='play')return {session:'sessao-1'};
  return {ok:true};
 };
 await lab.engine.nativePlayPause();
 assert.equal(lab.engine.mode,'playing');
 await lab.engine.nativeHardAdvance();
 assert.equal(lab.engine.mode,'held','a grade deve aguardar PLAY após o NEXT');
 assert.equal(lab.state.pauseHold,true);
 assert.equal(lab.state.holdEntry.id,pause.id);
 assert.equal(lab.requests.filter(r=>r.name==='take'&&r.body.allowOverlap).length,0,'PAUSA não pode passar pelo TAKE de sobreposição');
 assert.equal(lab.requests.some(r=>r.body?.action==='enqueue'),false);
 assert.equal(lab.requests.some(r=>r.body?.action==='stop'),true,'PAUSA interrompe a saída oficial');
});

test('vinheta curta que drena antes do ENQUEUE retoma a música sem aviso falso de erro',async()=>{
 const lab=makeLab([{id:'musica-depois',trackId:'musica-depois',source:'Musical'}]);
 let takes=0,plays=0,releaseReplay;
 const replay=new Promise(resolve=>{releaseReplay=resolve});
 const scheduled=[];
 lab.ctx.setTimeout=(callback,delay)=>{scheduled.push({callback,delay});return scheduled.length};
 lab.ctx.api=async(name,body)=>{
  lab.requests.push({name,body});
  if(name==='native-program?status=1')return {playing:false};
  if(name==='take'){
   takes++;
   return takes===1?
    {track:{id:'vinheta-curta',title:'Vinheta de abertura',kind:'jingle',duration:5},entry:lab.entry('vinheta-1')}:
    {track:{id:'musica-depois',title:'Música seguinte',kind:'music',duration:200},entry:lab.entry('musica-depois')};
  }
  if(body?.action==='play'){
   plays++;
   if(plays===2)releaseReplay();
   return {session:'sessao-'+plays};
  }
  if(body?.action==='enqueue')throw Object.assign(Error('o canal não tem música em reprodução'),{status:409});
  return {ok:true};
 };
 await lab.engine.nativePlayPause();
 lab.engine.pendingHard=true; // NEXT clicado enquanto a antecipação ainda era preparada.
 await lab.engine.nativeNext(true);
 await replay;
 for(let i=0;i<8;i++)await Promise.resolve();
 assert.equal(takes,3,'um TAKE antecipado e outro TAKE imediato após devolução');
 assert.equal(plays,2,'o próximo áudio inicia sem aguardar novo polling');
 assert.equal(lab.engine.active.entry.id,'musica-depois');
 assert.equal(lab.requests.some(r=>r.body?.action==='restore'),true,'a mesma música deve voltar à grade antes do PLAY');
 assert.equal(scheduled.filter(job=>/nativeHardAdvance/.test(String(job.callback))).length,0,'o NEXT já foi atendido; não pode saltar uma música extra');
 assert.equal(lab.engine.pendingHard,false);
 assert.equal(lab.events.some(parts=>parts[0]==='erro'),false,'fim da vinheta não é falha de arquivo');
 assert.equal(lab.messages.some(msg=>/WASAPI oficial: o canal não tem música em reprodução/.test(msg)),false);
});

test('WASAPI is the saved default with a persistent manual fallback only while stopped',async()=>{
 const lab=makeLab();
 lab.state.settings.officialEngine='wasapi';
 lab.state.settings.wasapiOfficialDevice='placa-a';
 await lab.engine.nativeConfigureAfterState();
 assert.equal(lab.engine.nativeOfficial,true);
 assert.equal(lab.engine.nativeDeviceId,'placa-a');
 const check=lab.nodes.get('nativeOfficialEnable');
 lab.engine.mode='playing';check.checked=false;await check.listeners.change({target:check});
 assert.equal(lab.engine.nativeOfficial,true);
 assert.equal(check.checked,true);
 lab.engine.mode='stopped';check.checked=false;await check.listeners.change({target:check});
 assert.equal(lab.engine.nativeOfficial,false);
 assert.equal(lab.state.settings.officialEngine,'web');
 assert.ok(lab.requests.some(r=>r.name==='settings'&&r.body.officialEngine==='web'));
});

test('saved WASAPI device is never silently replaced by another output',async()=>{
 const lab=makeLab();
 lab.state.settings.officialEngine='wasapi';
 lab.state.settings.wasapiOfficialDevice='placa-desconectada';
 await lab.engine.nativeConfigureAfterState();
 assert.equal(lab.engine.nativeOfficial,true);
 assert.equal(lab.engine.nativeDeviceId,'placa-desconectada');
 assert.match(lab.nodes.get('nativeOfficialMessage').textContent,/desconectada/i);
});

test('existing WebAudio output keeps playing until WASAPI routing is explicitly selected',async()=>{
 const lab=makeLab();
 lab.state.settings.officialEngine='wasapi';
 lab.state.settings.officialDevice='saida-usb-do-navegador';
 await lab.engine.nativeConfigureAfterState();
 assert.equal(lab.engine.nativeOfficial,false);
 assert.equal(lab.engine.nativeDeviceId,'');
 assert.match(lab.nodes.get('nativeOfficialMessage').textContent,/escolha a saída física/i);
 const select=lab.nodes.get('nativeOfficialDevice');select.value='placa-a';
 await select.listeners.change({target:select});
 assert.equal(lab.engine.nativeOfficial,true);
 assert.equal(lab.state.settings.wasapiOfficialDevice,'placa-a');
 assert.ok(lab.requests.some(r=>r.name==='settings'&&r.body.wasapiOfficialDevice==='placa-a'));
});

test('native callback advances one exact queued item with crossfade',async()=>{
 const lab=makeLab([{id:'grade-two',trackId:'second',source:'Bloco musical'}]);
 let statusCount=0;
 lab.ctx.api=async(name,body)=>{
  lab.requests.push({name,body});
  if(name==='native-program'&&!body)return {supported:true,devices:[{id:'placa-a',name:'USB'}]};
  if(name==='take'){
   if(body.allowOverlap)return {track:{id:'second',title:'Segunda música',kind:'music',duration:95},entry:lab.entry('grade-two')};
   return {track:lab.selected,entry:lab.entry('grade-one')};
  }
  if(name==='native-program?status=1'){
   if(lab.engine.mode==='stopped')return {playing:false};
   statusCount++;
   return statusCount===1?{playing:true,session:'sessao-1',currentEntry:'grade-one',elapsedSec:110,durationSec:120,remainingSec:10}: {playing:true,session:'sessao-1',currentEntry:'grade-two',elapsedSec:2,durationSec:95,remainingSec:93};
  }
  if(body?.action==='play')return {session:'sessao-1'};
  if(body?.action==='enqueue')return {session:'sessao-1',queued:true};
  return {ok:true};
 };
 await lab.engine.nativePlayPause();
 lab.engine.nativeFrame();
 for(let i=0;i<8;i++)await new Promise(resolve=>setImmediate(resolve));
 assert.ok(lab.requests.some(r=>r.name==='take'&&r.body.allowOverlap),'next track was not prepared');
 assert.ok(lab.requests.some(r=>r.body?.action==='enqueue'),'WASAPI did not receive native queue');
 lab.engine.nativeFrame();
 for(let i=0;i<8;i++)await new Promise(resolve=>setImmediate(resolve));
 assert.equal(lab.engine.active.entry.id,'grade-two');
 assert.ok(lab.events.some(e=>e[0]==='transicao'));
});

test('empty GRADE never draws an extra song even if old AutoFill flag is saved',async()=>{
 const lab=makeLab([]);
 lab.state.settings.autoFill=true;
 lab.ctx.api=async(name,body)=>{
  lab.requests.push({name,body});
  if(name==='take')return body.allowOverlap?
   {track:{id:'automatic-2',title:'Sorteada antes de terminar',kind:'music',duration:94},entry:lab.entry('auto-2')}:
   {track:lab.selected,entry:lab.entry('current-song')};
  if(name==='native-program?status=1')return {
   playing:lab.engine.mode==='playing',session:'sessao-1',currentEntry:'current-song',
   elapsedSec:102,durationSec:120,remainingSec:18
  };
  if(body?.action==='play'||body?.action==='enqueue')return {session:'sessao-1',queued:true};
  return {ok:true};
 };
 await lab.engine.nativePlayPause();
 lab.engine.nativeFrame();
 for(let i=0;i<8;i++)await new Promise(resolve=>setImmediate(resolve));
 const reserved=lab.requests.find(r=>r.name==='take'&&r.body.allowOverlap);
 assert.equal(reserved,undefined,'a fila vazia não pode iniciar um sorteio independente');
 assert.equal(lab.requests.some(r=>r.body?.action==='enqueue'&&r.body.entryId==='auto-2'),false);
 assert.equal(lab.ctx.window.catarinaNativeOfficialPending==null,true);
});

test('empty GRADE does not prefetch when AutoFill is disabled',async()=>{
 const lab=makeLab([]);
 lab.state.settings.autoFill=false;
 lab.ctx.api=async(name,body)=>{
  lab.requests.push({name,body});
  if(name==='take')return {track:lab.selected,entry:lab.entry('current-song')};
  if(name==='native-program?status=1')return {
   playing:lab.engine.mode==='playing',session:'sessao-1',currentEntry:'current-song',
   elapsedSec:109,durationSec:120,remainingSec:11
  };
  if(body?.action==='play')return {session:'sessao-1'};
  return {ok:true};
 };
 await lab.engine.nativePlayPause();lab.engine.nativeFrame();
 for(let i=0;i<8;i++)await new Promise(resolve=>setImmediate(resolve));
 assert.equal(lab.requests.filter(r=>r.name==='take').length,1);
});

test('old AutoFill flag does not trigger repeated empty-queue HTTP requests',async()=>{
 const lab=makeLab([]);
 lab.state.settings.autoFill=true;
 lab.ctx.api=async(name,body)=>{
  lab.requests.push({name,body});
  if(name==='take'&&body.allowOverlap){const e=new Error('MAPA programado');e.status=409;throw e}
  if(name==='take')return {track:lab.selected,entry:lab.entry('current-song')};
  if(name==='native-program?status=1')return {
   playing:lab.engine.mode==='playing',session:'sessao-1',currentEntry:'current-song',
   elapsedSec:109,durationSec:120,remainingSec:11
  };
  if(body?.action==='play')return {session:'sessao-1'};
  return {ok:true};
 };
 await lab.engine.nativePlayPause();
 for(let i=0;i<4;i++){
  lab.engine.nativeFrame();
  for(let j=0;j<8;j++)await new Promise(resolve=>setImmediate(resolve));
 }
 assert.equal(lab.requests.filter(r=>r.name==='take'&&r.body.allowOverlap).length,0);
});

test('prefetched jingle remains exposed for the visible grade until it starts',async()=>{
 const lab=makeLab([{id:'vinheta-id',trackId:'vinheta',source:'Bloco musical'}]);
 lab.ctx.api=async(name,body)=>{
  lab.requests.push({name,body});
  if(name==='native-program'&&!body)return {supported:true,devices:[{id:'placa-a',name:'USB'}]};
  if(name==='take')return body.allowOverlap?{track:{id:'vinheta',title:'Vinheta da Catarina',kind:'jingle',duration:12},entry:lab.entry('vinheta-id')}:{track:lab.selected,entry:lab.entry('song-id')};
  if(body?.action==='play'||body?.action==='enqueue')return {session:'sessao-1'};
  if(name==='native-program?status=1')return {playing:lab.engine.mode==='playing',session:'sessao-1',currentEntry:'song-id',elapsedSec:95,durationSec:120,remainingSec:25};
  return {ok:true};
 };
 await lab.engine.nativePlayPause();lab.engine.nativeFrame();
 for(let i=0;i<8;i++)await new Promise(resolve=>setImmediate(resolve));
 assert.equal(lab.ctx.window.catarinaNativeOfficialPending?.entry.id,'vinheta-id',JSON.stringify(lab.requests));
 assert.equal(lab.ctx.window.catarinaNativeOfficialPending?.track.kind,'jingle');
});

test('normal playlist completion never generates a WASAPI hardware failure banner',async()=>{
 const lab=makeLab();
 lab.ctx.api=async(name,body)=>{
  lab.requests.push({name,body});
  if(name==='take'){const e=new Error('fila vazia');e.status=409;throw e}
  if(name==='native-program'&&!body)return {supported:true,devices:[{id:'placa-a',name:'USB'}]};
  return {ok:true};
 };
 await lab.engine.nativePlayPause();
 assert.equal(lab.engine.mode,'stopped');
 assert.equal(lab.messages.some(m=>m.includes('parado após falha')),false);
});

test('failed physical start restores exact taken entry before retry',async()=>{
 const lab=makeLab();
 lab.ctx.api=async(name,body)=>{
  lab.requests.push({name,body});
  if(name==='take')return {track:lab.selected,entry:lab.entry('taken-id')};
  if(name==='native-program'&&!body)return {supported:true,devices:[{id:'placa-a',name:'USB'}]};
  if(body?.action==='play')throw new Error('placa indisponível');
  if(body?.action==='restore')return {ok:true,restored:true};
  return {ok:true};
 };
 await lab.engine.nativePlayPause();
 const restore=lab.requests.find(r=>r.body?.action==='restore');
 assert.equal(restore?.body.entryId,'taken-id');
 assert.equal(restore?.body.trackId,'first');
});

test('operator releases prepared jingle before inserting PAUSA after currently playing song',async()=>{
 const lab=makeLab([{id:'after-vinheta',trackId:'song2',source:'manual'}]);
 let started=false;
 lab.ctx.api=async(name,body)=>{
  lab.requests.push({name,body});
  if(name==='native-program'&&!body)return {supported:true,devices:[{id:'placa-a',name:'USB'}]};
  if(name==='take')return body.allowOverlap?{track:{id:'jingle1',title:'Vinheta 10 segundos',kind:'jingle',duration:10},entry:lab.entry('prepared-jingle')}:{track:lab.selected,entry:lab.entry('current-song')};
  if(name==='native-program?status=1')return {playing:lab.engine.mode==='playing',session:'sessao-1',currentEntry:'current-song',elapsedSec:110,durationSec:120,remainingSec:10};
  if(body?.action==='play'||body?.action==='enqueue')return {session:'sessao-1',queued:true};
  if(body?.action==='unqueue'){
   lab.state.queue.unshift({id:'prepared-jingle',trackId:'jingle1',source:'Musical'});
   return {ok:true,restored:true};
  }
  return {ok:true};
 };
 await lab.engine.nativePlayPause();
 lab.engine.nativeFrame();for(let i=0;i<8;i++)await new Promise(resolve=>setImmediate(resolve));
 assert.equal(lab.ctx.window.catarinaNativeOfficialPending?.entry.id,'prepared-jingle');
 await lab.engine.nativeReleasePrepared();
 assert.equal(lab.ctx.window.catarinaNativeOfficialPending,null);
 assert.equal(lab.state.queue[0].id,'prepared-jingle');
 assert.ok(lab.requests.some(r=>r.body?.action==='unqueue'&&r.body.entryId==='prepared-jingle'));
});

test('two rapid grade edits are serialized so prefetch cannot reorder them',async()=>{
 const lab=makeLab();const sequence=[];let finishFirst;
 const hold=new Promise(resolve=>{finishFirst=resolve});
 const first=lab.engine.nativeWithQueueEdit(async()=>{sequence.push('first start');await hold;sequence.push('first finish')});
 const second=lab.engine.nativeWithQueueEdit(async()=>{sequence.push('second start');sequence.push('second finish')});
 await new Promise(resolve=>setImmediate(resolve));
 assert.deepEqual(sequence,['first start']);
 finishFirst();await Promise.all([first,second]);
 assert.deepEqual(sequence,['first start','first finish','second start','second finish']);
});

test('manual edit recovers a next song reserved by Qt before the browser saw it',async()=>{
 const lab=makeLab([{id:'song-after',trackId:'song-after'}]);
 const order=[];
 lab.ctx.api=async(name,body)=>{
  lab.requests.push({name,body});
  if(name==='take')return {track:lab.selected,entry:lab.entry('on-air')};
  if(body?.action==='play')return {session:'sessao-1'};
  if(name==='native-program?status=1')return {playing:lab.engine.mode==='playing',session:'sessao-1',currentEntry:'on-air',nextEntry:'reserved-song',pending:{entry:lab.entry('reserved-song'),track:{id:'music-reserved',kind:'music',title:'Já preparada'}}};
  if(body?.action==='unqueue'){order.push('unqueue');return {ok:true,restored:true}}
  return {ok:true};
 };
 await lab.engine.nativePlayPause();
 assert.equal(lab.ctx.window.catarinaNativeOfficialPending??null,null,'o browser ainda nao viu a pre-carga Qt');
 await lab.engine.nativeWithQueueEdit(async()=>{order.push('edit');return true});
 assert.deepEqual(order,['unqueue','edit'],'deve liberar a faixa fisica antes de mudar a fila');
 assert.equal(lab.engine.active.entry.id,'on-air','edicao nao interrompe musica no ar');
 assert.equal(lab.ctx.window.catarinaNativeOfficialPending??null,null);
 assert.equal(lab.requests.some(r=>r.body?.action==='stop'),false,'nao fechar saida WASAPI ao editar');
});

test('studio learns about a detached Qt reservation in the progress poll',async()=>{
 const lab=makeLab([{id:'reserved-song',trackId:'music-reserved'}]);
 lab.ctx.api=async(name,body)=>{
  lab.requests.push({name,body});
  if(name==='take')return {track:lab.selected,entry:lab.entry('on-air')};
  if(body?.action==='play')return {session:'sessao-1'};
  if(name==='native-program?status=1')return {playing:lab.engine.mode==='playing',session:'sessao-1',currentEntry:'on-air',nextEntry:'reserved-song',pending:{entry:lab.entry('reserved-song'),track:{id:'music-reserved',kind:'music'}},elapsedSec:31,durationSec:120,remainingSec:89};
  return {ok:true};
 };
 await lab.engine.nativePlayPause();
 assert.equal(lab.ctx.window.catarinaNativeOfficialPending??null,null);
 lab.engine.nativeFrame();
 for(let i=0;i<10;i++)await new Promise(resolve=>setImmediate(resolve));
 assert.equal(lab.ctx.window.catarinaNativeOfficialPending?.entry.id,'reserved-song');
 assert.equal(lab.engine.active.entry.id,'on-air');
});

test('fim natural da fila retoma quando o TXT seguinte chega, mas STOP manual bloqueia',async()=>{
 const lab=makeLab([{id:'ultimo-hoje',trackId:'musica-hoje'}]);
 let physicalEnded=false;
 lab.ctx.api=async(name,body)=>{
  lab.requests.push({name,body});
  if(name==='take'){
   const entry=lab.state.queue.shift();
   if(!entry){const error=new Error('fila vazia');error.status=409;throw error}
   return {entry,track:{id:entry.trackId,kind:'music',title:'Música',duration:120}};
  }
  if(name==='native-program?status=1')return physicalEnded?{playing:false,currentEntry:'',paused:false}:{playing:false};
  if(body?.action==='play')return {session:'sessao-1'};
  return {ok:true};
 };
 await lab.engine.nativePlayPause();
 assert.equal(lab.engine.mode,'playing');
 physicalEnded=true;
 lab.engine.nativeFrame();
 for(let i=0;i<12;i++)await new Promise(resolve=>setImmediate(resolve));
 assert.equal(lab.engine.mode,'stopped','depois de drenar, a fila pode aguardar um novo TXT');
 assert.equal(lab.state.queue.length,0);
 assert.equal(await lab.engine.nativeResumeAfterRefill(),false,'nao tentar PLAY sem arquivo');
 lab.state.queue.push({id:'primeiro-amanha',trackId:'musica-amanha'});
 assert.equal(await lab.engine.nativeResumeAfterRefill(),true,'fim natural permite retomar o TXT');
 assert.equal(lab.engine.active.entry.id,'primeiro-amanha');
 lab.engine.nativeStop();
 lab.state.queue.push({id:'outro-amanha',trackId:'musica-seguinte'});
 assert.equal(await lab.engine.nativeResumeAfterRefill(),false,'STOP manual desarma retomada');
});
