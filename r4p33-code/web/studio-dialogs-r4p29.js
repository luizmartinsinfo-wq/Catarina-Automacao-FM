'use strict';
// Browser-native confirm()/prompt() blocks JavaScript timers, including the
// playout lease heartbeat. These asynchronous HTML dialogs do not.
(()=>{
 const pending=[];
 let active=null;
 const dialog=document.createElement('dialog');
 dialog.id='catarinaOperatorDialog';
 dialog.className='catarina-operator-dialog';
 dialog.setAttribute('aria-labelledby','catarinaOperatorTitle');
 dialog.innerHTML=`<div class="catarina-operator-panel">
  <div class="catarina-operator-head"><div class="catarina-operator-mark" aria-hidden="true">C</div><div><span class="catarina-operator-kicker">CATARINA AUTOMAÇÃO FM</span><h2 id="catarinaOperatorTitle">Confirmação</h2></div></div>
  <p class="catarina-operator-message" id="catarinaOperatorMessage"></p>
  <label class="catarina-operator-input-label" id="catarinaOperatorInputLabel" hidden><span>Informe o valor</span><input id="catarinaOperatorInput" autocomplete="off" maxlength="240"></label>
  <div class="catarina-operator-actions"><button type="button" id="catarinaOperatorCancel" class="catarina-operator-cancel">Cancelar</button><button type="button" id="catarinaOperatorAccept" class="catarina-operator-accept">Confirmar</button></div>
 </div>`;
 document.body.append(dialog);
 const title=dialog.querySelector('#catarinaOperatorTitle');
 const message=dialog.querySelector('#catarinaOperatorMessage');
 const accept=dialog.querySelector('#catarinaOperatorAccept');
 const cancel=dialog.querySelector('#catarinaOperatorCancel');
 const inputLabel=dialog.querySelector('#catarinaOperatorInputLabel');
 const input=dialog.querySelector('#catarinaOperatorInput');
 function finish(approved){
  if(!active)return;
  const request=active;active=null;
  const result=approved?(request.type==='prompt'?input.value:true):(request.type==='prompt'?null:false);
  dialog.close();
  request.resolve(result);
  // Do not synchronously display the next dialog during a close event.
  queueMicrotask(showNext);
 }
 function showNext(){
  if(active||!pending.length)return;
  active=pending.shift();
  const item=active,opts=item.options||{};
  title.textContent=opts.title||(item.type==='prompt'?'Informar dados':'Confirmação da operação');
  message.textContent=item.message;
  accept.textContent=opts.confirmLabel||(item.type==='prompt'?'Salvar':'Confirmar');
  cancel.textContent=opts.cancelLabel||'Cancelar';
  dialog.classList.toggle('catarina-operator-danger',opts.danger===true);
  inputLabel.hidden=item.type!=='prompt';
  input.value=item.defaultValue||'';
  input.maxLength=opts.maxLength||240;
  if(item.type==='prompt')inputLabel.querySelector('span').textContent=opts.inputLabel||'Informe o valor';
  try{
   dialog.showModal();
   (item.type==='prompt'?input:cancel).focus();
   if(item.type==='prompt')input.select();
  }catch(error){active=null;item.resolve(item.type==='prompt'?null:false);queueMicrotask(showNext)}
 }
 function request(type,description,options={},defaultValue=''){
  return new Promise(resolve=>{pending.push({type,message:String(description||''),options,defaultValue:String(defaultValue||''),resolve});showNext()});
 }
 dialog.addEventListener('cancel',event=>{event.preventDefault();finish(false)});
 dialog.addEventListener('click',event=>{if(event.target===dialog)finish(false)});
 accept.addEventListener('click',()=>finish(true));
 cancel.addEventListener('click',()=>finish(false));
 input.addEventListener('keydown',event=>{if(event.key==='Enter'){event.preventDefault();finish(true)}});
 window.appConfirm=(description,options)=>request('confirm',description,options);
 window.appPrompt=(description,defaultValue='',options)=>request('prompt',description,options,defaultValue);
})();
