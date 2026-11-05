'use strict';
function blockKindForRefs(ids){const tracks=ids.map(id=>entryTrack({trackId:id}));if(tracks.some(t=>t?.kind==='commercial'))return 'commercial';return tracks.length&&tracks.every(t=>t?.kind==='voice'||t?.kind==='news'||t?.kind==='reading')?'speech':'musical'}
function entryBlockKind(en,t=null){if(en?.blockId&&en.blockKind)return en.blockKind;if(en?.blockId){const ids=state.queue.filter(q=>q.blockId===en.blockId).map(q=>q.trackId);if(engine.active?.entry?.blockId===en.blockId)ids.push(engine.active.entry.trackId);if(ids.length&&blockKindForRefs(ids)==='commercial')return 'commercial'}return en?.blockKind||((t||entryTrack(en))?.kind==='commercial'?'commercial':(t||entryTrack(en))?.kind==='voice'||(t||entryTrack(en))?.kind==='news'||(t||entryTrack(en))?.kind==='reading'?'speech':'musical')}
function blockKindLabel(kind){return {commercial:'BLOCO COMERCIAL',musical:'PROGRAMAÇÃO MUSICAL',speech:'LOCUÇÕES E NOTÍCIAS'}[kind]||'PROGRAMAÇÃO'}
function queueGroupKey(en){return en.blockId||'manual-'+entryBlockKind(en)}
function queueBlockHeading(en){const kind=entryBlockKind(en),at=en.scheduledAt?new Date(en.scheduledAt).toLocaleTimeString('pt-BR',{hour:'2-digit',minute:'2-digit'}):'';let label=blockKindLabel(kind);if(at)label+=' · '+at;if(en.programName)label+=' · '+en.programName;else if(en.blockName&&!en.blockName.startsWith('Bloco comercial ·'))label+=' · '+en.blockName;else if(kind==='commercial'&&!at)label+=' · inserção manual';return `<div class="queue-block-heading block-kind-${kind}" data-block-kind="${kind}">${esc(label)}</div>`}
function queueSpeechDelivery(ref){
 if(ref?.startsWith('@SMART:'))return state?.smartScripts?.find(s=>'@SMART:'+s.id===ref)?.deliveryMode||'auto';
 if(ref?.startsWith('@TTS:'))return state?.speechCommands?.find(c=>'@TTS:'+c.id===ref)?.deliveryMode||'auto';
 return 'auto';
}
function queueCommandStyle(en,t){const ref=en?.trackId||'';
 if(ref.startsWith('@SMART:'))return 'queue-special-drop';
 if(ref.startsWith('@TTS:'))return 'queue-special-tts';
 if(ref==='@REFRAO')return 'queue-special-refrao';
 if(ref==='@PAUSA')return 'queue-special-pausa';
 if(ref==='@HC')return 'queue-special-clock';
 if(ref==='@MUSICA'||ref==='@VINHETA')return 'queue-special-auto';
 if(ref.startsWith('@LEITURA:'))return 'queue-special-reading';
 if(ref.startsWith('@PASTA:'))return 'queue-special-folder';
 if(t?.speech)return 'queue-special-generated';
 return '';
}
function queueCommandBadge(en,t){
 const style=queueCommandStyle(en,t);
 if(!style)return '';
 const names={
  'queue-special-drop':['✦','DROP INTELIGENTE'], 'queue-special-tts':['🎙','COMANDO TTS'],
  'queue-special-refrao':['♫','REFRÃO'], 'queue-special-pausa':['Ⅱ','PAUSA'],
  'queue-special-clock':['◷','HORA CERTA'], 'queue-special-auto':['↻','ESCOLHA DA GRADE'],
  'queue-special-reading':['✎','LEITURA TXT'], 'queue-special-folder':['▦','PASTA PROGRAMADA'],
  'queue-special-generated':['🎙','TTS GERADO']
 };
 const [icon,label]=names[style],mode=queueSpeechDelivery(en.trackId);
 return `<span class="queue-command-badge" aria-label="${esc(label)}"><span aria-hidden="true">${icon}</span> ${label}${(style==='queue-special-drop'||style==='queue-special-tts')&&mode==='text'?' · SÓ TEXTO':(style==='queue-special-drop'||style==='queue-special-tts')&&mode==='manual'?' · MANUAL':''}</span>`;
}
function speechQueueActions(en){
 if(!en.trackId.startsWith('@TTS:')&&!en.trackId.startsWith('@SMART:'))return '';
 const generating=speechQueue.statuses.get(en.id)?.type==='preparing';
 const textOnly=queueSpeechDelivery(en.trackId)==='text';
 // Icone exclusivo: microfone de estudio com estrela de geracao. Nao reutiliza
 // o simbolo da pasta, do player ou dos comandos de reordenacao da grade.
 const mic='<svg class="speech-prepare-icon" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.9" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><rect x="9" y="3" width="6" height="11" rx="3"/><path d="M6.5 10a5.5 5.5 0 0 0 11 0M12 15.5V20M9 20h6M19 2v5M16.5 4.5h5"/></svg>';
 return `<button type="button" class="speech-prepare${generating?' is-generating':''}" data-speech-prepare="${esc(en.id)}" title="${textOnly?'Preparar texto para leitura':'Gerar TTS'} agora, mantendo a posição do comando na grade" aria-label="${textOnly?'Preparar texto':'Gerar TTS'} para este comando" ${generating?'disabled aria-busy="true"':''}>${mic}<span>${generating?(textOnly?'Preparando texto…':'Gerando TTS…'):(textOnly?'Preparar texto':'Gerar TTS')}</span></button>`;
}
function speechQueueNote(en){return en.trackId.startsWith('@TTS:')||en.trackId.startsWith('@SMART:')?' · '+speechQueue.status(en):''}
