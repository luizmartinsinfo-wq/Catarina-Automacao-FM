'use strict';
const DEFAULT_TTS_INSTRUCTION='Fale em português brasileiro, com naturalidade, boa dicção e ritmo de apresentação de rádio. Respeite o texto fornecido.';
const ttsVoiceMemory={};let ttsVoiceContext='';
function selectedTTSVoice(){return ($('ttsProvider').value==='google'&&$('ttsCustomVoice').value.trim())||($('ttsProvider').value==='elevenlabs'&&$('ttsElevenVoiceId').value.trim())||$('ttsVoice').value}
function ttsContext(){return $('ttsProvider').value+'|'+selectedTTSVoice()}
function providerName(provider){return {google:'Google',openai:'OpenAI',windows:'Windows',elevenlabs:'ElevenLabs'}[provider]||provider}
function renderTTSInstructionList(){
 const select=$('ttsPreset');if(!state||!select)return;const chosen=select.value;
 select.innerHTML='<option value="">Nova instrução / seleção manual</option>'+(state.ttsPresets||[]).slice().sort((a,b)=>a.name.localeCompare(b.name,'pt-BR')).map(p=>`<option value="${esc(p.id)}">${esc(p.name)} · ${esc(p.voice)} (${esc(providerName(p.provider))})${p.autoLoad?' ★':''}</option>`).join('');
 if((state.ttsPresets||[]).some(p=>p.id===chosen))select.value=chosen;
 $('deleteTTSPreset').disabled=!select.value;
}
function fillTTSInstruction(p){
 $('ttsPreset').value=p?.id||'';$('ttsPresetName').value=p?.name||'';$('ttsPresetAuto').checked=p?.autoLoad??true;$('ttsInstruction').value=p?.instruction||DEFAULT_TTS_INSTRUCTION;
 if(p){const value=String(p.speed);if(!Array.from($('ttsSpeed').options).some(o=>o.value===value))$('ttsSpeed').insertAdjacentHTML('beforeend',`<option value="${esc(value)}">${esc(value.replace('.',','))} · Salva na instrução</option>`);$('ttsSpeed').value=value}
 $('deleteTTSPreset').disabled=!p;
 $('ttsPresetHint').textContent=p?`${providerName(p.provider)} · ${p.voice}${p.autoLoad?' · Carrega automaticamente ao selecionar esta voz':''}`:`${providerName($('ttsProvider').value)} · ${selectedTTSVoice()||'Escolha uma voz'} · Nenhuma instrução carregada`;
}
function syncTTSVoiceContext(force=false){
 const key=ttsContext();renderTTSInstructionList();if(!force&&key===ttsVoiceContext)return;ttsVoiceContext=key;
 const p=(state?.ttsPresets||[]).find(p=>p.provider===$('ttsProvider').value&&p.voice===selectedTTSVoice()&&p.autoLoad);fillTTSInstruction(p);
}
function applyTTSPreset(p){
 $('ttsProvider').value=p.provider;ttsVoiceMemory[p.provider]=p.provider==='google'&&p.voice.startsWith('voice_')?googleVoiceNames[0]:p.voice;
 $('ttsCustomVoice').value='';renderVoices();
 if(p.provider==='google'&&!googleVoiceNames.includes(p.voice))$('ttsCustomVoice').value=p.voice;else if(p.provider==='elevenlabs'&&!Array.from($('ttsVoice').options).some(o=>o.value===p.voice))$('ttsElevenVoiceId').value=p.voice;else $('ttsVoice').value=p.voice;
 ttsVoiceContext=ttsContext();renderTTSInstructionList();fillTTSInstruction(p);
}
function automaticSpeechTitle(text){const words=text.replace(/[\u0000-\u001f\u007f]/g,' ').trim().split(/\s+/).filter(Boolean);let title='';for(const word of words){if(Array.from(title).length+Array.from(word).length+1>90)break;title+=(title?' ':'')+word}if(!title&&words.length)title=Array.from(words[0]).slice(0,90).join('');return title.replace(/[ .,:;!?–—-]+$/g,'')||'Locução TTS'}
function updateSpeechTitlePreview(){const text=$('ttsText').value,title=$('ttsTitle').value.trim();$('ttsTitleHint').textContent=title?'Nome do áudio: '+title:text.trim()?'Nome automático: '+automaticSpeechTitle(text):'Deixe vazio para criar um nome a partir do texto da locução.'}
document.addEventListener('change',e=>{
 if(e.target.id==='ttsVoice'||e.target.id==='ttsCustomVoice'||e.target.id==='ttsElevenVoiceId')syncTTSVoiceContext();
 if(e.target.id==='ttsPreset'){const p=(state.ttsPresets||[]).find(p=>p.id===e.target.value);if(p)applyTTSPreset(p);else{$('ttsPresetName').value='';$('deleteTTSPreset').disabled=true;$('ttsPresetAuto').checked=true}}
});
document.addEventListener('input',e=>{if(e.target.id==='ttsText'||e.target.id==='ttsTitle')updateSpeechTitlePreview()});
document.addEventListener('click',async e=>{const b=e.target.closest('button');if(!b)return;try{
 if(b.id==='newTTSPreset'){$('ttsPreset').value='';$('ttsPresetName').value='';$('ttsPresetAuto').checked=true;$('deleteTTSPreset').disabled=true;$('ttsPresetName').focus();$('ttsPresetHint').textContent='Dê um nome e salve. O texto atual pode ser usado como base.'}
 if(b.id==='saveTTSPreset')await busy(b,async()=>{const p=await change('tts-preset',{preset:{id:$('ttsPreset').value,name:$('ttsPresetName').value,provider:$('ttsProvider').value,voice:selectedTTSVoice(),instruction:$('ttsInstruction').value,speed:Number($('ttsSpeed').value),autoLoad:$('ttsPresetAuto').checked}});applyTTSPreset(p);toast('Instrução salva com voz e velocidade. Ela estará disponível nas próximas aberturas.')});
 if(b.id==='deleteTTSPreset'&&$('ttsPreset').value&&await appConfirm('Excluir esta instrução salva?',{title:'Excluir instrução TTS',danger:true,confirmLabel:'Excluir'}))await busy(b,async()=>{await change('tts-preset',{preset:{id:$('ttsPreset').value},remove:true});syncTTSVoiceContext(true);toast('Instrução excluída.')});
 }catch(error){toast(error.message,true)}});
