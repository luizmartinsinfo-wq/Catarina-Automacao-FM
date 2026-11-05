'use strict';
// Three logical on-air slots. Actual playback continues using the existing
// tested, two-buffer crossfade engine; no extra sound output is created.
function renderThreeDecks(player) {
 // A WASAPI transition can reserve the upcoming audio outside state.queue.
 // Use the same visible sequence as the grade; otherwise Deck B incorrectly
 // says there is no jingle while the reserved jingle is displayed below.
 const active=player.active,now=active?.track||null;
 const queue=typeof visibleQueueEntries==='function'?visibleQueueEntries():state?.queue||[];
 const reserved=player.nativeOfficial?window.catarinaNativeOfficialPending:null;
 const deckTrack=entry=>reserved?.entry?.id&&entry?.id===reserved.entry.id?reserved.track:entryTrack(entry);
 const playing=player.mode==='playing'&&active&&!active.audio.paused;
 const bedLoop=loopingBedOnAir(active);
 $('deckA')?.classList.toggle('deck-bed-loop',bedLoop);
 // A manually inserted jingle can belong to a generic block. The native
 // player and the visual deck must classify the same on-air track by its
 // actual kind, not by the block that originally held the file.
 const jingleOnAir=now?.kind==='jingle';
 // PAUSA is a real operator stop, but does not erase the jingle that follows
 // it. Look ahead only until the next music/commercial/reading; never claim
 // that a later block's unrelated jingle is about to play.
 let upcomingJingleIndex=-1;
 for(let i=0;i<Math.min(queue.length,8);i++){
  const candidate=deckTrack(queue[i]);
  if(candidate?.kind==='jingle'){upcomingJingleIndex=i;break}
  if(candidate&&['music','commercial','reading'].includes(candidate.kind))break;
 }
 const jingleWaiting=!jingleOnAir&&upcomingJingleIndex>=0;
 const nextEntry=queue[jingleWaiting&&upcomingJingleIndex===0?1:0],nextAudio=deckTrack(nextEntry);
 function set(id,label,t,detail,lit=false) {
  const card=$(id);if(!card)return;
  const badge=card.querySelector('span:first-child');if(badge.textContent!==label)badge.textContent=label;
  card.querySelector('strong').textContent=t?musicDisplayName(t):detail;
  const footer=card.querySelector('small');footer.textContent=t?((kinds[t.kind]||'Áudio')+' · '+duration(trackDuration(t))+(detail?' · '+detail:'')):(id==='deckB'?'Passagem entre músicas':'Saída OFICIAL');
  card.classList.toggle('active',!!lit);card.title=t?musicDisplayName(t)+' · '+(detail||'') : detail;
 }
 if(jingleOnAir) {
  set('deckA','DECK A · ÚLTIMA MÚSICA',player.previousMusicalTrack,'Aguardando a próxima música',false);
  set('deckB',playing?'DECK B · VINHETA NO AR':'DECK B · VINHETA',now,playing?'NO AR':'PAUSADA',playing);
 } else {
  set('deckA',bedLoop?'DECK A · ↻ TRILHA EM LOOP':'DECK A · TOCANDO AGORA',now,now?(bedLoop?(playing?'REPETINDO · até avançar':'PAUSADA · loop até avançar'):active?.segment?.loop?'LOOP · até avançar':active?.entry?.source||''):'Nenhuma música em reprodução',playing);
  const beforeJingle=jingleWaiting?queue.slice(0,upcomingJingleIndex):[];
  const afterPause=beforeJingle.some(entry=>entry.trackId==='@PAUSA');
  set('deckB','DECK B · VINHETA',jingleWaiting?deckTrack(queue[upcomingJingleIndex]):null,jingleWaiting?(afterPause?'APÓS PAUSA':upcomingJingleIndex===0?'PRÓXIMA':'NA FILA'):now?.kind==='commercial'||active?.entry?.blockKind==='commercial'?'Intervalo comercial · sem vinheta':'Sem vinheta na sequência',false);
 }
 set('deckC',nextAudio?.kind==='music'?'DECK C · PRÓXIMA MÚSICA':'DECK C · PRÓXIMA INSERÇÃO',nextAudio,nextAudio?nextEntry?.source||'Programação':'Fila vazia',false);
}

// A dedicated setting controls musical-block jingles, independently of the
// pre-existing empty-queue automatic music/jingle rotation.
(() => {
 const after=$('setInterleave')?.closest('label');
 if(!after)return;
 const label=document.createElement('label');label.className='check-row';
 label.innerHTML='<input id="setMusicJingles" type="checkbox"> Inserir vinheta automaticamente entre músicas do mesmo bloco musical';
 after.after(label);
 const note=document.createElement('small');
 note.className='muted';note.textContent='Usa vinhetas cadastradas (não CARIMBOS), toca o áudio conforme IN/OUT e transições salvas, não duplica vinhetas existentes e nunca altera o TXT.';
 label.after(note);
 // Saved transition defaults legitimately use 0.05 s. The older form's
 // 0.1-second HTML step rejects those values and silently blocks Save.
 for(const input of document.querySelectorAll('#settingsForm [data-transition-field]'))input.step='0.01';
 const oldRender=renderSettings;
 renderSettings=function(){oldRender();$('setMusicJingles').checked=state?.settings?.musicJingles!==false};
})();
