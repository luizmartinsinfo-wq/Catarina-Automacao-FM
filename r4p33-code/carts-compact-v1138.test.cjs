'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const test=require('node:test');
const vm=require('node:vm');

const html=fs.readFileSync('web/index.html','utf8');
const code=fs.readFileSync('web/carts.js','utf8');
const css=fs.readFileSync('web/carts-compact-v1138.css','utf8');
const currentCss=fs.readFileSync('web/studio-compact-v1139.css','utf8');

test('painel tem opcao salva de 1/2/3 colunas com grade exata, nao auto-fit',()=>{
 assert.match(html,/id="cartColumns"[^>]*>\s*<option value="1">1<\/option>\s*<option value="2">2<\/option>\s*<option value="3">3<\/option>/);
 assert.match(code,/localStorage\.setItem\(CART_COLUMNS_KEY,String\(cartColumns\)\)/);
 assert.match(currentCss,/\[data-columns="1"\] #carts/);
 assert.match(currentCss,/grid-template-columns:repeat\(1,minmax\(0,1fr\)\)/);
 assert.match(css,/\[data-columns="3"\] #carts/);
 assert.match(css,/grid-template-columns:repeat\(3,minmax\(0,1fr\)\)/);
 assert.match(css,/grid-template-columns:repeat\(2,minmax\(0,1fr\)\)/);
});

test('trocar colunas altera a disposição e persiste no computador',()=>{
 const pane={dataset:{}},picker={value:''},saved=[];
 const storage={getItem:()=>null,setItem:(...values)=>saved.push(values)};
 const context=vm.createContext({document:{getElementById:id=>id==='studioButtonsPane'?pane:id==='cartColumns'?picker:null},localStorage:storage});
 const start=code.indexOf('const CART_COLUMNS_KEY='),end=code.indexOf('function cartNeighbor(');
 assert.ok(start>=0&&end>start);
 vm.runInContext('let lastCartGridColumns=3;\n'+code.slice(start,end),context);
 vm.runInContext('setCartColumns(3)',context);
 assert.equal(pane.dataset.columns,'3');
 assert.equal(picker.value,'3');
 assert.deepEqual(Array.from(saved.at(-1)),['catarina.cart-columns.v1138','3']);
 vm.runInContext('setCartColumns(2)',context);
 assert.equal(pane.dataset.columns,'2');
 assert.equal(picker.value,'2');
 vm.runInContext('setCartColumns(1)',context);
 assert.equal(pane.dataset.columns,'1');
 assert.equal(picker.value,'1');
});

test('nome personalizado aparece sozinho no botao e ajustes ficam no clique direito',()=>{
 assert.match(html,/id="cartEditLabel" maxlength="48"/);
 assert.match(code,/name=o\.label\|\|t\?\.title\|\|'Arraste um áudio'/);
 assert.match(code,/cartChange\(index,\{trackId:id,label,shortcut,loop,color,icon,next,outputDevice\}\)/);
 assert.doesNotMatch(code,/class="cart-tools"/);
 assert.doesNotMatch(code,/class="cart-audio-name"/);
 assert.match(code,/cart-loop-led/);
 assert.match(code,/addEventListener\('contextmenu'/);
 assert.doesNotMatch(code,/LOOP \$\{o\.loop\?'ON':'OFF'\}/);
});

test('trilha compacta preserva acao de iniciar e parar com rotulo acessivel',()=>{
 assert.match(html,/id="bedToggle"[^>]*aria-label="Iniciar trilha de fundo"/);
 assert.match(code,/setBedTogglePlaying\(playing\)/);
 assert.match(css,/#studioButtonsPane \.bed-bar #bedToggle/);
 assert.match(fs.readFileSync('web/app.js','utf8'),/setBedTogglePlaying\(true\)/);
 assert.match(fs.readFileSync('web/app.js','utf8'),/setBedTogglePlaying\(false\)/);
});
