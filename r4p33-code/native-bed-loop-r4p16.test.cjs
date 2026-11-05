'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');

const native = fs.readFileSync('web/native-program-official.js', 'utf8');
const begin = native.indexOf(' const info=t=>');
const finish = native.indexOf(' // This extrapolates only the *visual*', begin);
assert.ok(begin >= 0 && finish > begin, 'funções do deck WASAPI presentes');
const context = vm.createContext({programLoop: t => t?.kind === 'bed'});
vm.runInContext(native.slice(begin, finish), context);

const bed = vm.runInContext('virtualDeck({id:"trilha",kind:"bed",duration:12},{id:"slot-1"})', context);
const song = vm.runInContext('virtualDeck({id:"musica",kind:"music",duration:12},{id:"slot-2"})', context);
assert.equal(bed.segment.loop, true, 'deck WASAPI deve reconhecer trilha em LOOP');
assert.equal(song.segment.loop, false, 'música normal não deve repetir');
context.bed = bed;
context.song = song;
assert.equal(vm.runInContext('nativeProgramAutoPrefetchAllowed(bed)', context), false,
  'a próxima GRADE/MAPA não pode substituir automaticamente uma trilha em LOOP');
assert.equal(vm.runInContext('nativeProgramAutoPrefetchAllowed(song)', context), true,
  'músicas continuam tendo antecipação automática');
assert.doesNotMatch(native, /if\(this\.mode==='held'\|\|state\?\.pauseHold\|\|this\.active\?\.segment\?\.loop\)return/,
  'Próximo manual deve avançar mesmo durante o LOOP');

const compact = fs.readFileSync('web/studio-compact-v1139.css', 'utf8');
const badges = fs.readFileSync('web/bed-loop-v60.css', 'utf8');
assert.match(compact, /\.cart-loop-led\s*\{[\s\S]*?font-size:20px/,
  'o indicador de LOOP dos botões deve ser mais visível');
assert.match(badges, /\.bed-loop-badge svg\s*\{width:26px/,
  'a grade deve mostrar um ícone de repetição maior');
console.log('OK: LOOP WASAPI identificado, sem pré-carga automática; Próximo habilitado; ícones maiores.');
