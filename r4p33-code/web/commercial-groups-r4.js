'use strict';
// Catarina Automação owns commercial codes and audio/TXT variants.
// The external Catarina MAPA owns schedules and MAPA file generation.
let commercialEditingItems=[];
function commercialGroupDescription(g){
 const day=new Date().toLocaleDateString('en-CA');
 const dateOk=(x)=>!x||day>=x;
 const beforeEnd=(x)=>!x||day<=x;
 const active=g.enabled&&dateOk(g.from)&&beforeEnd(g.until);
 const eligible=(g.items||[]).filter(i=>i.enabled&&dateOk(i.from)&&beforeEnd(i.until));
 return {active,eligible};
}
function renderCommercialGroups(){
 const box=$('commercialGroupCards');if(!box||!state)return;
 const groups=state.commercialGroups||[];
 box.innerHTML=groups.length?groups.map(g=>{
  const status=commercialGroupDescription(g);
  return `<article class="campaign-card ${status.active?'':'inactive'}"><div><span class="pill">${esc(g.code)} · ${g.items?.length||0} item(ns)</span><h3>${esc(g.name)}</h3><strong>${status.active?status.eligible.length+' arquivo(s)/TXT dentro da validade':'Fora da validade / pausado'}</strong><small>${g.from?'De '+esc(g.from.split('-').reverse().join('/')):''}${g.until?' até '+esc(g.until.split('-').reverse().join('/')):''} · Código de anunciante para uso no Catarina MAPA</small></div><div class="actions"><button data-commercial-edit="${esc(g.id)}">Editar código</button><button class="danger" data-commercial-remove="${esc(g.id)}">Excluir código</button></div></article>`;
 }).join(''):'<p class="muted">Nenhum código comercial agrupado. Os códigos individuais C000–C999 cadastrados nos áudios continuam funcionando.</p>';
}
function commercialItemOptions(){
 return [
  ...(state.tracks||[]).filter(t=>t.kind==='commercial').map(t=>({value:'audio:'+t.id,label:'♫ '+(t.code?t.code+' · ':'')+(t.title||t.path)})),
  ...(state.readings||[]).map(r=>({value:'txt:'+r.code,label:'✎ TXT · '+r.code+' · '+r.title}))
 ];
}
function commercialItemRow(i,index){
 const opts=commercialItemOptions(),current=i.readingCode?'txt:'+i.readingCode:'audio:'+i.trackId;
 return `<div class="panel" data-commercial-item="${index}" style="padding:12px"><div class="form-row"><label>Arquivo do rodízio<select data-commercial-source>${opts.map(o=>`<option value="${esc(o.value)}" ${o.value===current?'selected':''}>${esc(o.label)}</option>`).join('')}</select></label><label>Início individual<input type="date" data-commercial-from value="${esc(i.from||'')}"></label><label>Final individual<input type="date" data-commercial-until value="${esc(i.until||'')}"></label></div><div class="actions"><label class="check-row"><input type="checkbox" data-commercial-enabled ${i.enabled?'checked':''}>Ativo</label><button type="button" data-commercial-up="${index}" ${index===0?'disabled':''}>↑</button><button type="button" data-commercial-down="${index}" ${index===commercialEditingItems.length-1?'disabled':''}>↓</button><button type="button" data-commercial-delete="${index}" class="danger">Remover</button></div></div>`;
}
function renderCommercialItems(){
 $('commercialGroupItems').innerHTML=commercialEditingItems.map(commercialItemRow).join('')||'<p class="muted">Adicione ao menos um comercial ou TXT. O grupo pode ficar vazio enquanto você prepara os arquivos.</p>';
}
function collectCommercialItems(){
 commercialEditingItems=[...$('commercialGroupItems').querySelectorAll('[data-commercial-item]')].map((row,index)=>{
  const value=row.querySelector('[data-commercial-source]').value;
  return {id:commercialEditingItems[index]?.id||'',trackId:value.startsWith('audio:')?value.slice(6):'',readingCode:value.startsWith('txt:')?value.slice(4):'',from:row.querySelector('[data-commercial-from]').value,until:row.querySelector('[data-commercial-until]').value,enabled:row.querySelector('[data-commercial-enabled]').checked};
 });
}
function openCommercialGroup(id=''){
 const g=(state.commercialGroups||[]).find(g=>g.id===id);
 $('commercialGroupID').value=g?.id||'';$('commercialGroupCode').value=g?.code||'';$('commercialGroupName').value=g?.name||'';$('commercialGroupFrom').value=g?.from||'';$('commercialGroupUntil').value=g?.until||'';$('commercialGroupEnabled').checked=g?.enabled??true;
 commercialEditingItems=(g?.items||[]).map(i=>({...i}));renderCommercialItems();$('commercialGroupDialog').showModal();
}
document.addEventListener('click',async e=>{
 const b=e.target.closest('button');if(!b)return;
 try{
  if(b.id==='newCommercialGroup')openCommercialGroup();
  if(b.dataset.commercialEdit)openCommercialGroup(b.dataset.commercialEdit);
  if(b.id==='commercialAddItem'){collectCommercialItems();const first=commercialItemOptions()[0];if(!first)throw new Error('Cadastre primeiro um áudio Comercial ou uma Leitura TXT.');commercialEditingItems.push({id:'',trackId:first.value.startsWith('audio:')?first.value.slice(6):'',readingCode:first.value.startsWith('txt:')?first.value.slice(4):'',from:'',until:'',enabled:true});renderCommercialItems()}
  if(b.dataset.commercialDelete!==undefined){collectCommercialItems();commercialEditingItems.splice(Number(b.dataset.commercialDelete),1);renderCommercialItems()}
  if(b.dataset.commercialUp!==undefined){collectCommercialItems();const i=Number(b.dataset.commercialUp);[commercialEditingItems[i],commercialEditingItems[i-1]]=[commercialEditingItems[i-1],commercialEditingItems[i]];renderCommercialItems()}
  if(b.dataset.commercialDown!==undefined){collectCommercialItems();const i=Number(b.dataset.commercialDown);[commercialEditingItems[i],commercialEditingItems[i+1]]=[commercialEditingItems[i+1],commercialEditingItems[i]];renderCommercialItems()}
  if(b.dataset.commercialRemove&&await appConfirm('Excluir o grupo comercial? Arquivos e leituras originais serão preservados.',{title:'Excluir grupo comercial',danger:true,confirmLabel:'Excluir'}))await change('commercial-group',{group:{id:b.dataset.commercialRemove},remove:true});
 }catch(error){toast(error.message,true)}
});
document.addEventListener('submit',async e=>{
 if(e.target.id!=='commercialGroupForm')return;
 e.preventDefault();try{collectCommercialItems();const g={id:$('commercialGroupID').value,code:$('commercialGroupCode').value.toUpperCase(),name:$('commercialGroupName').value,from:$('commercialGroupFrom').value,until:$('commercialGroupUntil').value,enabled:$('commercialGroupEnabled').checked,items:commercialEditingItems};await busy(e.submitter,async()=>{const result=await change('commercial-group',{group:g});$('commercialGroupDialog').close();toast('Grupo '+result.code+' salvo. Validades e rodízio ativos.')})}catch(error){toast(error.message,true)}
});
