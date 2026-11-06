'use strict';
// R4P40: Safari/Chrome apenas recebem JPEGs. Nenhum comando de áudio é enviado.
(()=>{
 const image=document.getElementById('mirrorImage');
 const placeholder=document.getElementById('mirrorPlaceholder');
 const status=document.getElementById('mirrorStatus');
 const viewport=document.getElementById('mirrorViewport');
 const fullscreen=document.getElementById('mirrorFullscreen');
 let previousURL=null,loading=false,stopped=false;
 function paintStatus(text){if(status.textContent!==text)status.textContent=text}
 async function poll(){
  if(stopped)return;
  if(document.hidden){setTimeout(poll,1600);return}
  if(loading){setTimeout(poll,500);return}
  loading=true;
  try{
   const response=await fetch('/api/screen-frame?time='+Date.now(),{credentials:'same-origin',cache:'no-store'});
   if(response.status===204){paintStatus('Aguardando captura do estúdio');return}
   if(response.status===401||response.status===403){
    paintStatus('Acesso encerrado pelo estúdio');stopped=true;return
   }
   if(!response.ok)throw new Error('Quadro não disponível');
   const blob=await response.blob();
   if(blob.type!=='image/jpeg')throw new Error('Imagem inválida');
   const currentURL=URL.createObjectURL(blob);
   image.onload=()=>{
    if(previousURL)URL.revokeObjectURL(previousURL);
    previousURL=currentURL;
    image.style.display='block';placeholder.hidden=true;
    paintStatus('● Imagem do estúdio · ao vivo');
   };
   image.onerror=()=>{URL.revokeObjectURL(currentURL);paintStatus('Falha ao mostrar imagem')};
   image.src=currentURL;
  }catch{
   paintStatus('Reconectando ao estúdio…');
  }finally{
   loading=false;
   if(!stopped)setTimeout(poll,700);
  }
 }
 fullscreen.hidden=typeof viewport.requestFullscreen!=='function';
 fullscreen.addEventListener('click',()=>{
  if(document.fullscreenElement){document.exitFullscreen?.();return}
  viewport.requestFullscreen?.().catch(()=>{});
 });
 window.addEventListener('pagehide',()=>{stopped=true;if(previousURL)URL.revokeObjectURL(previousURL)});
 poll();
})();
