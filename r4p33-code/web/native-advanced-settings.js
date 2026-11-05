/* v0.92: os laboratorios nativos ficam recolhidos num unico local em Ajustes. */
(()=>{
 'use strict';
 const settings=document.getElementById('view-settings');
 if(!settings)return;
 if(document.getElementById('nativeAdvancedSettings'))return;
 const definitions=[
  {title:'Canal 1 · Pré-escuta WASAPI',detail:'Ouve MP3 pelo Windows. A saída oficial não é alterada.',selectors:['.native-lab-panel']},
  {title:'Canal 2 · Disparos rápidos WASAPI',detail:'Permite experimentar os botões normais com a grade parada.',selectors:['.native-cart-test-panel']},
  {title:'Canal 3 · Ensaio da grade WASAPI',detail:'Reprodução e transições experimentais, sem consumir a fila oficial.',selectors:['.native-grade-rehearsal','.native-grade-studio-rehearsal']}
 ];
 const groups=definitions.map(def=>({def,panels:def.selectors.map(selector=>settings.querySelector(selector)).filter(Boolean)}));
 if(!groups.some(group=>group.panels.length))return;
 const main=document.createElement('details');
 main.id='nativeAdvancedSettings';
 main.className='panel native-advanced-settings';
 const heading=document.createElement('summary');
 heading.textContent='ÁUDIO NATIVO · CONFIGURAÇÕES AVANÇADAS';
 heading.setAttribute('aria-label','Abrir laboratórios WASAPI do Windows');
 main.append(heading);
 const note=document.createElement('p');
 note.className='muted native-advanced-intro';
 note.textContent='Estes canais são laboratórios opcionais. O Play da grade e as 3 saídas normais da rádio continuam independentes. Abra um canal apenas quando for testar.';
 main.append(note);
 const container=document.createElement('div');
 container.className='native-advanced-channels';
 for(const {def,panels} of groups){
  if(!panels.length)continue;
  const channel=document.createElement('details');
  channel.className='native-advanced-channel';
  const summary=document.createElement('summary');
  summary.textContent=def.title;
  channel.append(summary);
  const description=document.createElement('p');
  description.className='muted native-advanced-description';
  description.textContent=def.detail;
  channel.append(description);
  for(const panel of panels)channel.append(panel);
  container.append(channel);
 }
 main.append(container);
 const routing=settings.querySelector('.routing-panel');
 if(routing)routing.after(main);else settings.prepend(main);
})();
