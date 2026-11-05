'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const vm=require('node:vm');

class MiniElement{
 constructor(tag='div',name=''){
  this.tagName=tag.toUpperCase();this.className=name;this.id='';this.parentElement=null;this.children=[];
  this.dataset={};this.hidden=false;this.tabIndex=0;this.attrs={};this.listeners={};this.scrollTop=0;
  this.classList={contains:value=>this.className.split(' ').includes(value)};
 }
 get isConnected(){let node=this;while(node){if(node===root)return true;node=node.parentElement}return false}
 append(...nodes){for(const node of nodes){if(node.parentElement)node.parentElement.children.splice(node.parentElement.children.indexOf(node),1);node.parentElement=this;this.children.push(node)}}
 after(node){const parent=this.parentElement;if(!parent)return;if(node.parentElement)node.parentElement.children.splice(node.parentElement.children.indexOf(node),1);node.parentElement=parent;parent.children.splice(parent.children.indexOf(this)+1,0,node)}
 setAttribute(name,value){this.attrs[name]=value}
 getAttribute(name){return this.attrs[name]}
 addEventListener(name,cb){this.listeners[name]=cb}
 focus(){}
 closest(selector){let node=this;while(node){if(node.matches(selector))return node;node=node.parentElement}return null}
 matches(selector){
  if(selector.startsWith('#'))return this.id===selector.slice(1);
  if(selector.startsWith('.'))return this.classList.contains(selector.slice(1));
  const attr=/^\[data-([a-z-]+)="([^"]+)"\]$/.exec(selector);
  if(attr){const key=attr[1].replace(/-([a-z])/g,(_,v)=>v.toUpperCase());return this.dataset[key]===attr[2]}
  return this.tagName.toLowerCase()===selector;
 }
 querySelector(selector){
  if(selector==='.panel-head h2')return this.heading?{textContent:this.heading}:null;
  for(const node of this.children){if(node.matches(selector))return node;const sub=node.querySelector(selector);if(sub)return sub}
  return null;
 }
 querySelectorAll(selector){const out=[];for(const node of this.children){if(node.matches(selector))out.push(node);out.push(...node.querySelectorAll(selector))}return out}
}
let root;
const element=(tag,name,id)=>{const result=new MiniElement(tag,name);result.id=id||'';return result};

test('organização preserva os painéis e cadastros reais sem criar duplicatas',()=>{
 root=element('main');const settings=element('section','','view-settings');root.append(settings);
 const appearance=element('article','panel appearance-settings','appearanceSettingsPanel');
 const folders=element('section','folder-settings-section','folderSettingsSection');
 const folderPanels=['folders-panel','studio-folder-settings','explorer-admin-settings','media-default-paths','folder-icon-settings'].map(name=>element('article','panel '+name));
 for(const p of folderPanels)folders.append(p);
 const clock=element('article','panel clock-settings','clockSettingsPanel');
 const rules=element('article','panel grade-rules-panel');
 const audio=element('div','settings-grid');
 const player=element('article','panel');player.heading='Reprodução';
 const data=element('article','panel');data.heading='Dados e operação';
 const vu=element('article','panel vu-settings-panel');audio.append(player,data,vu);
 const weather=element('article','panel weather-settings');
 const routing=element('article','panel routing-panel');
 settings.append(clock,weather,audio,folders,rules,routing,appearance);
 const locals=new Map();
 const context={
  document:{getElementById:id=>root.querySelector('#'+id),createElement:tag=>element(tag),activeElement:null},
  localStorage:{getItem:k=>locals.get(k)||null,setItem:(k,v)=>locals.set(k,v)},window:{},showView(){},
 };
 const source=fs.readFileSync(path.join(__dirname,'web','settings-hub-v1137.js'),'utf8');
 vm.runInNewContext(source,context);
 const hub=settings.querySelector('#settingsHubV1137');assert(hub);
 assert.equal(context.window.catarinaSettingsHub.panes.appearance.querySelector('#appearanceSettingsPanel'),appearance);
 assert.equal(context.window.catarinaSettingsHub.panes.folders.querySelector('#folderSettingsSection'),folders);
 assert.equal(context.window.catarinaSettingsHub.panes.audio.querySelector('.routing-panel'),routing);
 assert.equal(context.window.catarinaSettingsHub.panes.system.querySelector('.weather-settings'),weather);
 assert.equal(context.window.catarinaSettingsHub.panes.system.querySelector('.panel'),data);
 assert.equal(context.window.catarinaSettingsHub.panes.program.querySelector('.grade-rules-panel'),rules);
 assert.equal(context.window.catarinaSettingsHub.panes.voices.querySelector('#clockSettingsPanel'),clock);
 assert.equal(context.window.catarinaSettingsHub.panes.appearance.querySelector('.vu-settings-panel'),vu);
 for(const p of folderPanels)assert.equal(folders.querySelectorAll('.'+p.className.split(' ').at(-1)).length,1);
 assert.equal(settings.querySelectorAll('#folderSettingsSection').length,1);
 assert.equal(settings.querySelectorAll('#clockSettingsPanel').length,1);
 assert.equal(settings.querySelectorAll('.settings-grid').length,1);
});
