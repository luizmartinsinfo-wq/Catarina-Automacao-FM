'use strict';
// Hide Chromium/Edge's generic menu (Voltar, Atualizar, Inspecionar, etc.)
// throughout the radio console. Keep the event bubbling so the application's
// own useful right-click actions still work: CUE, editar, carimbar, pastas.
document.addEventListener('contextmenu',event=>event.preventDefault(),{capture:true});

// Edge's copy/search mini toolbar can appear after double-click text selection,
// even though the regular context menu has already been disabled.
// Preserve text selection in fields and script-reading areas only.
const selectionStyle=document.createElement('style');
selectionStyle.textContent=`
  body, body * { -webkit-user-select:none; user-select:none; }
  input, textarea, select, option, [contenteditable],
  .live-reading-body, pre, code, [data-allow-selection] {
    -webkit-user-select:text!important; user-select:text!important;
  }
`;
document.head.appendChild(selectionStyle);
