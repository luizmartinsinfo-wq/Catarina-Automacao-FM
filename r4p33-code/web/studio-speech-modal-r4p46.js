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


// Register standalone bed folders without taking the operator away from Studio.
// The existing folders table remains the sole source of truth.
(() => {
  const toolbar = document.getElementById('manageSpeechCommands');
  const panel = document.querySelector('#view-library .folders-panel');
  if (!toolbar || !panel) return;
  const placeholder = document.createComment('Pastas cadastradas: posição original');
  panel.before(placeholder);

  const launch = document.createElement('button');
  launch.id = 'manageVoiceBedFolders';
  launch.type = 'button';
  launch.className = 'text-button';
  launch.textContent = '♫ Pastas de trilhas…';
  launch.title = 'Cadastrar pastas de trilhas TTS com sorteio e ocultar do Estúdio';
  toolbar.after(launch);

  const dialog = document.createElement('dialog');
  dialog.className = 'studio-speech-commands-dialog studio-bed-folders-dialog';
  dialog.setAttribute('aria-label', 'Pastas de trilhas TTS');
  const head = document.createElement('div');
  head.className = 'studio-speech-commands-head';
  head.innerHTML = '<div><small>CATARINA AUTOMAÇÃO FM</small><h2>Pastas de trilhas TTS</h2></div>';
  const close = document.createElement('button');
  close.type = 'button';
  close.className = 'studio-speech-commands-close';
  close.setAttribute('aria-label', 'Fechar e voltar ao Estúdio');
  close.textContent = '×';
  head.append(close);
  dialog.append(head);
  document.body.append(dialog);
  launch.addEventListener('click', () => {
    if (dialog.open) return;
    dialog.append(panel);
    dialog.showModal();
    dialog.scrollTop = 0;
    close.focus();
  });
  close.addEventListener('click', () => dialog.close());
  dialog.addEventListener('close', () => { placeholder.after(panel); launch.focus(); });
  dialog.addEventListener('click', event => { if (event.target === dialog) dialog.close(); });
})();
