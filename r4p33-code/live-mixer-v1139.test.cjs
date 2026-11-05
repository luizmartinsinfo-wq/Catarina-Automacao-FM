const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const vm=require('node:vm');

function boot(options={}){
 const nodes=new Map(),changes=[];
 function element(id){
  if(!nodes.has(id)){
   const events={};
   nodes.set(id,{
    id,value:'',dataset:{},style:{width:'',properties:new Map(),setProperty(k,v){this.properties.set(k,v)},getPropertyValue(k){return this.properties.get(k)||''},removeProperty(k){this.properties.delete(k)}},parentElement:{classList:{toggle(){}}},
    classList:{toggle(){}},innerHTML:'',textContent:'',listeners:events,
    addEventListener(name,fn){events[name]=fn},closest(selector){return selector==='.live-mixer-strip'?{classList:{toggle(){}}}:selector==='.mixer-panel'?element('mixerPanel'):selector==='.studio-canvas.layout-custom'&&options.custom?element('customCanvas'):null},querySelector(selector){if(id==='mixerPanel'&&selector==='.module-body')return {clientHeight:options.bodyHeight??270};if(id==='liveMixer'&&selector==='.live-mixer-foot')return {offsetHeight:42};if(id==='liveMixer'&&selector==='.live-mixer-grid')return element('fakeGrid');return null},
    setAttribute(){},replaceChildren(){},append(){},
   });
  }
  return nodes.get(id);
 }
 const engine={nativeOfficial:true,active:{track:{kind:'music'}},ctx:null,gradeFaded:false,gradeFadeSeconds:2,applySettings(){changes.push('apply')}};
 const context={
  engine,state:null,window:{},performance:{now:()=>2000},
  $:element,localStorage:{getItem:key=>options.vertical&&key==='catarina-mixer-orientation'?'vertical':null,setItem(){}},navigator:{},
  getComputedStyle:()=>({gridTemplateColumns:'90px 90px 90px'}),
  ResizeObserver:class{observe(){}},requestAnimationFrame(callback){callback()},setInterval(){},renderAll(){},renderOutputSelectors(){},
  currentView:'studio',detectedOutputs:[],document:{activeElement:null,createElement:()=>element('generated')},
 };
 vm.runInNewContext(fs.readFileSync(path.join(__dirname,'web/live-mixer.js'),'utf8'),context);
 return {context,engine,element,changes};
}

test('medidores WASAPI de GERAL/GRADE, BOTÕES e PRÉ-ESCUTA usam sinais separados',()=>{
 const {context,element}=boot();
 context.window.catarinaNativeOfficialLevels={left:0.1,right:0.1,at:1950};
 context.window.catarinaNativeButtonsLevels={left:0.6,right:0.6,at:1950};
 context.window.catarinaNativeButtonsActive=true;
 context.window.catarinaNativeCueLevels={left:0,right:0,at:1950};
 context.window.catarinaNativeCueActive=true;
 context.window.catarinaMixer.updateMeters();
 assert.equal(element('meter').style.width,'21.0%');
 assert.equal(element('mixGradeLevel').style.width,'21.0%');
 assert.equal(element('mixButtonsLevel').style.width,'100.0%');
 assert.equal(element('mixCueLevel').style.width,'0.0%');
 assert.equal(element('mixVoiceLevel').style.width,'0.0%');
});

test('R4P7: VU da GRADE acompanha o fade e o MUTE, mas nao cai quando AR e silenciado',()=>{
 const {context,engine,element}=boot();
 const settings={master:0,gradeVolume:1,buttonsVolume:1,cueVolume:1,voiceVolume:1,bed:1};
 context.state={settings};
 let fade=1;
 engine.nativeGradeFactor=()=>fade;
 context.window.catarinaNativeOfficialSourceLevels={left:.2,right:.2,at:1950};
 context.window.catarinaNativeOfficialLevels={left:0,right:0,at:1950}; // AR em 0%.
 const check=(expectedGrade)=>{
  context.window.catarinaMixer.updateMeters();
  assert.equal(element('mixGradeLevel').style.width,expectedGrade);
  assert.equal(element('meter').style.width,'0.0%');
 };
 check('42.0%'); // A GRADE tem sinal mesmo com AR fechado.
 fade=.5;check('21.0%'); // Fade a meio caminho.
 fade=0;check('0.0%'); // Fade completo.
 fade=1;settings.gradeVolume=.5;check('21.0%'); // Fader independente.
 element('mutegrade').listeners.click();check('0.0%');
 assert.equal(context.window.catarinaMixer.gainFactor('official'),1);
});

test('indicador de locução WASAPI só acende durante voz ou notícia',()=>{
 const {context,engine,element}=boot();
 context.window.catarinaNativeOfficialLevels={left:0.2,right:0.2,at:1950};
 engine.active.track.kind='news';
 context.window.catarinaMixer.updateMeters();
 assert.equal(element('mixVoiceLevel').style.width,'42.0%');
 engine.active.track.kind='music';
 context.window.catarinaMixer.updateMeters();
 assert.equal(element('mixVoiceLevel').style.width,'0.0%');
});

test('volume e MUTE notificam os motores WASAPI de botões e pré-escuta',()=>{
 const {context,element,changes}=boot();
 context.state={settings:{buttonsVolume:0.8,cueVolume:0.8,master:1,gradeVolume:1,voiceVolume:1,bed:1}};
 let cart=0,cue=0;
 context.window.catarinaNativeCartSyncVolume=()=>cart++;
 context.window.catarinaNativeCueSyncVolume=()=>cue++;
 element('mixButtons').value='35';
 element('mixButtons').listeners.input();
 assert.equal(context.state.settings.buttonsVolume,0.35);
 assert.deepEqual([cart,cue],[1,1]);
 element('mutecue').listeners.click();
 assert.equal(context.window.catarinaMixer.gainFactor('cue'),0);
 assert.deepEqual([cart,cue],[2,2]);
 assert.equal(changes.length,2);
});

test('R4P28: AUXILIAR tem fader/MUTE independente e aceita identificação personalizada',()=>{
 const {context,element}=boot();
 context.state={settings:{master:1,gradeVolume:1,buttonsVolume:.7,cueVolume:.8,auxVolume:.6,voiceVolume:1,bed:1,outputLabels:{official:'TRANSMISSÃO',aux:'RETORNO 2'}}};
 context.window.catarinaMixer.render();
 assert.equal(element('mixAux').value,'60');
 assert.equal(element('mixAux').title,'Volume RETORNO 2: 60%');
 assert.equal(element('master').title,'Volume TRANSMISSÃO: 100%');
 element('mixAux').value='25';
 element('mixAux').listeners.input();
 assert.equal(context.state.settings.auxVolume,.25);
 assert.equal(context.state.settings.buttonsVolume,.7);
 element('muteaux').listeners.click();
 assert.equal(context.window.catarinaMixer.gainFactor('aux'),0);
 assert.equal(context.window.catarinaMixer.gainFactor('buttons'),1);
 context.window.catarinaNativeAuxActive=true;
 context.window.catarinaNativeAuxSourceLevels={left:.2,right:.2,at:1950};
 context.window.catarinaMixer.updateMeters();
 assert.equal(element('mixAuxLevel').style.width,'42.0%');
 assert.equal(element('mixButtonsLevel').style.width,'0.0%');
});

test('orientacao vertical continua vertical mesmo com painel compacto e pode voltar a horizontal',()=>{
 const {element}=boot({vertical:true,custom:true,bodyHeight:230});
 const panel=element('liveMixer'),orientation=element('mixerOrientation');
 assert.equal(orientation.value,'vertical');
 assert.equal(panel.dataset.orientation,'vertical');
 assert.equal(panel.style.getPropertyValue('--mixer-fader-height'),'72px');
 orientation.value='horizontal';
 orientation.listeners.change();
 assert.equal(panel.dataset.orientation,'horizontal');
 assert.equal(panel.style.getPropertyValue('--mixer-fader-height'),'');
 orientation.value='vertical';
 orientation.listeners.change();
 assert.equal(panel.dataset.orientation,'vertical');
});
