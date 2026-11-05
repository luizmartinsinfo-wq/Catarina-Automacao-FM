'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');

const src=fs.readFileSync('web/explorer.js','utf8');
const preamble=src.slice(0,src.indexOf('function folderName('));
const listeners=new Map();
const field={value:'',name:'old-query',autocomplete:'on',
 addEventListener(name,handler){listeners.set(name,handler)}};
let watch,cleared=0,rendered=0;
const context={
 document:{getElementById:()=>field},
 window:{addEventListener(name,handler){listeners.set('window:'+name,handler)}},
 crypto:{randomUUID:()=> 'test-unique'},
 setInterval(fn){watch=fn;return 1},clearInterval(){watch=null},
 cancelExplorerSearch(){cleared++},renderExplorer(){rendered++},
};
vm.createContext(context);
vm.runInContext(preamble,context);
assert.equal(field.value,'');
assert.equal(field.name,'catarina-explorer-test-unique');
assert.equal(typeof watch,'function');

// Browser restores a query after an arbitrarily long idle period.
field.value='CARLOS SOUZA';watch();
assert.equal(field.value,'');
assert.equal(cleared,1);

// Clicking/touching the search makes the next text an intentional query.
listeners.get('pointerdown')();
assert.equal(watch,null);
field.value='CARLOS SOUZA';
listeners.get('input')({stopImmediatePropagation(){throw Error('blocked user input')}});
assert.equal(field.value,'CARLOS SOUZA');
assert.equal(rendered,0);
console.log('PASS: busca antiga descartada; pesquisa iniciada pelo operador preservada.');
