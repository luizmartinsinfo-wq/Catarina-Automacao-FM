'use strict';
// R4P26: two saved 12-button banks. Changing the visible bank NEVER stops audio.
(()=>{
 const grid=document.getElementById('carts');
 if(!grid)return;
 const tabs=document.createElement('div');
 tabs.id='cartBankTabs';tabs.className='cart-bank-tabs';tabs.setAttribute('role','group');tabs.setAttribute('aria-label','Abas de disparos rápidos');
 grid.before(tabs);
 function renderTabs(){
  const names=state?.cartTabNames||['BOTÕES 1','BOTÕES 2'];
  tabs.innerHTML=[0,1].map(i=>`<div class="cart-bank-tab ${i===activeCartBank?'selected':''}"><button type="button" class="cart-bank-select" data-cart-bank="${i}" aria-pressed="${i===activeCartBank}" title="Abrir esta aba sem interromper os áudios tocando">${esc(names[i]||'BOTÕES '+(i+1))}</button><button type="button" class="cart-bank-rename" data-cart-bank-rename="${i}" title="Renomear esta aba" aria-label="Renomear aba ${i+1}">✎</button></div>`).join('');
 }
 const previousRender=renderCarts;
 renderCarts=function(){previousRender();renderTabs()};
 tabs.addEventListener('click',async event=>{
  const rename=event.target.closest('[data-cart-bank-rename]');
  if(rename){
   const bank=Number(rename.dataset.cartBankRename),oldName=state?.cartTabNames?.[bank]||'BOTÕES '+(bank+1);
   const answer=await appPrompt('Nome da aba de botões (até 24 caracteres):',oldName,{title:'Renomear aba de botões',inputLabel:'Nome da aba',maxLength:24});
   if(answer===null)return;
   const name=answer.trim();if(!name||name.length>24){toast('Informe um nome de 1 a 24 caracteres.',true);return}
   try{await cartChange(bank*12,{tabName:name})}catch(error){toast('Não foi possível renomear: '+error.message,true)}
   return;
  }
  const select=event.target.closest('[data-cart-bank]');if(!select)return;
  activeCartBank=Number(select.dataset.cartBank);
  renderCarts();if(document.getElementById('cartDialog')?.open)renderCartAssignments();
 });
 renderTabs();
})();
