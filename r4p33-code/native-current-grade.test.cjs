const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');

async function main() {
  const tracks = [
    {id:'m1',title:'Música 1',path:'C:\\radio\\m1.mp3',kind:'music'},
    {id:'m2',title:'Música 2',path:'C:\\radio\\m2.mp3',kind:'music'},
  ];
  const state = {
    tracks,
    queue:[
      {id:'e1',trackId:'m1',blockId:'b1',blockKind:'musical'},
      {id:'ep',trackId:'@PAUSA',blockId:'b1',blockKind:'musical'},
      {id:'e2',trackId:'m2',blockId:'b1',blockKind:'musical'},
    ],
    settings:{transitions:{music:{crossfade:0}}},
  };
  let playing=false,session='',count=0,poll=null;
  const played=[],notices=[];
  const api=async(path,body)=>{
    assert.equal(path,'native-grade-test');
    if(!body)return {playing,session,remainingSec:10,queuedCount:0,paused:false};
    if(body.action==='play'){
      playing=true;session='session-'+(++count);played.push(body.trackId);
      return {ok:true,session};
    }
    if(body.action==='volume')return {ok:true};
    throw Error('Unexpected action '+body.action);
  };
  const context={
    state,api,window:{},document:{getElementById:()=>({value:'80'})},
    setInterval:fn=>{poll=fn;return 1},clearInterval:()=>{poll=null},
  };
  vm.runInNewContext(fs.readFileSync('web/native-current-grade.js','utf8'),context);
  const lab=context.window.catarinaCurrentGradeRehearsal;
  await lab.start({selected:'e1',device:1,onStatus:s=>notices.push(s)});
  assert.deepEqual(played,['m1']);
  assert.equal(lab.hasHold(),false);
  assert.equal(typeof poll,'function');
  playing=false;session='';
  await poll();
  assert.equal(lab.hasHold(),true,'scheduled PAUSA must await manual PLAY');
  assert.match(notices.at(-1),/AGUARDANDO PLAY/);
  await lab.resumeHold();
  assert.deepEqual(played,['m1','m2']);
  assert.equal(lab.hasHold(),false);
  lab.stop();
  console.log('PASS: @PAUSA holds after preceding audio; manual PLAY starts next audio.');
}

main().catch(error=>{console.error(error);process.exitCode=1});
