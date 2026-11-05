'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');

const statuses=new Map();
const state={speechCommands:[{id:'manchete',deliveryMode:'auto'},{id:'leitura',deliveryMode:'text'},{id:'manual',deliveryMode:'manual'}],smartScripts:[{id:'proxima',deliveryMode:'auto'}]};
const ctx=vm.createContext({state,speechQueue:{statuses},esc:value=>String(value).replace(/&/g,'&amp;').replace(/"/g,'&quot;')});
vm.runInContext(fs.readFileSync('web/block-groups.js','utf8'),ctx);

const manual={id:'abc-123',trackId:'@TTS:manchete'};
const normal=ctx.speechQueueActions(manual);
assert.match(normal,/>Gerar TTS<\/span>/,'comando da grade mostra texto completo');
assert.match(normal,/data-speech-prepare="abc-123"/,'mantem a acao existente de geracao');
assert.match(normal,/speech-prepare-icon/,'possui icone proprio');
assert.match(normal,/<svg [^>]*aria-hidden="true"/,'icone nao duplica a leitura acessivel');
assert.match(normal,/aria-label="Gerar TTS/,'botao possui nome acessivel');
assert.doesNotMatch(normal,/disabled/,'usuario pode gerar manualmente');

const smart=ctx.speechQueueActions({id:'smart-1',trackId:'@SMART:proxima'});
assert.match(smart,/>Gerar TTS<\/span>/,'comandos SMART tambem exibem o botao');
statuses.set('abc-123',{type:'preparing'});
const preparing=ctx.speechQueueActions(manual);
assert.match(preparing,/Gerando TTS…/,'mostra a geracao em andamento');
assert.match(preparing,/disabled aria-busy="true"/,'evita solicitar duas geracoes simultaneas');
assert.equal(ctx.speechQueueActions({id:'song-1',trackId:'music-1'}),'','musica comum nao recebe botao TTS');
assert.equal(ctx.speechQueueActions({id:'pause-1',trackId:'@PAUSA'}),'','PAUSA nao recebe botao TTS');

assert.match(ctx.speechQueueActions({id:'live',trackId:'@TTS:leitura'}),/Preparar texto/,'comando de texto nao pede geracao de voz');
assert.match(ctx.queueCommandBadge({trackId:'@TTS:manual'},{}),/COMANDO TTS · MANUAL/,'modo manual fica visivel na grade');
assert.match(ctx.queueCommandBadge({trackId:'@TTS:leitura'},{}),/COMANDO TTS · SÓ TEXTO/,'leitura ao vivo fica visivel');
assert.match(ctx.queueCommandBadge({trackId:'@SMART:proxima'},{}),/DROP INTELIGENTE/,'drop tem emblema dedicado');
for(const ref of ['@REFRAO','@PAUSA','@HC','@MUSICA','@VINHETA','@LEITURA:BOLETIM','@PASTA:music']){
 assert.match(ctx.queueCommandBadge({trackId:ref},{}),/queue-command-badge/,'comando '+ref+' precisa de destaque');
 assert.ok(ctx.queueCommandStyle({trackId:ref},{}).startsWith('queue-special-'));
}

const css=fs.readFileSync('web/tts-queue-button.css','utf8');
const html=fs.readFileSync('web/index.html','utf8');
assert.match(css,/\.queue-panel \.queue-item \.speech-prepare/,'estilo de destaque especifico da grade');
assert.match(css,/linear-gradient/,'cor de destaque propria');
assert.match(html,/href="\/tts-queue-button\.css"/,'visual incluido no executavel');
console.log('PASS: Gerar TTS tem botao destacado com microfone exclusivo, estados e acessibilidade.');
