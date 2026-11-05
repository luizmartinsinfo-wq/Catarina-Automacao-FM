'use strict';
let txtBlockDraft=null,txtBlockSelected=-1,txtBlockDrag=-1;

function txtCodeInfo(code){
 const c=String(code||'').toUpperCase(),t=(state?.tracks||[]).find(t=>(t.code||'').toUpperCase()===c);
 if(t)return {title:codedTitle(t),kind:t.kind};
 const folder=(state?.audioFolders||[]).find(f=>f.code===c);
 if(folder)return {title:'PASTA · '+folder.name,kind:folder.kind||'music'};
 const speech=(state?.speechCommands||[]).find(s=>s.code===c);
 if(speech)return {title:'TTS · '+speech.name,kind:'voice'};
 const smart=(state?.smartScripts||[]).find(s=>s.code===c);
 if(smart)return {title:'LOCUTOR INTELIGENTE · '+smart.name,kind:'voice'};
 const reading=(state?.readings||[]).find(s=>s.code===c);
 if(reading)return {title:'LEITURA AO VIVO · '+reading.title,kind:'reading'};
 if(c==='VHT')return {title:'Vinheta automática',kind:'jingle'};
 const builtin=COMMANDS['@'+c];
 if(builtin)return {title:builtin.title,kind:builtin.kind};
 return {title:'ARQUIVO NÃO ENCONTRADO · '+c,kind:'missing'};
}

function renderTXTBlockItems(){
 const box=$('txtBlockItems');if(!box||!txtBlockDraft)return;
 box.innerHTML=txtBlockDraft.codes.length?txtBlockDraft.codes.map((code,i)=>{
  const info=txtCodeInfo(code);
  return `<div class="txt-editor-row ${txtBlockSelected===i?'selected':''}" data-txt-position="${i}" draggable="true" tabindex="0" title="Clique para selecionar; arraste para mudar a ordem"><span class="planned-code-num">${String(i+1).padStart(2,'0')}</span><span class="kind-dot kind-${esc(info.kind)}"></span><div class="queue-info"><strong>${esc(info.title)}</strong><small>${esc(code)}${info.kind==='missing'?' · Código ainda não cadastrado':''}</small></div><button type="button" data-txt-up="${i}" title="Subir">↑</button><button type="button" data-txt-down="${i}" title="Descer">↓</button><button type="button" class="danger" data-txt-remove="${i}" title="Remover deste horário">×</button></div>`;
 }).join(''):'<div class="txt-editor-empty">Este horário está vazio. Insira o primeiro código abaixo.</div>';
}

function openTXTBlockEditor(index,selected=-1){
 const block=txtPlanWindow.blocks?.[index];if(!block)return;
 if(block.conflict){toast('Resolva primeiro o conflito entre Catarina Grade/Mapa e Automação neste bloco.',true);return}
 txtBlockDraft={...block,codes:[...(block.codes||[])],chosenTrackIds:[...(block.chosenTrackIds||[])],added:false};
	$('txtBlockHard').checked=!!block.hardStart;
 $('txtBlockHard').disabled=true;
 $('txtBlockHard').title='Horário fixo definido no TXT original; ajuste no Catarina Maker ou Mapa.';
 txtBlockSelected=Number.isInteger(selected)&&selected>=0&&selected<txtBlockDraft.codes.length?selected:-1;
 const date=new Date(block.at);
 $('txtBlockTitle').textContent=(block.source==='MAPA'?'Comercial':'Programação musical')+' · '+date.toLocaleDateString('pt-BR',{weekday:'long',day:'2-digit',month:'long'})+' · '+date.toLocaleTimeString('pt-BR',{hour:'2-digit',minute:'2-digit'});
 $('txtBlockSource').textContent=block.source+' · EDITOR DE HORÁRIO';
 $('txtBlockFile').textContent='ALTERAÇÃO SALVA NA AUTOMAÇÃO · Esta programação continuará após reiniciar. O TXT original '+block.file+' permanece intacto. Para descartar, use ↺ Original.';
 const available=[{code:'HC',title:'Hora certa'},...(block.source==='MAPA'?[]:[{code:'MUSICA',title:'Música automática'}]),{code:'VHT',title:'Vinheta automática'},{code:'VINHETA',title:'Vinheta automática'},{code:'PAUSA',title:'Pausa'}];
 for(const t of state.tracks||[])if(t.code)available.push({code:t.code,title:codedTitle(t)});
 for(const f of state.audioFolders||[])if(f.code)available.push({code:f.code,title:'PASTA · '+f.name});
 for(const t of state.speechCommands||[])if(t.code)available.push({code:t.code,title:'TTS · '+t.name});
 for(const t of state.smartScripts||[])if(t.code)available.push({code:t.code,title:'DROP · '+t.name});
 for(const reading of state.readings||[])available.push({code:reading.code,title:'LEITURA AO VIVO · '+reading.title});
 $('txtCodeSuggestions').innerHTML=available.slice(0,4000).map(a=>`<option value="${esc(a.code)}" label="${esc(a.title)}"></option>`).join('');
 $('txtBlockCode').value='';renderTXTBlockItems();$('txtBlockDialog').showModal();
}

function insertTXTCode(){
 if(!txtBlockDraft)return;
 const value=$('txtBlockCode').value.trim().toLocaleUpperCase('pt-BR');
 if(!/^[\p{L}\p{N}_.-]{1,64}$/u.test(value)){toast('Informe um código sem espaços nem vírgulas.',true);return}
 const place=txtBlockSelected>=0?txtBlockSelected+1:txtBlockDraft.codes.length;
 txtBlockDraft.codes.splice(place,0,value);txtBlockDraft.chosenTrackIds.splice(place,0,'');txtBlockDraft.added=true;txtBlockSelected=place;
 $('txtBlockCode').value='';renderTXTBlockItems();$('txtBlockCode').focus();
}

function moveTXTCode(from,to){
 if(!txtBlockDraft||from<0||to<0||from>=txtBlockDraft.codes.length||to>=txtBlockDraft.codes.length||from===to)return;
 const [code]=txtBlockDraft.codes.splice(from,1);txtBlockDraft.codes.splice(to,0,code);
 const [chosen]=txtBlockDraft.chosenTrackIds.splice(from,1);txtBlockDraft.chosenTrackIds.splice(to,0,chosen);txtBlockSelected=to;renderTXTBlockItems();
}

document.addEventListener('click',e=>{
 const fold=e.target.closest('[data-plan-collapse]');
 if(fold){const block=txtPlanWindow.blocks?.[Number(fold.dataset.planCollapse)];if(!block)return;const key=block.source+'|'+block.at;if(txtCollapsedBlocks.has(key))txtCollapsedBlocks.delete(key);else txtCollapsedBlocks.add(key);renderQueue();return}
 const edit=e.target.closest('[data-plan-edit]');
 if(edit){const row=edit.closest('[data-plan-row]');openTXTBlockEditor(Number(edit.dataset.planEdit),row?Number(row.dataset.planPosition):-1);return}
 if(e.target.closest('#txtBlockCancel')){$('txtBlockDialog').close();txtBlockDraft=null;return}
 if(e.target.closest('#txtBlockAdd')){insertTXTCode();return}
 if(!e.target.closest('#txtBlockItems')||!txtBlockDraft)return;
 const up=e.target.closest('[data-txt-up]'),down=e.target.closest('[data-txt-down]'),remove=e.target.closest('[data-txt-remove]');
 if(up){moveTXTCode(Number(up.dataset.txtUp),Number(up.dataset.txtUp)-1);return}
 if(down){moveTXTCode(Number(down.dataset.txtDown),Number(down.dataset.txtDown)+1);return}
 if(remove){const i=Number(remove.dataset.txtRemove);txtBlockDraft.codes.splice(i,1);txtBlockDraft.chosenTrackIds.splice(i,1);txtBlockSelected=-1;renderTXTBlockItems();return}
 const row=e.target.closest('[data-txt-position]');if(row){txtBlockSelected=Number(row.dataset.txtPosition);renderTXTBlockItems()}
});

$('txtBlockItems').addEventListener('dragstart',e=>{const row=e.target.closest('[data-txt-position]');if(!row)return;txtBlockDrag=Number(row.dataset.txtPosition);e.dataTransfer.effectAllowed='move';e.dataTransfer.setData('text/plain',String(txtBlockDrag))});
$('txtBlockItems').addEventListener('dragover',e=>{const row=e.target.closest('[data-txt-position]');if(!row)return;e.preventDefault();e.dataTransfer.dropEffect='move';row.classList.add('drag-over')});
$('txtBlockItems').addEventListener('dragleave',e=>{e.target.closest('[data-txt-position]')?.classList.remove('drag-over')});
$('txtBlockItems').addEventListener('drop',e=>{const row=e.target.closest('[data-txt-position]');if(!row)return;e.preventDefault();moveTXTCode(txtBlockDrag,Number(row.dataset.txtPosition));txtBlockDrag=-1});
$('txtBlockItems').addEventListener('dragend',()=>{txtBlockDrag=-1;for(const row of $('txtBlockItems').querySelectorAll('.drag-over'))row.classList.remove('drag-over')});
$('txtBlockCode').addEventListener('keydown',e=>{if(e.key==='Enter'){e.preventDefault();insertTXTCode()}});
$('txtBlockDialog').addEventListener('close',()=>{txtBlockDraft=null;txtBlockSelected=-1});
$('txtBlockForm').addEventListener('submit',async e=>{
 e.preventDefault();if(!txtBlockDraft)return;
 await busy($('txtBlockSave'),async()=>{
  const {source,at,revision,liveRevision,codes}=txtBlockDraft;
  const result=await api('plan-block/live-edit',{source,at,revision,liveRevision,codes,chosenTrackIds:txtBlockDraft.chosenTrackIds,hardStart:$('txtBlockHard').checked});
  $('txtBlockDialog').close();txtBlockDraft=null;
  await refreshPlanWindow();
  toast('Bloco salvo na Automação, mesmo após reiniciar. TXT original preservado.');
 });
});
