'use strict';
// A engrenagem agora é um centro de navegação com duas colunas. As seções
// originais da aplicação são movidas (não clonadas) para o painel de leitura:
// eventos, formulários, cadastros e atualizações continuam sendo os mesmos.
(() => {
 const sidebar=document.querySelector('.sidebar'),topbar=document.querySelector('.topbar');
 const header=topbar?.firstElementChild,main=document.querySelector('.workspace main');
 if(!sidebar||!header||!main)return;

 const titles={library:'Acervo de áudios',schedules:'Roteiros e grade',voices:'Locutores TTS',smart:'Locutor Inteligente',history:'Histórico',settings:'Ajustes'};
 const views=new Map();
 for(const name of Object.keys(titles)){
  const view=document.getElementById('view-'+name);if(!view)continue;
  const anchor=document.createComment('Posição original da seção '+name);
  view.before(anchor);views.set(name,{view,anchor});
 }

 const title=document.createElement('div');title.className='studio-header-titles';
 while(header.firstChild)title.appendChild(header.firstChild);
 header.append(title);header.classList.add('studio-header-actions');
 const toggle=document.createElement('button');toggle.id='studioMenuToggle';toggle.type='button';
 toggle.innerHTML='<span aria-hidden="true">⚙</span><span>Ajustes</span>';
 toggle.title='Abrir navegação, configurações, controles dos painéis e informações da estação';
 toggle.setAttribute('aria-label','Abrir navegação e Ajustes');
 toggle.setAttribute('aria-haspopup','dialog');toggle.setAttribute('aria-expanded','false');
 toggle.setAttribute('aria-controls','studioMenuDialog');header.append(toggle);

 sidebar.id='studioMenuDialog';sidebar.setAttribute('role','dialog');
 sidebar.setAttribute('aria-modal','true');sidebar.setAttribute('aria-label','Navegação e ajustes da Rádio Catarina FM');
 const heading=document.createElement('div');heading.className='studio-menu-heading';
 heading.innerHTML='<div><small>CATARINA AUTOMAÇÃO FM</small><strong>⚙ Navegação e ajustes</strong></div>';
 const closeButton=document.createElement('button');closeButton.type='button';closeButton.id='studioMenuClose';
 closeButton.textContent='✕ Fechar e voltar ao Estúdio';heading.append(closeButton);

 const split=document.createElement('div');split.className='studio-menu-split';
 const navPane=document.createElement('div');navPane.className='studio-menu-navpane';
 const contentPane=document.createElement('section');contentPane.className='studio-menu-content';
 contentPane.setAttribute('aria-label','Conteúdo da seção selecionada');
 const contentTop=document.createElement('div');contentTop.className='studio-menu-content-top';
 const contentTitle=document.createElement('div');contentTitle.className='studio-menu-content-title';
 contentTitle.innerHTML='<small>CONFIGURAÇÕES E CADASTROS</small><h2 id="studioMenuSectionTitle">Ajustes</h2>';
 const buttons=document.createElement('div');buttons.className='studio-menu-history-actions';
 const back=document.createElement('button');back.type='button';back.id='studioMenuBack';back.textContent='← Voltar';back.title='Seção anterior';
 const forward=document.createElement('button');forward.type='button';forward.id='studioMenuForward';forward.textContent='Avançar →';forward.title='Próxima seção visitada';
 buttons.append(back,forward);contentTop.append(contentTitle,buttons);
 const contentBody=document.createElement('div');contentBody.id='studioMenuContentBody';contentBody.className='studio-menu-content-body';
 contentPane.append(contentTop,contentBody);split.append(navPane,contentPane);

 const statusHost=document.createElement('div');statusHost.className='studio-menu-status';
 const live=document.getElementById('textPlanLive'),footnote=document.querySelector('#view-studio .footnote');
 if(live)statusHost.append(live);
 if(footnote)statusHost.append(footnote);
 sidebar.querySelector('.sidebar-bottom')?.append(statusHost);
 while(sidebar.firstChild)navPane.append(sidebar.firstChild);
 sidebar.append(heading,split);

 const backdrop=document.createElement('div');backdrop.id='studioMenuBackdrop';backdrop.className='studio-menu-backdrop';
 backdrop.hidden=true;document.body.append(backdrop);
 sidebar.setAttribute('aria-hidden','true');sidebar.inert=true;
 let oldFocus=null,activePane='',viewHistory=[],historyIndex=-1,requestID=0;
 const paneScroll=new Map(),originalShowView=showView;
 const isOpen=()=>document.body.classList.contains('studio-menu-open');
 function updateHistory(){back.disabled=historyIndex<=0;forward.disabled=historyIndex>=viewHistory.length-1}
 function restorePane(){
  const item=views.get(activePane);
  if(item){paneScroll.set(activePane,contentBody.scrollTop);item.anchor.after(item.view)}
  activePane='';
 }
 async function navigate(name,record=true){
  if(name==='studio'){await close();return}
  const item=views.get(name);if(!item)return;
  if(!isOpen()){open();if(name==='settings')return}
  const token=++requestID;
  if(activePane!==name){restorePane();contentBody.append(item.view);activePane=name}
  document.getElementById('studioMenuSectionTitle').textContent=titles[name];
  contentPane.dataset.section=name;
  if(record&&viewHistory[historyIndex]!==name){
   viewHistory=viewHistory.slice(0,historyIndex+1);viewHistory.push(name);historyIndex=viewHistory.length-1;
  }
  updateHistory();
  try{
   await originalShowView(name);
   if(token===requestID&&isOpen()&&activePane===name)contentBody.scrollTop=paneScroll.get(name)||0;
  }catch(error){if(isOpen())toast('Não foi possível abrir '+titles[name]+': '+error.message,true)}
 }
 function open(){
  if(isOpen())return;
  oldFocus=document.activeElement;viewHistory=[];historyIndex=-1;
  document.body.classList.add('studio-menu-open');backdrop.hidden=false;
  sidebar.inert=false;sidebar.removeAttribute('aria-hidden');toggle.setAttribute('aria-expanded','true');
  closeButton.focus({preventScroll:true});void navigate('settings');
 }
 async function close(){
  if(!isOpen())return;
  ++requestID;
  document.body.classList.remove('studio-menu-open');backdrop.hidden=true;
  restorePane();sidebar.inert=true;sidebar.setAttribute('aria-hidden','true');
  toggle.setAttribute('aria-expanded','false');
  const focus=oldFocus?.isConnected?oldFocus:toggle;oldFocus=null;
  try{await originalShowView('studio')}catch(error){toast('Falha ao retornar ao Estúdio: '+error.message,true)}
  focus.focus({preventScroll:true});
 }

 // Conserva os caminhos de navegação da aplicação e faz com que também os
 // atalhos internos mantenham a mesma janela quando ela já estiver aberta.
 showView=async function(name){
  if(!isOpen())return originalShowView(name);
  if(name==='studio')return close();
  if(views.has(name))return navigate(name);
  return originalShowView(name);
 };
 toggle.addEventListener('click',()=>isOpen()?void close():open());
 closeButton.addEventListener('click',()=>void close());backdrop.addEventListener('click',()=>void close());
 sidebar.querySelector('.brand')?.addEventListener('click',event=>{event.preventDefault();void close()});
 back.addEventListener('click',()=>{if(historyIndex>0){historyIndex--;void navigate(viewHistory[historyIndex],false)}});
 forward.addEventListener('click',()=>{if(historyIndex<viewHistory.length-1){historyIndex++;void navigate(viewHistory[historyIndex],false)}});
 document.addEventListener('keydown',event=>{
  if(!isOpen()||document.querySelector('dialog[open]'))return;
  if(event.key==='Escape'){event.preventDefault();void close();return}
  if(event.key!=='Tab')return;
  const enabled=[...sidebar.querySelectorAll('button:not([disabled]),a[href],input:not([disabled]),select:not([disabled]),textarea:not([disabled]),summary')].filter(el=>!el.closest('[hidden]')&&el.getClientRects().length);
  if(!enabled.length)return;
  const first=enabled[0],last=enabled.at(-1);
  if(event.shiftKey&&document.activeElement===first){event.preventDefault();last.focus()}
  else if(!event.shiftKey&&document.activeElement===last){event.preventDefault();first.focus()}
 });
 window.catarinaStudioMenu={open,close,navigate,get active(){return activePane}};
})();
