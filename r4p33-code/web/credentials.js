'use strict';
const SAVED_KEY_MASK='••••••••••••••••';
let credentialState={google:false,openai:false,elevenlabs:false};
function renderCredentialState(){
 const input=$('ttsKey'),provider=$('ttsProvider').value;if(!input)return;const saved=!!credentialState[provider];
 if(input.dataset.provider!==provider){input.value=saved?SAVED_KEY_MASK:'';input.dataset.provider=provider}else if(saved&&!input.value)input.value=SAVED_KEY_MASK;
 $('ttsKeyStatus').textContent=saved?'✓ Chave salva neste computador':'Nenhuma chave salva para este serviço';$('ttsKeyStatus').classList.toggle('key-saved',saved);$('forgetTTSKey').disabled=!saved;$('saveTTSKey').textContent=saved?'Salvar / atualizar chave':'Salvar chave';
}
async function loadCredentialState(){credentialState=await api('credentials');renderCredentialState()}
async function saveTTSKey(){
 const provider=$('ttsProvider').value;if(provider==='windows')return;const input=$('ttsKey'),value=input.value.trim();
 if(value===SAVED_KEY_MASK&&credentialState[provider])return;if(!value)throw new Error('Cole sua chave de API para salvar.');
 await api('credentials',{provider,key:value});credentialState[provider]=true;input.value=SAVED_KEY_MASK;renderCredentialState();if(provider==='elevenlabs'&&window.refreshElevenLabsVoices)window.refreshElevenLabsVoices();
}
document.addEventListener('focusin',e=>{if(e.target.id==='ttsKey'&&e.target.value===SAVED_KEY_MASK)e.target.select()});
document.addEventListener('click',async e=>{const b=e.target.closest('button');if(!b)return;try{
 if(b.id==='saveTTSKey')await busy(b,async()=>{await saveTTSKey();toast('Chave salva. Ela será reutilizada ao abrir o programa.');renderCredentialState()});
 if(b.id==='forgetTTSKey'){const provider=$('ttsProvider').value;await api('credentials',{provider,remove:true});credentialState[provider]=false;$('ttsKey').value='';renderCredentialState();toast('Chave removida deste computador.')}
 }catch(error){toast(error.message,true)}});
