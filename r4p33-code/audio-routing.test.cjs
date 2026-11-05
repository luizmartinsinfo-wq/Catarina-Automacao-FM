'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');
let scans=0,starts=0,sinkChanges=0;
class FakeAudio{
 constructor(){this.paused=true}
 addEventListener(){}
 async setSinkId(id){this.sinkId=id;sinkChanges++}
 async play(){this.paused=false;starts++}
 pause(){this.paused=true}
}
const navigator={mediaDevices:{addEventListener(){},async enumerateDevices(){scans++;return [{kind:'audiooutput',deviceId:'usb'}]}}};
const document={addEventListener(){}};
const context=vm.createContext({Audio:FakeAudio,navigator,document,console});
vm.runInContext(fs.readFileSync('web/routing.js','utf8'),context);
const AudioRoutes=vm.runInContext('AudioRoutes',context);
const routes=new AudioRoutes({createMediaStreamDestination:()=>({stream:{}})},()=>{});
(async()=>{
 await routes.start('official',{officialDevice:'usb'});
 assert.equal(scans,1);assert.equal(starts,1);assert.equal(sinkChanges,1);
 await routes.start('official',{officialDevice:'usb'});
 assert.equal(scans,1,'same sink must not enumerate again');
 assert.equal(starts,1,'already playing sink must not restart on next song');
 routes.stop('official');await routes.start('official',{officialDevice:'usb'});
 assert.equal(starts,2,'stopped sink can be resumed');
 routes.lost.add('official');await routes.start('official',{officialDevice:'usb'});
 assert.equal(scans,2,'known lost sink must be revalidated');
 console.log('PASS: stable output avoids device scans/restarts; lost output is checked.');
})().catch(e=>{console.error(e);process.exitCode=1});
