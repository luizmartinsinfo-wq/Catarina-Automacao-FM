'use strict';
// The Web Audio graph has no connection to ctx.destination. Each bus has its
// own MediaStream + HTML audio sink. The operator can intentionally route
// several buses to the same physical output (they remain separate gain buses).
class AudioRoutes {
 constructor(ctx,onLost){
  this.ctx=ctx;this.onLost=onLost;this.devices=[];this.buses={};this.watchBusy=false;this.lost=new Set();this.missing=new Set();this.rescanTimer=null;this.scanFailed=false;
  for(const name of ['official','buttons','cue','aux']){const destination=ctx.createMediaStreamDestination(),audio=new Audio();audio.srcObject=destination.stream;audio.autoplay=false;this.buses[name]={destination,audio,id:null};audio.addEventListener('error',()=>onLost(name,'A saída de áudio deixou de funcionar.'))}
  navigator.mediaDevices?.addEventListener('devicechange',()=>this.checkDevices());
 }
 key(name){return {official:'officialDevice',buttons:'buttonsDevice',cue:'cueDevice',aux:'auxDevice'}[name]}
 label(name){return {official:'OFICIAL',buttons:'BOTÕES',cue:'PRÉ-ESCUTA',aux:'AUXILIAR'}[name]}
 async enumerate(authorize=false){
  if(!navigator.mediaDevices?.enumerateDevices)throw new Error('Este navegador não permite listar as placas de áudio. Atualize o Microsoft Edge ou Chrome.');
  if(authorize){const stream=await navigator.mediaDevices.getUserMedia({audio:true});stream.getTracks().forEach(t=>t.stop())}
  this.devices=(await navigator.mediaDevices.enumerateDevices()).filter(d=>d.kind==='audiooutput');return this.devices;
 }
 concrete(id){return !!id&&!['default','communications'].includes(id)}
 async validateCue(config){
  const id=config.cueDevice||'';if(!id)return;
  await this.enumerate();if(!this.devices.some(d=>d.deviceId===id))throw new Error('A saída escolhida para pré-escuta não está disponível.');
 }
 async route(name,config){
  const bus=this.buses[name],id=config[this.key(name)]||'';
  // Keep the already-selected sink through consecutive songs. Re-enumerating
  // Windows devices before every MP3 introduces an asynchronous delay and can
  // disturb Bluetooth/USB drivers during an otherwise seamless transition.
  // The devicechange watcher still validates hotplug/disconnection events.
  if(bus.id===id&&!this.lost.has(name))return;
  if(name==='cue')await this.validateCue(config);
  else if(id){await this.enumerate();if(!this.devices.some(d=>d.deviceId===id))throw new Error('Saída '+this.label(name)+' não encontrada. A reprodução não foi desviada para outra placa.')}
  if(id&&!bus.audio.setSinkId)throw new Error('Este navegador não oferece seleção de saídas. Atualize o Edge ou Chrome.');
  if(bus.id!==id){try{if(bus.audio.setSinkId)await bus.audio.setSinkId(id);else if(id)throw new Error('indisponível');bus.id=id}catch{bus.audio.pause();throw new Error('Não foi possível ativar a placa da saída '+this.label(name)+'. Confira a permissão e a conexão.')}}
  this.lost.delete(name);this.missing.delete(name);
 }
 async start(name,config){const bus=this.buses[name];await this.route(name,config);if(!bus.audio.paused)return;try{await bus.audio.play()}catch{bus.audio.pause();throw new Error('O navegador bloqueou a saída '+this.label(name)+'. Clique novamente para autorizar o áudio.')}}
 async apply(config){
  for(const name of ['official','buttons','cue','aux'])await this.route(name,config)
 }
 stop(name){this.buses[name].audio.pause()}
 async checkDevices(){
  if(this.watchBusy)return;this.watchBusy=true;
  try{
   await this.enumerate();this.scanFailed=false;let confirmNeeded=false;
   for(const name of ['official','buttons','cue','aux']){
    const b=this.buses[name];
    if(b.id&&!this.devices.some(d=>d.deviceId===b.id)){
     // Bluetooth/USB profile changes may briefly omit a live output. One
     // missing scan is not enough evidence to terminate a broadcast.
     if(!this.missing.has(name)){this.missing.add(name);confirmNeeded=true}
     else if(!this.lost.has(name)){this.lost.add(name);b.audio.pause();this.onLost(name,'A placa da saída '+this.label(name)+' foi desconectada.')}
    }else{this.missing.delete(name);this.lost.delete(name)}
   }
   if(confirmNeeded&&!this.rescanTimer)this.rescanTimer=setTimeout(()=>{this.rescanTimer=null;void this.checkDevices()},850);
  }catch(e){
   // enumerateDevices can fail on a transient Windows permission/driver
   // response while existing streams remain valid. Never mute any channel
   // on a failed scan; a real media sink error has its own error handler.
   this.missing.clear();
   if(!this.scanFailed){this.scanFailed=true;console.warn('Não foi possível verificar as saídas; reprodução preservada.',e)}
  }finally{this.watchBusy=false}
 }
}
let detectedOutputs=[];
async function detectOutputs(authorize=false){
 if(!navigator.mediaDevices)throw new Error('A seleção de placas requer Edge ou Chrome atualizado.');
 if(authorize){const stream=await navigator.mediaDevices.getUserMedia({audio:true});stream.getTracks().forEach(t=>t.stop())}
 detectedOutputs=(await navigator.mediaDevices.enumerateDevices()).filter(d=>d.kind==='audiooutput');renderOutputSelectors();return detectedOutputs;
}
function renderOutputSelectors(){
 if(!state)return;
 for(const [name,key] of [['Official','officialDevice'],['Buttons','buttonsDevice'],['Cue','cueDevice'],['Aux','auxDevice']]){const select=$('route'+name);if(!select)continue;const selected=select.dataset.dirty==='1'?select.value:state.settings[key];const list=detectedOutputs.filter(d=>!['default','communications'].includes(d.deviceId));select.innerHTML=`<option value="">Padrão do Windows</option>`+list.map((d,i)=>`<option value="${esc(d.deviceId)}">${esc(d.label||'Saída de áudio '+(i+1))}</option>`).join('');if(selected&&!list.some(d=>d.deviceId===selected))select.insertAdjacentHTML('beforeend',`<option value="${esc(selected)}">Placa salva · indisponível ou sem permissão</option>`);select.value=selected||''}
 $('setButtonsVolume').value=Math.round(state.settings.buttonsVolume*100);$('setCueVolume').value=Math.round(state.settings.cueVolume*100);$('setAuxVolume').value=Math.round(state.settings.auxVolume*100);
 const explicit=detectedOutputs.filter(d=>!['default','communications'].includes(d.deviceId));$('outputDeviceHint').textContent=explicit.length?`${explicit.length} saída(s) identificada(s). Você pode usar a mesma placa nas 4 saídas ou escolher placas diferentes.`:'Clique em Identificar placas e autorize a identificação dos dispositivos. Também pode usar o dispositivo padrão do Windows.';
 renderRouteSummary();
}
function renderRouteSummary(){if(!state)return;for(const [el,key] of [['officialRoute','officialDevice'],['buttonsRoute','buttonsDevice'],['cueRoute','cueDevice'],['auxRoute','auxDevice']]){const id=state.settings[key],device=detectedOutputs.find(d=>d.deviceId===id);if($(el))$(el).textContent=device?.label||(id?'Placa configurada':'Padrão do Windows')}}
document.addEventListener('change',e=>{if(/^route(Official|Buttons|Cue|Aux)$/.test(e.target.id))e.target.dataset.dirty='1'});
