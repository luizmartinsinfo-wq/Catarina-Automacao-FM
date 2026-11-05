'use strict';
// LAB 2M: removing a button assignment is a first-class operation.
(function installCartClear(){
 const dialog=document.getElementById('cartEditDialog'),form=document.getElementById('cartEditForm');
 if(!dialog||!form)return;
 const button=document.createElement('button');button.id='cartClearAssignment';button.type='button';
 button.className='danger';button.textContent='✕ Excluir conteúdo deste botão';
 button.title='Deixa este espaço vazio, sem apagar o áudio do computador';
 const note=document.createElement('small');note.className='cart-clear-explain';note.textContent='Remove áudio, nome, atalho, LOOP, cor e sequência deste botão. O arquivo original não é excluído.';
 const area=document.createElement('div');area.className='cart-clear-actions';area.append(button,note);
 const save=form.querySelector('button[type="submit"]');if(save)save.before(area);else form.append(area);
 function canClear(index){const o=cartOption(index);return Boolean(cartTrackId(index)||o.label||o.color||o.loop||o.next||o.outputDevice||o.shortcut)}
 const previousOpen=openCartEdit;
 openCartEdit=function(index){previousOpen(index);button.disabled=!canClear(index)};
 const previousAssignments=renderCartAssignments;
 renderCartAssignments=function(){previousAssignments();for(const item of dialog.parentElement.querySelectorAll('#cartAssignments .cart-assignment')){
  const select=item.querySelector('[data-cart-assignment]');if(!select)continue;
  const index=Number(select.dataset.cartAssignment);
  const clear=document.createElement('button');clear.type='button';clear.className='cart-mini-clear danger';clear.dataset.cartErase=String(index);clear.textContent='✕ Limpar';clear.title='Deixar este botão vazio';clear.disabled=!canClear(index);item.append(clear);
 }};
 async function clear(index,target){
  if(!Number.isInteger(index)||index<0||index>=24)return;
  if(!await appConfirm('Deixar o botão '+(cartLocalIndex(index)+1)+' vazio? O áudio original continuará no acervo.',{title:'Limpar botão',danger:true,confirmLabel:'Limpar'}))return;
  await busy(target,async()=>{
   await cartChange(index,{trackId:'',label:'',shortcut:'',loop:false,color:'',icon:'',next:'',outputDevice:''});
   if(dialog.open)dialog.close();if(document.getElementById('cartDialog').open)renderCartAssignments();
   toast('Botão '+(cartLocalIndex(index)+1)+' limpo. Espaço disponível para um novo áudio.');
  });
 }
 document.addEventListener('click',event=>{const target=event.target.closest?.('#cartClearAssignment,[data-cart-erase]');if(!target)return;
  const index=target.id==='cartClearAssignment'?Number(document.getElementById('cartEditIndex').value):Number(target.dataset.cartErase);
  clear(index,target).catch(error=>toast(error.message,true));
 });
})();
