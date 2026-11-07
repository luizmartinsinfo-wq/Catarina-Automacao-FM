'use strict';
// Keep the TTS command manager in a Studio dialog. This deliberately moves
// the existing panel instead of cloning it, preserving all its event handlers.
(() => {
  const launch = document.getElementById('manageSpeechCommands');
  const panel = document.getElementById('speechCommandsPanel');
  if (!launch || !panel) return;

  const originalParent = panel.parentNode;
  const placeholder = document.createComment('Comandos TTS: posição original');
  originalParent.insertBefore(placeholder, panel);

  const dialog = document.createElement('dialog');
  dialog.id = 'studioSpeechCommandsDialog';
  dialog.className = 'studio-speech-commands-dialog';
  dialog.setAttribute('aria-labelledby', 'studioSpeechCommandsHeading');
  const head = document.createElement('div');
  head.className = 'studio-speech-commands-head';
  const title = document.createElement('div');
  title.innerHTML = '<small>CATARINA AUTOMAÇÃO FM</small><h2 id="studioSpeechCommandsHeading">Comandos e locutores</h2>';
  const close = document.createElement('button');
  close.type = 'button';
  close.className = 'studio-speech-commands-close';
  close.setAttribute('aria-label', 'Fechar e voltar ao Estúdio');
  close.textContent = '×';
  head.append(title, close);
  dialog.append(head);
  document.body.appendChild(dialog);

  function openCommands() {
    if (dialog.open) return;
    dialog.appendChild(panel);
    dialog.showModal();
    dialog.scrollTop = 0;
    close.focus();
  }

  function closeCommands() {
    if (dialog.open) dialog.close();
  }

  close.addEventListener('click', closeCommands);
  dialog.addEventListener('close', () => {
    placeholder.after(panel);
    // No view change occurred; the operator is already in the Studio.
    if (document.getElementById('view-studio')?.hidden === false) launch.focus();
  });
  dialog.addEventListener('click', (event) => {
    if (event.target === dialog) closeCommands();
  });

  // Capture before the older delegated handler can call showView('voices').
  document.addEventListener('click', (event) => {
    const button = event.target.closest?.('#manageSpeechCommands');
    if (!button) return;
    event.preventDefault();
    event.stopImmediatePropagation();
    openCommands();
  }, true);
})();
