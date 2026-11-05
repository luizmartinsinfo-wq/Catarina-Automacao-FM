'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');

const explorer=fs.readFileSync('web/explorer.js','utf8');
assert.match(explorer,/title="\$\{esc\(f\.directory\?f\.name:explorerCleanAudioName\(f\.name\|\|folderName\(f\.path\)\)\)\}"/,
 'tooltip dos áudios usa só o nome do arquivo, sem extensão');
assert.doesNotMatch(explorer,/title="\$\{esc\(f\.path\)\}/,
 'tooltip não usa o caminho absoluto do arquivo');
assert.match(explorer,/title="\$\{esc\(r\.name\)\}"/,
 'pastas dos atalhos também exibem apenas o nome ao passar o mouse');
const cleanerStart=explorer.indexOf('function explorerCleanAudioName(');
const cleanerEnd=explorer.indexOf('function folderDragInfo(',cleanerStart);
assert.ok(cleanerStart>0&&cleanerEnd>cleanerStart);
const display=vm.createContext({
 state:{tracks:[]},$(){return {value:'bed'}},
 musicDisplayName({title}){return title},
});
vm.runInContext(explorer.slice(cleanerStart,cleanerEnd),display);
assert.equal(display.explorerCleanAudioName('TRILHA_ACORDA_CATARINA_(3).Mp3'),'TRILHA_ACORDA_CATARINA_(3)');
assert.equal(display.explorerCleanAudioName('TRILHA_ACORDA_CATARINA_(3).wav'),'TRILHA_ACORDA_CATARINA_(3)');
assert.equal(display.explorerDisplayName({directory:false,name:'TOP10_TRILHA.mp3',path:'C:\\Music\\TRILHAS\\TOP10_TRILHA.mp3'}),'TOP10_TRILHA');
assert.equal(display.explorerDisplayName({directory:true,name:'TRILHAS',path:'C:\\Music\\TRILHAS'}),'TRILHAS');
assert.equal(display.explorerCleanAudioName('ALBUM.2026.MP3'),'ALBUM.2026');
assert.equal(display.explorerCleanAudioName('VINHETAS'),'VINHETAS');

const icons=fs.readFileSync('web/folder-icons.js','utf8');
const start=icons.indexOf(' function markup(');
const end=icons.indexOf('\n window.catarinaFolderIcons=',start);
assert.ok(start>0&&end>start);
const ctx=vm.createContext({
 symbols:{bed:'🎹',music:'🎵'},
 chosen(path,kind){return String(path).includes('TRILHAS')?'bed':'music'},
 $(){return {value:'bed'}},
});
vm.runInContext(icons.slice(start,end),ctx);
const icon=ctx.markup('C:\\Users\\Luiz Martins\\Music\\TRILHAS\\TOP10_TRILHA.mp3',false);
assert.match(icon,/🎹/,'preserva o ícone personalizado da trilha');
assert.doesNotMatch(icon,/<small>|♫/,'remove o balão de nota musical sobre o ícone');
console.log('OK: nomes sem extensão, tooltip só com nome e ícone sem selo musical.');
