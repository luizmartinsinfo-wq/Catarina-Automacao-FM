'use strict';
// One owner per deck: a crossfade may have two independent stamps. A stamp is
// mixed into OFICIAL, never into the cart bus, and never re-triggers per loop.
class DeckStamp{
 constructor(engine,deck){
  this.engine=engine;this.deck=deck;this.owner='';this.token=0;this.track=null;this.ready=false;this.fired=false;this.started=false;this.loading=false;this.completed=false;
  this.audio=new Audio();this.audio.preload='auto';this.editGain=engine.ctx.createGain();this.gain=engine.ctx.createGain();engine.ctx.createMediaElementSource(this.audio).connect(this.editGain).connect(this.gain).connect(deck.gain);
  this.segment=new MediaSegment(this.audio,this.editGain,engine.ctx,()=>this.stop('fim'));
  this.audio.addEventListener('ended',()=>{if(this.audio.ended&&this.started)this.stop('fim')});
  this.audio.addEventListener('error',()=>{if(this.started)this.fail()});
 }
 valid(){return !!this.owner&&this.owner===this.deck.entry?.id&&this.deck.started&&!this.deck.logged&&!playbackDone(this.deck)}
 running(){return this.valid()&&this.engine.mode==='playing'&&!this.deck.audio.paused&&this.engine.ctx.state==='running'}
 begin(){
  this.stop('interrompido');this.completed=false;const config=this.deck.track?.stamp;if(!config)return;
  const source=track(config.trackId);if(!source)return;
  this.owner=this.deck.entry.id;this.config=structuredClone(config);this.track=structuredClone(source);this.ready=false;this.fired=false;this.started=false;const token=++this.token;
  this.gain.gain.setValueAtTime(this.config.gain,this.engine.ctx.currentTime);
  this.segment.prepare(this.track,'/api/media/'+encodeURIComponent(source.id)).then(()=>{if(token!==this.token)return;this.ready=true;this.tick()}).catch(()=>{if(token===this.token)this.fail()});
 }
 tick(){if(this.ready&&!this.fired&&this.running()&&playbackElapsed(this.deck)>=this.config.at){this.fired=true;this.playAtPoint()}else if(this.ready&&this.fired&&!this.started&&!this.loading&&this.running())this.playAtPoint()}
 async playAtPoint(){
  if(this.loading||!this.running())return;this.loading=true;const token=this.token;
  try{
   const late=Math.max(0,playbackElapsed(this.deck)-this.config.at),length=this.segment.end-this.segment.start;
   if(late>=length){this.stop('interrompido');return}
   if(late>.15){this.audio.currentTime=this.segment.start+late;await this.segment.waitEvent('seeked',()=>!this.audio.seeking)}
   if(token!==this.token||!this.running())return;
   await this.audio.play();if(token!==this.token)return;if(!this.running()){this.audio.pause();return}
   this.started=true;this.deck.stampDuckGain.gain.setTargetAtTime(this.config.duck,this.engine.ctx.currentTime,.025);
   this.engine.event('inicio',this.track,'carimbo','Carimbo de '+codedTitle(this.deck.track));this.updateStatus();
  }catch{if(token===this.token)this.fail()}finally{if(token===this.token)this.loading=false}
 }
 pause(){if(this.track&&this.started)this.audio.pause()}
 async resume(){if(!this.valid())return;if(this.started&&this.audio.paused){const token=this.token;try{await this.audio.play();if(token!==this.token)return;if(!this.running())this.audio.pause()}catch{if(token===this.token)this.fail()}}else this.tick()}
 stop(action='interrompido'){
  this.token++;const t=this.track,started=this.started;this.completed=action==='fim'&&started;this.segment.stop();this.audio.pause();this.owner='';this.track=null;this.ready=false;this.started=false;this.fired=false;this.loading=false;
  this.deck.stampDuckGain.gain.setTargetAtTime(1,this.engine.ctx.currentTime,.05);
  if(t&&(started||action==='erro'))this.engine.event(action,t,'carimbo','Carimbo de '+codedTitle(this.deck.track));this.updateStatus();
 }
 fail(){this.stop('erro');toast('Não foi possível tocar o carimbo. O áudio principal continua.',true)}
 updateStatus(){renderStampIndicators(this.engine)}
}

function renderStampIndicators(engine){
 const banner=$('stampLive'),badge=$('deckAStamp');if(!banner||!badge)return;
 const current=engine.active,st=current?.stamp,config=current?.track?.stamp;
 if(!config||!current?.track||playbackDone(current)){
  banner.hidden=true;badge.hidden=true;return;
 }
 const source=track(config.trackId),name=source?.title||'vinheta configurada';
 const onAir=!!st?.started&&engine.mode==='playing'&&!st.audio.paused;
 const finished=!!st?.completed;
 const status=onAir?'CARIMBO NO AR':finished?'CARIMBO APLICADO':'MÚSICA COM CARIMBO';
 const detail=onAir?'Reproduzindo '+name:finished?'Vinheta executada · '+name:'Vinheta '+name+' · entrada em '+editTime(config.at);
 banner.hidden=false;banner.classList.toggle('stamp-on-air',onAir);banner.classList.toggle('stamp-finished',finished);
 banner.textContent='⌖ '+status+' · '+detail;
 badge.hidden=false;badge.classList.toggle('stamp-on-air',onAir);badge.textContent='⌖ '+status;
}

function openStampEditor(t){
 $('editStampTrack').innerHTML=options(state.tracks.filter(s=>s.kind==='jingle'&&s.id!==t.id),'Sem carimbo');$('editStampTrack').value=t.stamp?.trackId||'';$('editStampAt').value=t.stamp?.at??0;$('editStampGain').value=Math.round((t.stamp?.gain??1)*100);$('editStampDuck').value=Math.round((t.stamp?.duck??.5)*100);renderStampPoint();
}
function stampDraft(){
 const id=$('editStampTrack').value;if(!id)return null;
 const at=Number($('editStampAt').value),gain=Number($('editStampGain').value)/100,duck=Number($('editStampDuck').value)/100,edit=audioEditor.draft();
 const length=trackDuration({duration:audioEditor.sourceDuration,edit});
 if(!Number.isFinite(at)||at<0||(length>0&&at>=length)||!Number.isFinite(gain)||gain<0||gain>2||!Number.isFinite(duck)||duck<0||duck>1)throw new Error('Confira o ponto e os volumes do carimbo. Ele deve começar dentro do trecho do áudio.');
 return {trackId:id,at,gain,duck};
}
function renderStampPoint(){if(!$('editStampPoint'))return;const at=Number($('editStampAt').value)||0;$('editStampPoint').textContent=editTime(at)+' após o início do trecho';}
document.addEventListener('input',e=>{if(e.target.id==='editStampAt')renderStampPoint()});
document.addEventListener('click',e=>{if(e.target.closest('#editStampMark')){const cursor=audioEditor.ownsPreview&&engine.previewTrack?.id===audioEditor.id?engine.preview.currentTime:audioEditor.cursor;$('editStampAt').value=Math.max(0,cursor-Number($('editAudioIn').value)).toFixed(2);renderStampPoint()}});
