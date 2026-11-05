const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const vm=require('node:vm');
const read=name=>fs.readFileSync(path.join(__dirname,name),'utf8');

test('AR controls the on-air output, while individual faders and separate cue device remain independent',()=>{
 const app=read('web/app.js');
 assert.match(read('web/live-mixer.js'),/label:'AR'/);
 assert.match(app,/overlayMasterGain\.gain\.setTargetAtTime\(shared\(this\.overlayOnAux\?'aux':'buttons'\)\?main:1/);
 assert.match(app,/cueMasterGain\.gain\.setTargetAtTime\(shared\('cue'\)\?main:1/);
 assert.match(app,/this\.mixerMeters\.buttons\.node\)\.connect\(this\.overlayMasterGain\)/);
 assert.match(app,/this\.mixerMeters\.cue\.node\)\.connect\(this\.cueMasterGain\)/);
 assert.match(read('web/native-cart-integration.js'),/target\.device===settings\.wasapiOfficialDevice/);
 assert.match(read('web/native-audio-lab.js'),/settings\.wasapiCueDevice===settings\.wasapiOfficialDevice/);
 assert.match(read('web/native_program_official.js'.replace('_program_','-program-')),/sourceRmsLeft/);
});

test('top on-air VU includes only native sources on the same physical plate',()=>{
 let now=1000;
 const sandbox={window:{},performance:{now:()=>now},state:{settings:{wasapiOfficialDevice:'ar',wasapiCueDevice:'fone'}}};
 vm.runInNewContext(read('web/on-air-vu-r4p5.js'),sandbox);
 const onAir=sandbox.window.catarinaOnAirNativeLevels;
 sandbox.window.catarinaNativeOfficialLevels={left:.2,right:.3,at:now};
 sandbox.window.catarinaNativeButtonsActive=true;
 sandbox.window.catarinaNativeButtonsDevice='ar';
 sandbox.window.catarinaNativeButtonsLevels={left:.4,right:.5,at:now};
 sandbox.window.catarinaNativeCueActive=true;
 sandbox.window.catarinaNativeCueLevels={left:.9,right:.9,at:now};
 const mixed=onAir({nativeOfficial:true});
 assert.ok(Math.abs(mixed.left-Math.hypot(.2,.4))<1e-9);
 assert.ok(Math.abs(mixed.right-Math.hypot(.3,.5))<1e-9);
 sandbox.window.catarinaNativeButtonsDevice='outra';
 assert.ok(Math.abs(onAir({nativeOfficial:true}).left-.2)<1e-9);
 now+=2000;
 assert.equal(onAir({nativeOfficial:true}).left,0);
 assert.equal(onAir({nativeOfficial:false}),null);
});

test('future GRADE and MAPA both persist reorder/remove without TXT writes',()=>{
 const programming=read('web/programming.js'),operator=read('web/future-grade-operator-r4p5.js');
 assert.match(programming,/data-plan-remove-item/);
 assert.match(programming,/draggable=/);
 assert.match(operator,/application\/x-catarina-future-grade/);
 assert.match(operator,/\['GRADE','MAPA'\]\.includes\(block\?\.source\)/);
 assert.match(operator,/api\('plan-block\/live-edit'/);
 assert.match(operator,/TXT original preservado/);
 assert.match(operator,/silent:true/);
 assert.doesNotMatch(operator,/confirmChange\(/);
 assert.match(operator,/event\.key!=='Delete'/);
});
