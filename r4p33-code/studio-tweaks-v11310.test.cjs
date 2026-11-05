'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const test=require('node:test');
const read=file=>fs.readFileSync('web/'+file,'utf8');

test('editor de vinhetas abre em janela nao modal, arrastavel e redimensionavel',()=>{
 const js=read('jingle-editor-v1139.js'),css=read('studio-tweaks-v11310.css');
 assert.match(js,/jingle-floating-window/);
 assert.match(js,/dialog\.show\(\)/);
 assert.doesNotMatch(js,/dialog\.showModal\(\)/);
 assert.match(js,/jingle-drag-title/);
 assert.match(js,/dragHead\.addEventListener\('pointerdown'/);
 assert.match(js,/dragHead\.addEventListener\('pointermove'/);
 assert.match(js,/jingleMaximize/);
 assert.match(css,/resize:both/);
 assert.match(css,/position:fixed/);
});

test('aba Leituras TXT nao imprime o caminho nem legendas de pastas no rodape',()=>{
 const html=read('index.html'),readings=read('readings.js'),old=read('studio-v48.js');
 assert.doesNotMatch(html,/id="readingFolder"/);
 assert.doesNotMatch(readings,/\$\('readingFolder'\)/);
 assert.doesNotMatch(old,/v48FolderLegend/);
 assert.match(html,/id="readingCards"/);
 assert.match(html,/id="newReading"/);
});

test('aba Leituras TXT mostra apenas arquivos e acoes, sem cabecalho ou busca',()=>{
 const html=read('index.html'),readings=read('readings.js');
 const pane=html.match(/<section id="studioReadingsPane".*?<\/section>/s)?.[0]||'';
 assert.ok(pane);
 assert.doesNotMatch(pane,/Textos para o locutor ler ao vivo/);
 assert.doesNotMatch(pane,/Escreva o TXT/);
 assert.doesNotMatch(pane,/readingSearch|Buscar título ou código/);
 assert.doesNotMatch(readings,/readingSearch/);
 assert.match(pane,/id="readingCards"/);
 assert.match(pane,/id="readingCount"/);
 assert.match(pane,/id="newReading"/);
});

test('aba Prompts TTS mantem pesquisa e mostra instrucao ao passar o mouse',()=>{
 const html=read('index.html'),prompts=read('prompt-library.js');
 const pane=html.match(/<section id="studioPromptsPane".*?<\/section>/s)?.[0]||'';
 const tab=html.match(/<button type="button" id="studioPromptsTab".*?<\/button>/s)?.[0]||'';
 assert.ok(pane);
 assert.doesNotMatch(pane,/Seus prompts de locução|Arraste o prompt até a posição/);
 assert.match(pane,/id="studioPromptSearch"/);
 assert.match(pane,/id="studioPromptShelf"/);
 assert.match(pane,/id="createStudioPrompt"/);
 assert.match(tab,/title="Arraste o prompt para a programação/);
 assert.match(prompts,/title="Arraste para a grade/);
});

test('alcas de expansao e scroll do estudio ganham destaque luminoso',()=>{
 const css=read('studio-tweaks-v11310.css');
 assert.match(css,/\.module-resize\.resize-e::after/);
 assert.match(css,/\.module-resize\.resize-s::after/);
 assert.match(css,/box-shadow:0 0 5px/);
 assert.match(css,/::-webkit-scrollbar-thumb/);
 assert.match(read('index.html'),/studio-tweaks-v11310\.css/);
});
