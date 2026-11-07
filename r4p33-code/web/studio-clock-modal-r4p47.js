'use strict';
// R4P47: the HC gear opens a small Studio dialog instead of navigating to Settings.
// Reuse the original form so its validation, voice selection and save handlers
// remain intact; no audio engine, HC queue logic or settings data is changed.
(() => {
  const launcher = document.getElementById('configureClockCommand');
  const panel = document.getElementById('clockSettingsPanel');
  if (!launcher || !panel) return;
  const anchor = document.createComment('Painel HC: posição original');
  panel.before(anchor);

  const dialog = document.createElement('dialog');
  dialog.id = 'studioClockConfigDialog';
  dialog.className = 'studio-speech-commands-dialog studio-clock-config-dialog';
  dialog.setAttribute('aria-labelledby', 'studioClockConfigHeading');

  const header = document.createElement('div');
  header.className = 'studio-speech-commands-head';
  const heading = document.createElement('div');
  heading.innerHTML = '<small>CATARINA AUTOMAÇÃO FM</small><h2 id="studioClockConfigHeading">Configurar hora certa · HC</h2>';
  const close = document.createElement('button');
  close.type = 'button';
  close.className = 'studio-speech-commands-close';
  close.textContent = '✕ Voltar ao Estúdio';
  close.setAttribute('aria-label', 'Fechar configuração da hora certa e voltar ao Estúdio');
  header.append(heading, close);
  dialog.append(header);
  document.body.append(dialog);

  function openClock() {
    if (dialog.open) return;
    dialog.append(panel);
    dialog.showModal();
    dialog.scrollTop = 0;
    close.focus({ preventScroll: true });
  }
  function closeClock() {
    if (dialog.open) dialog.close();
  }
  close.addEventListener('click', closeClock);
  dialog.addEventListener('click', event => {
    if (event.target === dialog) closeClock();
  });
  dialog.addEventListener('close', () => {
    anchor.after(panel);
    if (launcher.isConnected) launcher.focus({ preventScroll: true });
  });

  // The legacy click handler calls showView('settings'); capture first so that
  // opening HC never leaves the Studio or interrupts a playing track.
  document.addEventListener('click', event => {
    if (!event.target.closest?.('#configureClockCommand')) return;
    event.preventDefault();
    event.stopImmediatePropagation();
    openClock();
  }, true);
})();
