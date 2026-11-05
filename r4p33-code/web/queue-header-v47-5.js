'use strict';
/* Reutiliza os MESMOS controles e listeners. Nao recria nem altera a grade. */
(() => {
 const actions=document.querySelector('.queue-panel .queue-head-actions');
 const controls=document.querySelector('.queue-panel .queue-center-controls');
 const pause=document.getElementById('queueQuickPause');
 if(actions&&controls&&pause&&pause.parentElement===actions){
  actions.insertBefore(controls,pause);
 }
})();
