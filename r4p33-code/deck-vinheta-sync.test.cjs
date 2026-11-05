const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');
const path=require('node:path');

function screen(active,queue,{reserved=null}={}){
 const cards=Object.fromEntries(['deckA','deckB','deckC'].map(id=>[id,{
  badge:{textContent:''},strong:{textContent:''},footer:{textContent:''},
  classList:{toggle(){}},querySelector(q){return q==='span:first-child'?this.badge:q==='strong'?this.strong:this.footer}
 }]));
 const known={song:{kind:'music',title:'Música'},jingle:{kind:'jingle',title:'Vinheta Catarina'},'@PAUSA':{id:'@PAUSA',kind:'voice',title:'PAUSA'}};
 const context=vm.createContext({state:{queue},window:{catarinaNativeOfficialPending:reserved},$:id=>cards[id],entryTrack:e=>e?known[e.trackId]:null,visibleQueueEntries:()=>reserved?[reserved.entry,...queue]:queue,loopingBedOnAir:()=>false,trackDuration:()=>10,duration:()=> '00:10',kinds:{music:'Música',jingle:'Vinheta',voice:'Locução'},musicDisplayName:t=>t.title});
 const source=fs.readFileSync(path.join(__dirname,'web/studio-v49.js'),'utf8').split('// A dedicated setting')[0];
 vm.runInContext(source,context);
 context.renderThreeDecks({active,mode:'playing',nativeOfficial:!!reserved,previousMusicalTrack:known.song});
 return cards;
}

test('vinheta manual tocando é reconhecida no Deck B, independentemente do bloco',()=>{
 const cards=screen({track:{kind:'jingle',title:'Vinheta manual'},entry:{blockKind:'manual'},audio:{paused:false}},[]);
 assert.match(cards.deckB.badge.textContent,/VINHETA NO AR/);
 assert.equal(cards.deckB.strong.textContent,'Vinheta manual');
});

test('Deck B informa vinheta aguardando após uma PAUSA, sem esconder o Deck C',()=>{
 const cards=screen({track:{kind:'music',title:'Música'},entry:{blockKind:'musical'},audio:{paused:false}},[{trackId:'@PAUSA'},{trackId:'jingle'}]);
 assert.equal(cards.deckB.strong.textContent,'Vinheta Catarina');
 assert.match(cards.deckB.footer.textContent,/APÓS PAUSA/);
 assert.equal(cards.deckC.strong.textContent,'PAUSA');
});

test('Deck B mostra vinheta reservada pelo WASAPI, mesmo removida temporariamente da fila interna',()=>{
 const reserved={entry:{id:'preparada',trackId:'@PASTA:vinhetas'},track:{id:'vinheta-real',kind:'jingle',title:'Você nessa sintonia'}};
 const cards=screen({track:{kind:'music',title:'Henrique & Juliano'},entry:{blockKind:'musical'},audio:{paused:false}},[{id:'proxima',trackId:'song'}],{reserved});
 assert.equal(cards.deckB.strong.textContent,'Você nessa sintonia');
 assert.match(cards.deckB.footer.textContent,/PRÓXIMA/);
 assert.equal(cards.deckC.strong.textContent,'Música');
});

test('Deck B não inventa vinheta quando a próxima inserção reservada é música',()=>{
 const reserved={entry:{id:'primeiro',trackId:'song'},track:{id:'song',kind:'music',title:'Próxima música'}};
 const cards=screen({track:{kind:'music',title:'No ar'},entry:{blockKind:'musical'},audio:{paused:false}},[{id:'depois',trackId:'jingle'}],{reserved});
 assert.equal(cards.deckB.strong.textContent,'Sem vinheta na sequência');
 assert.equal(cards.deckC.strong.textContent,'Próxima música');
});
