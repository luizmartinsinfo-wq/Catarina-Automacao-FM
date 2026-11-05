'use strict';
let activeCartBank=0;
function cartBankOf(index){return Math.floor(index/12)}
function cartLocalIndex(index){return index%12}
function cartTrackId(index){return index<12?state?.carts?.[index]:(state?.carts2||[])[index-12]}
function cartOption(index){return (index<12?state?.cartOptions?.[index]:state?.cartOptions2?.[index-12])||{shortcut:index<12?'F'+(index+1):'',loop:false}}
function cartVisibleIndices(){return Array.from({length:12},(_,i)=>activeCartBank*12+i)}
function cartChange(index,properties){
 if(properties.trackId!==undefined&&properties.trackId!==cartTrackId(index))globalThis.catarinaCartPoly?.stop(index);
 return change('carts',{bank:cartBankOf(index),index:cartLocalIndex(index),...properties});
}
function cartPlaying(index,id){return !!(id&&(globalThis.catarinaCartPoly?.isPlaying(index,id)||(engine.overlayCart===index&&engine.overlayTrack?.id===id)))}
function cartShortcut(value){
 const parts=value.trim().replace(/ /g,'').toUpperCase().split('+');if(parts.length===1&&!parts[0])return '';
 const key=parts.pop(),mods=new Set(parts);
 if(parts.length!==mods.size||parts.some(p=>!['CTRL','ALT','SHIFT'].includes(p))||!/^(F([1-9]|1[0-2])|[A-Z0-9]|NUM[0-9]|SPACE)$/.test(key))throw new Error('Use F1 a F12, letra, número, NUM0 a NUM9 ou SPACE; pode combinar Ctrl, Alt e Shift.');
 return ['Ctrl','Alt','Shift'].filter(m=>mods.has(m.toUpperCase())).concat(key).join('+');
}
function cartEventShortcut(e){
 if(e.metaKey||e.isComposing)return '';
 const code=e.code||'',key=/^Key[A-Z]$/.test(code)?code.slice(3):/^Digit[0-9]$/.test(code)?code.slice(5):/^Numpad[0-9]$/.test(code)?'NUM'+code.slice(6):code==='Space'?'SPACE':e.key.toUpperCase();
 try{return cartShortcut((e.ctrlKey?'Ctrl+':'')+(e.altKey?'Alt+':'')+(e.shiftKey?'Shift+':'')+key)}catch{return ''}
}
const CART_FOLLOW_LABELS={left:'←',right:'→',up:'↑',down:'↓',program:'▶ GRADE'};
let lastCartGridColumns=3;
const CART_COLUMNS_KEY='catarina.cart-columns.v1138';
let cartColumns=2;
try{const saved=Number(localStorage.getItem(CART_COLUMNS_KEY));cartColumns=[1,2,3].includes(saved)?saved:2}catch{}
function setCartColumns(value,remember=true){
 cartColumns=[1,2,3].includes(Number(value))?Number(value):2;
 const panel=document.getElementById('studioButtonsPane'),picker=document.getElementById('cartColumns');
 if(panel)panel.dataset.columns=String(cartColumns);
 if(picker)picker.value=String(cartColumns);
 lastCartGridColumns=cartColumns;
 if(remember)try{localStorage.setItem(CART_COLUMNS_KEY,String(cartColumns))}catch{}
}
function setBedTogglePlaying(playing){
 const button=$('bedToggle');if(!button)return;
 button.textContent=playing?'■':'▶';
 button.classList.toggle('bed-active',!!playing);
 button.title=playing?'Parar trilha de fundo':'Iniciar trilha de fundo';
 button.setAttribute('aria-label',button.title);
 button.setAttribute('aria-pressed',String(!!playing));
}
function cartNeighbor(index,direction){
 const container=$('carts'),computed=container?getComputedStyle(container).gridTemplateColumns:'';
 if(computed&&computed!=='none'&&!computed.includes('repeat('))lastCartGridColumns=Math.max(1,computed.trim().split(/\s+/).length);
 const columns=lastCartGridColumns,base=cartBankOf(index)*12,local=index-base;
 if(direction==='left')return local%columns===0?-1:index-1;
 if(direction==='right')return local%columns===columns-1||local+1>=12?-1:index+1;
 if(direction==='up')return local-columns<0?-1:index-columns;
 if(direction==='down')return local+columns>=12?-1:index+columns;
 return -1;
}
function renderCarts(){
 if(!state)return;
 setCartColumns(cartColumns,false);
 $('carts').innerHTML=cartVisibleIndices().map(i=>{const id=cartTrackId(i),t=track(id),o=cartOption(i),playing=cartPlaying(i,id),color=/^#[0-9a-fA-F]{6}$/.test(o.color||'')?o.color:'',name=o.label||t?.title||'Arraste um áudio',fileTitle=t?.title||'Clique com o botão direito para editar';return `<div class="cart-slot"><button class="cart ${t?'':'empty'} ${playing?'cart-playing':''} ${color?'cart-colored':''} ${o.loop?'cart-loop-on':''}" ${color?'style="--cart-tone:'+color+'"':''} data-cart="${i}" title="${esc(fileTitle)}${o.next?' · Após terminar: '+(CART_FOLLOW_LABELS[o.next]||''):''} · botão direito: configurar" aria-label="Botão ${cartLocalIndex(i)+1}: ${esc(name)}${o.loop?', repetição ligada':''}"><small><span>${esc(o.shortcut||'SEM ATALHO')}</span><span>#${cartLocalIndex(i)+1}</span></small><strong>${esc(name)}</strong>${o.loop?'<span class="cart-loop-led" aria-label="Repetição ligada" title="LOOP ligado">↻</span>':''}${o.next?`<span class="cart-next-indicator" aria-label="Ao terminar: ${esc(o.next)}">${CART_FOLLOW_LABELS[o.next]||''}</span>`:''}</button></div>`}).join('');
}
async function triggerCart(index){const id=cartTrackId(index);if(!id){openCartEdit(index);return}await engine.playOverlay(id,false,index)}
function renderCartAssignments(){
 $('cartAssignments').innerHTML=cartVisibleIndices().map(i=>`<div class="cart-assignment"><label>Botão ${cartLocalIndex(i)+1}${cartOption(i).label?' · '+esc(cartOption(i).label):''} · ${esc(cartOption(i).shortcut||'Sem atalho')}<select data-cart-assignment="${i}">${options(state.tracks,'Sem áudio')}</select></label><button type="button" data-cart-edit="${i}">Editar nome e opções</button><small>${cartOption(i).loop?'↻ LOOP ligado':'Toca uma vez'}</small></div>`).join('');
 document.querySelectorAll('[data-cart-assignment]').forEach(el=>el.value=cartTrackId(Number(el.dataset.cartAssignment))||'');
}
function openCarts(){renderCartAssignments();$('cartDialog').showModal()}
const CART_ICON_CHOICES=[
 ['','Automático'],['music','Música'],['microphone','Microfone'],['microphone2','Locução'],['megaphone','Comercial'],
 ['radio','Rádio'],['broadcast','No ar'],['podcast','Podcast'],['news','Notícia'],['bell','Sino'],
 ['phone','Telefone'],['siren','Sirene'],['speaker','Alto-falante'],['volume','Volume'],['headphones','Fones'],
 ['wave','Trilha'],['equalizer','Equalizador'],['vinyl','Disco'],['guitar','Violão'],['piano','Teclado'],
 ['drum','Bateria'],['clock','Relógio'],['timer','Cronômetro'],['calendar','Calendário'],['sun','Sol'],
 ['cloud','Tempo'],['moon','Noite'],['lightning','Relâmpago'],['zap','Batida'],['jingle','Vinheta'],
 ['sparkle','Brilho'],['star','Estrela'],['heart','Coração'],['smile','Alegria'],['trophy','Esporte'],
 ['play','Play'],['repeat','Repetir'],['film','Vídeo'],['folder','Pasta'],['alert','Alerta'],['flag','Marca']
];
function selectCartIcon(icon){
 const value=CART_ICON_CHOICES.some(([code])=>code===icon)?icon:'';
 const input=$('cartEditIcon');if(!input)return;
 input.value=value;
 document.querySelectorAll('.cart-icon-choice').forEach(b=>b.setAttribute('aria-pressed',String(b.dataset.cartIcon===value)));
}
function renderCartIconChoices(icon){
 const container=$('cartIconChoices');if(!container)return;
 container.innerHTML=CART_ICON_CHOICES.map(([value,label])=>`<button type="button" class="cart-icon-choice" data-cart-icon="${value}" aria-pressed="false" title="${label}">${value&&window.catarinaCartIconSvg?window.catarinaCartIconSvg(value):'✨'}<span>${label}</span></button>`).join('');
 selectCartIcon(icon||'');
}
let capturingCartShortcut=false;
function cancelCartCapture(){capturingCartShortcut=false;$('cartCaptureShortcut').textContent='⌨ Capturar atalho';$('cartShortcutHint').textContent='Digite a combinação ou clique em Capturar atalho e pressione as teclas. Não pode repetir o atalho de outro botão.'}
function openCartEdit(index){
 if(!Number.isInteger(index)||index<0||index>=24)return;
 const o=cartOption(index);cancelCartCapture();$('cartEditTitle').textContent='Editar botão '+(cartLocalIndex(index)+1)+' · '+(state.cartTabNames?.[cartBankOf(index)]||'BOTÕES');$('cartEditIndex').value=index;$('cartEditTrack').innerHTML=options(state.tracks,'Sem áudio');$('cartEditTrack').value=cartTrackId(index)||'';$('cartEditLabel').value=o.label||'';$('cartEditShortcut').value=o.shortcut||'';$('cartEditLoop').checked=o.loop;
 $('cartEditColor').value=o.color||'#478dc4';$('cartEditUseColor').checked=!!o.color;$('cartEditNext').value=o.next||'';updateCartNextHint();renderCartIconChoices(o.icon||'');
 renderCartOutputOptions(o.outputDevice||'');
 $('cartEditDialog').showModal();
 detectOutputs(false).then(()=>{if($('cartEditDialog').open&&Number($('cartEditIndex').value)===index)renderCartOutputOptions($('cartEditOutput').value)}).catch(()=>{});
}
async function saveCartEdit(){
 const index=Number($('cartEditIndex').value),id=$('cartEditTrack').value,label=$('cartEditLabel').value.trim(),shortcut=cartShortcut($('cartEditShortcut').value),loop=$('cartEditLoop').checked,color=$('cartEditUseColor').checked?$('cartEditColor').value:'',icon=$('cartEditIcon').value,next=$('cartEditNext').value,outputDevice=$('cartEditOutput').value;
 if(loop&&next)throw Error('Para avançar automaticamente, desative o LOOP deste botão.');
 if(['left','right','up','down'].includes(next)&&cartNeighbor(index,next)<0)throw Error('Não existe outro botão nessa direção na disposição atual.');
 await cartChange(index,{trackId:id,label,shortcut,loop,color,icon,next,outputDevice});
 if(engine.overlayCart===index&&engine.overlayTrack?.id===id)engine.overlaySegment?.setLoop(loop);
 await globalThis.catarinaCartPoly?.setLoop?.(index,loop);
 $('cartEditDialog').close();if($('cartDialog').open)renderCartAssignments();toast('Nome, ícone, áudio, saída, cor, atalho e ação ao terminar salvos.');
}
function renderCartOutputOptions(selected=''){
 const el=$('cartEditOutput');if(!el)return;
 const fallback=state?.settings?.buttonsDevice||'',defaultName=detectedOutputs.find(d=>d.deviceId===fallback)?.label||(fallback?'Placa selecionada em Ajustes':'Padrão do Windows');
 const devices=detectedOutputs.filter(d=>!['default','communications'].includes(d.deviceId));
 el.innerHTML='<option value="">Usar saída geral de BOTÕES · '+esc(defaultName)+'</option><option value="@aux">Saída 04 · AUXILIAR configurada em Ajustes</option><option value="@windows">Padrão do Windows (somente este botão)</option>'+devices.map(d=>`<option value="${esc(d.deviceId)}">${esc(d.label||'Placa de áudio '+d.deviceId.slice(0,8))}</option>`).join('');
 if(selected&&!Array.from(el.options).some(o=>o.value===selected))el.insertAdjacentHTML('beforeend',`<option value="${esc(selected)}">Placa salva · não identificada neste momento</option>`);
 el.value=selected;updateCartOutputHint();
}
function updateCartOutputHint(){
 const id=$('cartEditOutput').value;
 $('cartOutputHint').textContent=id==='@aux'?'Este botão tocará exclusivamente na saída AUXILIAR (04), com o volume próprio definido em Ajustes.':id?'Este botão usará somente a saída selecionada; os demais permanecem com suas próprias configurações.':'A saída definida em AJUSTES → SAÍDAS DE ÁUDIO será usada neste botão, assim como em todos os outros sem exceção individual.';
}
function updateCartNextHint(){
 const next=$('cartEditNext').value,loop=$('cartEditLoop').checked;
 $('cartNextHint').textContent=next==='program'?'Ao terminar, inicia ou retoma a programação se ela estiver parada/pausada. Não reinicia uma grade já tocando.':next?'Ao terminar, toca o botão vizinho nessa direção. A sequência é interrompida se não houver vizinho ou áudio atribuído.':'Sem avanço automático; este botão termina normalmente.';
 if(next&&loop)$('cartNextHint').textContent+=' Desative LOOP para habilitar a sequência.';
}
(() => {
 const wrap=document.createElement('section');wrap.className='cart-personalization';
 wrap.innerHTML=`<h3>Cor e sequência automática deste botão</h3><label class="check-row"><input id="cartEditUseColor" type="checkbox"> Usar cor personalizada translúcida</label><label>Escolha a cor<input id="cartEditColor" type="color" value="#478dc4"></label><small>A cor é aplicada suavemente; o título e o atalho continuam legíveis.</small><label>Ao terminar este áudio<select id="cartEditNext"><option value="">Parar normalmente</option><option value="down">↓ Tocar botão de baixo</option><option value="up">↑ Tocar botão de cima</option><option value="left">← Tocar botão da esquerda</option><option value="right">→ Tocar botão da direita</option><option value="program">▶ Iniciar / retomar PROGRAMAÇÃO</option></select></label><small id="cartNextHint"></small><div class="cart-output-options"><h3>Saída de áudio deste botão</h3><label>Placa / dispositivo de reprodução<select id="cartEditOutput"><option value="">Usar saída geral de BOTÕES</option></select></label><div class="inline"><button type="button" id="cartRefreshOutputs">↻ Identificar saídas disponíveis</button></div><small id="cartOutputHint"></small></div>`;
 document.getElementById('cartEditLoop').closest('label').after(wrap);
 const picker=document.createElement('section');picker.className='cart-icon-picker';
 picker.innerHTML='<strong>Ícone individual deste botão</strong><input type="hidden" id="cartEditIcon" value=""><div id="cartIconChoices" class="cart-icon-choice-list" role="group" aria-label="Escolher ícone para este botão"></div><small>Escolha um ícone para este botão ou deixe em Automático.</small>';
 wrap.prepend(picker);
 picker.addEventListener('click',e=>{const choice=e.target.closest('[data-cart-icon]');if(choice)selectCartIcon(choice.dataset.cartIcon)});
 document.getElementById('cartEditNext').addEventListener('change',updateCartNextHint);document.getElementById('cartEditLoop').addEventListener('change',updateCartNextHint);
 document.getElementById('cartEditOutput').addEventListener('change',updateCartOutputHint);
 document.getElementById('cartRefreshOutputs').addEventListener('click',async()=>{const value=$('cartEditOutput').value;try{await detectOutputs(false);renderCartOutputOptions(value);toast('Lista de saídas de áudio atualizada.')}catch(error){toast('Não foi possível identificar as placas: '+error.message,true)}});
})();
document.addEventListener('click',async e=>{
 const b=e.target.closest('button');if(!b)return;
 if(b.dataset.cartEdit!==undefined){openCartEdit(Number(b.dataset.cartEdit));return}
 if(b.dataset.cartLoop!==undefined){const index=Number(b.dataset.cartLoop),loop=!cartOption(index).loop;await busy(b,async()=>{await cartChange(index,{loop});if(engine.overlayCart===index)engine.overlaySegment?.setLoop(loop);await globalThis.catarinaCartPoly?.setLoop?.(index,loop)});return}
 if(b.id==='cartCaptureShortcut'){capturingCartShortcut=true;b.textContent='Pressione as teclas…';$('cartShortcutHint').textContent='Pressione a combinação desejada. Esc cancela a captura.';$('cartEditShortcut').focus()}
 if(b.id==='cartClearShortcut'){cancelCartCapture();$('cartEditShortcut').value=''}
});
document.getElementById('cartColumns')?.addEventListener('change',e=>setCartColumns(e.target.value));
setCartColumns(cartColumns,false);
document.addEventListener('submit',async e=>{if(e.target.id!=='cartEditForm')return;e.preventDefault();await busy(e.submitter,saveCartEdit)});
document.addEventListener('contextmenu',e=>{const b=e.target.closest('[data-cart]');if(b){e.preventDefault();openCartEdit(Number(b.dataset.cart))}});
document.addEventListener('keydown',e=>{
 if(capturingCartShortcut&&$('cartEditDialog').open){e.preventDefault();e.stopImmediatePropagation();if(e.key==='Escape'){cancelCartCapture();return}const shortcut=cartEventShortcut(e);if(shortcut){$('cartEditShortcut').value=shortcut;cancelCartCapture()}return}
 if(e.repeat||e.isComposing||!state||document.querySelector('dialog[open]')||e.target.closest?.('input,textarea,select,[contenteditable="true"],[contenteditable=""]'))return;
 const shortcut=cartEventShortcut(e);if(!shortcut)return;const index=cartVisibleIndices().find(i=>cartOption(i).shortcut===shortcut)??-1;
 if(index<0)return;e.preventDefault();e.stopImmediatePropagation();triggerCart(index).catch(error=>toast(error.message,true));
},true);
document.addEventListener('close',e=>{if(e.target.id==='cartEditDialog')cancelCartCapture()},true);
