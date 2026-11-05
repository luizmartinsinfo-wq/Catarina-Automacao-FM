'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');

const audioSource=fs.readFileSync('web/audio-playback.js','utf8');
const start=audioSource.indexOf('function loopingBedOnAir(');
const end=audioSource.indexOf('\nfunction playbackStart(',start);
assert.ok(start>=0&&end>start);
const decks=new Map();
function deckElement(){
 const children={
  'span:first-child':{textContent:''},strong:{textContent:''},small:{textContent:''},
 };
 const classes=new Set();
 return {children,classes,title:'',querySelector:selector=>children[selector],classList:{toggle:(name,on)=>on?classes.add(name):classes.delete(name)}};
}
for(const name of ['deckA','deckB','deckC'])decks.set(name,deckElement());
const context=vm.createContext({
 $:name=>decks.get(name)||null,
 state:{queue:[]},kinds:{bed:'Trilha',music:'Música'},
 entryTrack:()=>null,musicDisplayName:track=>track.title,
 duration:()=> '01:24',trackDuration:()=>84,
});
vm.runInContext(audioSource.slice(start,end),context);
vm.runInContext(fs.readFileSync('web/studio-v49.js','utf8'),context);
const makeDeck=(kind,loop)=>({track:{kind,title:'TOP10_TRILHA'},entry:{source:'manual'},segment:{loop,done:false},audio:{paused:false}});

assert.equal(context.loopingBedOnAir(makeDeck('bed',true)),true);
assert.equal(context.loopingBedOnAir(makeDeck('bed',false)),false);
assert.equal(context.loopingBedOnAir(makeDeck('music',true)),false);
assert.equal(context.loopingBedOnAir({track:{kind:'bed'},segment:{loop:true,done:true}}),false);

context.renderThreeDecks({active:makeDeck('bed',true),mode:'playing'});
assert.match(decks.get('deckA').children['span:first-child'].textContent,/TRILHA EM LOOP/);
assert.match(decks.get('deckA').children.small.textContent,/REPETINDO/);
assert.equal(decks.get('deckA').classes.has('deck-bed-loop'),true);

context.renderThreeDecks({active:makeDeck('music',false),mode:'playing'});
assert.match(decks.get('deckA').children['span:first-child'].textContent,/TOCANDO AGORA/);
assert.equal(decks.get('deckA').classes.has('deck-bed-loop'),false,'limpa o visual especial ao passar para música');

const program=fs.readFileSync('web/programming.js','utf8');
const styles=fs.readFileSync('web/bed-loop-v60.css','utf8');
const html=fs.readFileSync('web/index.html','utf8');
assert.match(program,/current-bed-loop/);
assert.match(program,/TRILHA EM LOOP/);
assert.match(styles,/\.current-program-item\.current-bed-loop/);
assert.match(styles,/\.catarina-current-progress-fill/);
assert.match(html,/bed-loop-v60\.css/);
console.log('OK: trilha em loop destacada; música comum não recebe o visual de loop.');
