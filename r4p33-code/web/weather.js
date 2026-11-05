'use strict';

function weatherCondition(code,isDay=true){
 if(code===0)return isDay?['sun','Sol']:['moon','Céu limpo'];
 if(code===1)return isDay?['partly','Poucas nuvens']:['cloud','Poucas nuvens'];
 if(code===2)return ['partly','Parcialmente nublado'];
 if(code===3)return ['cloud','Nublado'];
 if([45,48].includes(code))return ['fog','Nevoeiro'];
 if([51,53,55,56,57].includes(code))return ['rain','Garoa'];
 if([61,63,65,66,67,80,81,82].includes(code))return ['rain','Chuva'];
 if([71,73,75,77,85,86].includes(code))return ['snow','Neve'];
 if([95,96,97,99].includes(code))return ['storm','Trovoadas'];
 return ['unknown','Condição indisponível'];
}

function weatherIcon(kind){
 const cloud='<path d="M6 21a5 5 0 0 1 .5-10 7 7 0 0 1 13-1A5.5 5.5 0 1 1 22 21Z"/>';
 const sun='<circle cx="16" cy="16" r="6"/><path d="M16 2v3m0 22v3M2 16h3m22 0h3M6 6l2 2m16 16 2 2M6 26l2-2M24 8l2-2"/>';
 const shapes={sun,moon:'<path d="M24 23A12 12 0 0 1 10 5a12 12 0 1 0 14 18Z"/>',cloud,partly:'<circle cx="10" cy="9" r="5"/><path d="M10 1v1M1 9h1m2-6 1 1m12-1-1 1"/>'+cloud,rain:cloud+'<path d="m9 25-2 4m10-4-2 4m10-4-2 4"/>',fog:cloud+'<path d="M5 26h22M9 30h15"/>',snow:cloud+'<path d="M8 27h4m-2-2v4m10-2h4m-2-2v4"/>',storm:cloud+'<path d="m17 20-5 7h5l-2 4 8-8h-6l3-3"/>',unknown:'<path d="M10 11a6 6 0 1 1 10 5c-3 2-4 3-4 6m0 5v1"/>'};
 return '<svg viewBox="0 0 32 34" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">'+(shapes[kind]||shapes.unknown)+'</svg>';
}

class WeatherPanel{
 constructor(){this.data=null;this.pending=false;this.timer=null;this.keySaved=false;this.failed=false}
 date(now=new Date()){return new Intl.DateTimeFormat('en-CA',{timeZone:'America/Sao_Paulo',year:'numeric',month:'2-digit',day:'2-digit'}).format(now)}
 temperature(value){return Number.isFinite(value)?new Intl.NumberFormat('pt-BR',{maximumFractionDigits:0}).format(Math.round(value))+'°':'--°'}
 time(value){const d=new Date(value);return Number.isFinite(d.getTime())?d.toLocaleTimeString('pt-BR',{timeZone:'America/Sao_Paulo',hour:'2-digit',minute:'2-digit'}):'--:--'}
 render(){
  const d=this.data,age=d?.observedAt?Date.now()-new Date(d.observedAt).getTime():Infinity;
  const available=!!d&&Number.isFinite(d.temperature)&&age<=7200000&&age>=-1800000&&d.status!=='unavailable';
  const stale=available&&(this.failed||d.status==='stale'||age>2700000),today=available&&d.date===this.date();
  const [kind,label]=available?weatherCondition(d.code,d.isDay):['unknown','Tempo indisponível'];
  $('weatherPanel').dataset.status=available?(stale?'stale':'ok'):'unavailable';
  $('weatherIcon').innerHTML=weatherIcon(kind);
  $('weatherTemperature').textContent=available?this.temperature(d.temperature)+'C':'--°C';
  $('weatherCondition').textContent=label;
  $('weatherMinimum').textContent=today?this.temperature(d.minimum):'--°';
  $('weatherMaximum').textContent=today?this.temperature(d.maximum):'--°';
  $('weatherStatus').textContent=available?(stale?'Sem atualização · ':'Atualizado ')+this.time(d.observedAt):'Sem dados · requer internet';
  $('weatherPanel').title=available?'São João do Sul, Santa Catarina. Temperatura estimada por modelo meteorológico às '+this.time(d.observedAt)+'. Mínima e máxima previstas para hoje. Fonte: Open-Meteo.'+(stale?' Consulta sem atualização.':''):(d?.note||'Aguardando consulta do tempo. Verifique sua conexão com a internet.');
 }
 async refresh(){
  if(this.pending)return;this.pending=true;const controller=new AbortController(),timeout=setTimeout(()=>controller.abort(),12000);
  try{this.data=await api('weather',undefined,{signal:controller.signal});this.failed=false}catch{this.failed=true}finally{clearTimeout(timeout);this.pending=false;this.render()}
 }
 renderKey(){
  const input=$('weatherKey');if(!input)return;
  if(!input.value||input.value===SAVED_KEY_MASK)input.value=this.keySaved?SAVED_KEY_MASK:'';
  $('weatherKeyStatus').textContent=this.keySaved?'✓ Chave salva · serviço comercial':'Consulta pública para avaliação · nenhuma chave salva';
  $('weatherKeyStatus').classList.toggle('key-saved',this.keySaved);$('weatherForgetKey').disabled=!this.keySaved;
 }
 async loadKey(){const status=await api('credentials');this.keySaved=!!status.weather;this.renderKey()}
 async saveKey(){
  const value=$('weatherKey').value.trim();if(value===SAVED_KEY_MASK&&this.keySaved)return;
  if(!value)throw new Error('Cole a chave Open-Meteo para salvar.');
  await api('credentials',{provider:'weather',key:value});this.keySaved=true;$('weatherKey').value=SAVED_KEY_MASK;this.renderKey();await this.refresh();
 }
 start(){
  if(this.timer)return;this.refresh();this.loadKey().catch(()=>{});
  this.timer=setInterval(()=>this.refresh(),60000);
  document.addEventListener('visibilitychange',()=>{if(!document.hidden)this.refresh()});
  setInterval(()=>this.render(),15000);
 }
}
const weatherPanel=new WeatherPanel();
document.addEventListener('focusin',e=>{if(e.target.id==='weatherKey'&&e.target.value===SAVED_KEY_MASK)e.target.select()});
document.addEventListener('submit',async e=>{
 if(e.target.id!=='weatherForm')return;e.preventDefault();
 await busy(e.submitter,async()=>{await weatherPanel.saveKey();toast('Chave do tempo salva para as próximas consultas.')});
});
document.addEventListener('click',async e=>{
 if(e.target.closest('#weatherForgetKey'))await busy($('weatherForgetKey'),async()=>{await api('credentials',{provider:'weather',remove:true});weatherPanel.keySaved=false;$('weatherKey').value='';weatherPanel.renderKey();await weatherPanel.refresh();toast('Chave do tempo removida.')});
});
