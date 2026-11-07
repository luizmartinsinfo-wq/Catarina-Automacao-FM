'use strict';
// The user's API key is held only by the Go backend. The browser receives
// voice names and IDs, never the stored secret.
window.catarinaElevenLabsVoices = [];
window.refreshElevenLabsVoices = async function refreshElevenLabsVoices() {
  const button = document.getElementById('refreshElevenVoices');
  if (button) button.disabled = true;
  try {
    const response = await api('elevenlabs-voices');
    const voices = Array.isArray(response.voices) ? response.voices : [];
    window.catarinaElevenLabsVoices = voices.filter(v => v.voice_id && v.name);
    if (document.getElementById('ttsProvider')?.value === 'elevenlabs') {
      const chosen = document.getElementById('ttsVoice')?.value;
      renderVoices();
      const select = document.getElementById('ttsVoice');
      if (chosen && Array.from(select.options).some(option => option.value === chosen)) select.value = chosen;
    }
    toast(`${window.catarinaElevenLabsVoices.length} voz(es) ElevenLabs disponível(is).`);
  } catch (error) {
    toast('Não foi possível listar as vozes ElevenLabs: ' + error.message, true);
  } finally {
    if (button) button.disabled = false;
  }
};
document.addEventListener('click', event => {
  if (event.target.closest?.('#refreshElevenVoices')) {
    window.refreshElevenLabsVoices();
  }
});
document.addEventListener('change', event => {
  if (event.target.id === 'ttsVoice' && document.getElementById('ttsProvider')?.value === 'elevenlabs') {
    document.getElementById('ttsElevenVoiceId').value = '';
  }
});
