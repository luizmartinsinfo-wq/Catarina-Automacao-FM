'use strict';
// Detecta tambem travamentos silenciosos do decodificador/driver, sem evento
// `waiting`. So observa um deck em reproducao real, com o arquivo parado.
// Nao acelera, nao corta audio e nao interfere em PAUSA ou troca manual.
window.catarinaInstallStallWatch=function installDeckStallWatch(deck,notify,recover,isOnAir=()=>true){
 const audio=deck.audio;
 const warningDelay=3000,recoveryDelay=12000,minimumProgress=.05;
 let reference=null,lastPosition=0,lastAdvance=0,warned=false,recovered=false;
 function clear(){reference=null;lastPosition=0;lastAdvance=0;warned=false;recovered=false}
 function eligible(){return !!deck.started&&!deck.logged&&!audio.paused&&!audio.ended&&!audio.seeking&&!!deck.track&&isOnAir()}
 function check(){
  if(!eligible()){clear();return}
  const identity=String(deck.track.id||'')+'\u0000'+String(deck.entry?.id||'');
  const position=Number(audio.currentTime),now=Date.now();
  if(!Number.isFinite(position)){clear();return}
  // Uma nova entrada, salto manual ou progresso real reinicia a contagem.
  if(identity!==reference||Math.abs(position-lastPosition)>=minimumProgress||now<lastAdvance){
   reference=identity;lastPosition=position;lastAdvance=now;warned=false;recovered=false;
   return;
  }
  const stoppedFor=now-lastAdvance;
  if(!warned&&stoppedFor>=warningDelay){
   warned=true;
   notify('O áudio não avança há mais de 3 segundos: '+(deck.track?.title||'arquivo sem nome')+'. Confira o arquivo, o disco e a saída de áudio.');
  }
  if(!recovered&&stoppedFor>=recoveryDelay&&typeof recover==='function'){
   // A decisao de seguir fica exclusivamente no motor, que verifica o modo
   // automatico e os bloqueios operacionais antes de avançar.
   recovered=true;recover('Arquivo sem progresso por 12 segundos');
  }
 }
 const interval=setInterval(check,1000);
 for(const event of ['timeupdate','playing','waiting','canplay','seeked'])audio.addEventListener(event,check);
 for(const event of ['pause','ended','error','emptied','seeking'])audio.addEventListener(event,clear);
 return ()=>{clearInterval(interval);clear()};
};
