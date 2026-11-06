'use strict';
// R4P40: o operador local escolhe a janela no seletor nativo do Chrome.
// Apenas a imagem JPEG é enviada ao servidor local autenticado; áudio não sai.
(()=>{
 if(location.pathname==='/remote')return;
 const elem=id=>document.getElementById(id);
 let stream=null,video=null,canvas=null,timer=null,sending=false,failures=0;
 const stopCapture=()=>{
  if(timer){clearInterval(timer);timer=null}
  if(stream){for(const track of stream.getTracks())track.stop();stream=null}
  if(video){video.pause();video.srcObject=null;video=null}
  canvas=null;sending=false;failures=0;
  const start=elem('mirrorStart'),stop=elem('mirrorStop');
  if(start)start.disabled=false;
  if(stop)stop.disabled=true;
 };
 function mount(){
  const dialog=elem('remoteAccessDialog');
  const actions=dialog?.querySelector('.remote-access-actions');
  if(!actions)return;
  const container=document.createElement('section');
  container.className='remote-mirror-controls';
  container.innerHTML='<strong>Espelhamento da janela · R4P40</strong><div class="remote-access-actions"><button id="mirrorStart" type="button">Iniciar espelhamento</button><button id="mirrorStop" type="button" disabled>Parar espelhamento</button></div><small id="mirrorInfo">Ative o acesso remoto primeiro. Depois selecione somente a janela da Catarina Automação FM.</small>';
  actions.before(container);
  const info=elem('mirrorInfo');
  function setInfo(message){info.textContent=message}
  async function sendFrame(){
   if(!stream||sending||document.hidden||!video||video.readyState<2)return;
   sending=true;
   try{
    const width=Math.min(video.videoWidth,1200);
    const height=Math.max(1,Math.round(width*video.videoHeight/video.videoWidth));
    if(width<80||height<60) return;
    if(canvas.width!==width||canvas.height!==height){canvas.width=width;canvas.height=height}
    const ctx=canvas.getContext('2d',{alpha:false});
    ctx.drawImage(video,0,0,width,height);
    const blob=await new Promise(resolve=>canvas.toBlob(resolve,'image/jpeg',.62));
    if(!blob)throw new Error('Não foi possível criar o quadro');
    const response=await fetch('/api/remote-frame',{
     method:'POST',credentials:'same-origin',cache:'no-store',
     headers:{'Content-Type':'image/jpeg','X-Playout-Owner':owner},
     body:blob
    });
    if(!response.ok)throw new Error('Quadro recusado pelo estúdio ('+response.status+')');
    failures=0;
   }catch(error){
    failures++;
    if(failures>=3){stopCapture();setInfo(error.message+'. Ative novamente o acesso remoto e tente de novo.')}
   }finally{sending=false}
  }
  async function startCapture(){
   if(stream)return;
   if(!navigator.mediaDevices?.getDisplayMedia){
    setInfo('Este navegador não permite compartilhar a janela. Use Chrome atualizado no computador do estúdio.');return
   }
   try{
    // A chamada deve ocorrer diretamente após o clique do operador.
    const selected=await navigator.mediaDevices.getDisplayMedia({video:{frameRate:{ideal:5,max:8}},audio:false});
    const videoTrack=selected.getVideoTracks()[0];
    const surface=videoTrack?.getSettings?.().displaySurface;
    if(!videoTrack || (surface&&surface!=='window'&&surface!=='browser')){
     selected.getTracks().forEach(track=>track.stop());
     setInfo('Selecione a janela da Catarina Automação FM, não a tela inteira do Windows.');return
    }
    stream=selected;
    video=document.createElement('video');
    video.muted=true;video.autoplay=true;video.playsInline=true;
    video.srcObject=stream;
    await video.play();
    canvas=document.createElement('canvas');
    videoTrack.addEventListener('ended',()=>{stopCapture();setInfo('Compartilhamento encerrado no estúdio.')},{once:true});
    elem('mirrorStart').disabled=true;elem('mirrorStop').disabled=false;
    setInfo('● Espelhamento ativo. Abra no iPhone ou PC o link “Espelho real”.');
    await sendFrame();
    timer=setInterval(sendFrame,500);
   }catch(error){stopCapture();setInfo('Não foi possível iniciar: '+error.message)}
  }
  elem('mirrorStart').addEventListener('click',startCapture);
  elem('mirrorStop').addEventListener('click',()=>{stopCapture();setInfo('Espelhamento parado pelo estúdio.')});
  elem('remoteAccessStop')?.addEventListener('click',stopCapture);
  window.addEventListener('pagehide',stopCapture);
 }
 if(document.readyState==='loading')document.addEventListener('DOMContentLoaded',mount,{once:true});
 else mount();
})();
