'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');

(async()=>{
 const source=fs.readFileSync('web/programming.js','utf8');
 const start=source.indexOf('class DurationProbe {'),end=source.indexOf('\nlet metadataProbe=',start);
 assert.ok(start>=0&&end>start,'the metadata scanner must be present');
 const state={settings:{gradeBlockMinutes:15,mapBlockMinutes:6},tracks:[
  {id:'trackQueued',duration:180},
  {id:'trackFuture',duration:0},
  {id:'trackCommercial',duration:0}
 ],queue:[{trackId:'trackQueued'}]};
 const txtPlanWindow={blocks:[
  {source:'GRADE',trackIds:['@MUSICA'],chosenTrackIds:['trackFuture']},
  {source:'MAPA',trackIds:['trackCommercial'],chosenTrackIds:['']}
 ]};
 const saved=[];let refreshed=0;
 const context=vm.createContext({
  state,txtPlanWindow,
  track:id=>state.tracks.find(t=>t.id===id),
  api:async(path,body)=>{assert.equal(path,'durations');saved.push(...body.items);return {}},
  refreshPlanWindow:async()=>{refreshed++},
  toast:()=>{throw Error('Unexpected warning')}
 });
 vm.runInContext(source.slice(start,end)+'\nthis.Probe=DurationProbe;',context);
 const probe=new context.Probe();
 probe.metadata=async id=>id==='trackFuture'?240:120;
 probe.schedule();
 for(let i=0;i<20&&probe.running;i++)await new Promise(resolve=>setTimeout(resolve,2));
 assert.deepEqual(saved.map(item=>item.id).sort(),['trackCommercial','trackFuture'],'future TXT files must be measured before they enter the queue');
 assert.equal(refreshed,1,'the preview must recalculate with the newly detected durations');
 assert.equal(state.tracks[1].duration,240);
 console.log('PASS: future GRADE/MAPA MP3 metadata is measured and recalculates previews.');
})().catch(e=>{console.error(e);process.exitCode=1});
