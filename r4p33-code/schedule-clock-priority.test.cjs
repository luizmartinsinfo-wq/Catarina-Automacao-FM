'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');

const app = fs.readFileSync('web/app.js', 'utf8');
const from = app.indexOf('async function applyScheduleTick(result){');
const to = app.indexOf('async function init(){', from);
assert.ok(from >= 0 && to > from, 'o processamento de horários deve existir');
assert.match(app.slice(to), /await applyScheduleTick\(result\)/, 'o timer deve chamar o processamento prioritário');
const workflow = app.slice(from, to);

function scenario(mode = 'playing', automatic = true) {
 const calls = [];
 let unlockRefresh;
 const refreshGate = new Promise(resolve => { unlockRefresh = resolve; });
 const sandbox = {
  handlePlanTick: () => calls.push('estado-do-plano'),
  handleTXTWatch: () => calls.push('monitor-txt'),
  engine: {
   mode, automatic,
   hardAdvance: async () => { calls.push('virada-no-horario'); }
  },
  refresh: async () => { calls.push('atualizar-tela'); await refreshGate; },
  refreshUpcoming: async () => { calls.push('proximos-itens'); },
  refreshPlanWindow: async () => { calls.push('janela-grade'); },
  toast: () => calls.push('avisar'),
 };
 vm.runInNewContext(workflow, sandbox);
 return {calls, unlockRefresh, tick:result => sandbox.applyScheduleTick(result)};
}

(async () => {
 const hard = scenario();
 const pending = hard.tick({interrupt:true, inserted:1, clockBlocks:1});
 await Promise.resolve();
 assert.deepEqual(hard.calls.slice(0, 3), ['estado-do-plano', 'monitor-txt', 'virada-no-horario'], 'a virada deve preceder atualização lenta');
 assert.ok(!hard.calls.includes('proximos-itens'), 'o trabalho lento ainda está em andamento');
 hard.unlockRefresh();
 await pending;
 assert.deepEqual(hard.calls, ['estado-do-plano', 'monitor-txt', 'virada-no-horario', 'atualizar-tela', 'proximos-itens', 'janela-grade', 'avisar']);

 const manual = scenario('playing', false);
 const manualPending = manual.tick({interrupt:true, inserted:1});
 manual.unlockRefresh();
 await manualPending;
 assert.ok(!manual.calls.includes('virada-no-horario'), 'não interromper reprodução manual');

 const held = scenario('held');
 const heldPending = held.tick({interrupt:true, inserted:1});
 held.unlockRefresh();
 await heldPending;
 assert.ok(!held.calls.includes('virada-no-horario'), 'não ultrapassar PAUSA do locutor');

 console.log('PASS: horários marcados têm prioridade sobre a interface e respeitam PAUSA/manual.');
})().catch(error => {console.error(error); process.exitCode = 1;});
