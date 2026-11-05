'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');

class Element{
 constructor(tag='div',className=''){this.tagName=tag;this.className=className;this.children=[];this.parent=null;this.id='';this.open=false}
 append(...nodes){for(const node of nodes){if(node.parent)node.parent.children.splice(node.parent.children.indexOf(node),1);node.parent=this;this.children.push(node)}}
 prepend(node){this.append(node);this.children.unshift(this.children.pop())}
 after(node){if(!this.parent)throw Error('No parent');if(node.parent)node.parent.children.splice(node.parent.children.indexOf(node),1);const i=this.parent.children.indexOf(this);this.parent.children.splice(i+1,0,node);node.parent=this.parent}
 setAttribute(name,value){this[name]=value}
 querySelector(selector){const all=this.querySelectorAll(selector);return all[0]||null}
 querySelectorAll(selector){const found=[];const token=selector.slice(1);const walk=element=>{for(const child of element.children){if(selector.startsWith('.')&&child.className.split(' ').includes(token)||selector.startsWith('#')&&child.id===token)found.push(child);walk(child)}};walk(this);return found}
}

const settings=new Element('section');settings.id='view-settings';
const routing=new Element('article','routing-panel');
const preview=new Element('article','native-lab-panel');
const carts=new Element('article','native-cart-test-panel');
const grade=new Element('article','native-grade-rehearsal');
const gradeGate=new Element('details','native-grade-studio-rehearsal');
const unrelated=new Element('article','weather-settings');
settings.append(routing,preview,carts,grade,gradeGate,unrelated);
const document={getElementById(id){return id==='view-settings'?settings:settings.querySelector('#'+id)},createElement(tag){return new Element(tag)}};
const source=fs.readFileSync('web/native-advanced-settings.js','utf8');
vm.runInNewContext(source,{document});
const advanced=document.getElementById('nativeAdvancedSettings');
assert.ok(advanced,'advanced settings group should exist');
assert.equal(advanced.open,false,'all audio laboratories should be collapsed by default');
assert.equal(settings.children.indexOf(advanced),settings.children.indexOf(routing)+1,'group should follow normal audio outputs');
const channels=advanced.querySelectorAll('.native-advanced-channel');
assert.equal(channels.length,3);
assert.ok(channels.every(channel=>channel.open===false),'each native channel should also start collapsed');
assert.equal(preview.parent,channels[0]);assert.equal(carts.parent,channels[1]);
assert.equal(grade.parent,channels[2]);assert.equal(gradeGate.parent,channels[2]);
assert.equal(unrelated.parent,settings,'non-audio settings must stay intact');
vm.runInNewContext(source,{document});
assert.equal(settings.querySelectorAll('.native-advanced-settings').length,1,'reload must not duplicate the group');
console.log('PASS: native audio labs grouped in a closed, idempotent settings section.');
